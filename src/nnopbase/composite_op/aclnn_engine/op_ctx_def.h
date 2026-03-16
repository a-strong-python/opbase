/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#ifndef __OP_CTX_DEF_H__
#define __OP_CTX_DEF_H__
#include <cstddef>
#include <iostream>
#include <sstream>
#include <vector>

#include "exe_graph/runtime/continuous_vector.h"
#include "opdev/common_types.h"
#include "opdev/op_def.h"

// Structs blow are from GE RT2.0. Must keep sync with GE.
namespace op::internal {
using AttrPtr = void *;
struct ComputeNodeInfo {
    const ge::char_t *node_type_;
    const ge::char_t *node_name_;
    size_t ir_inputs_num_;
    size_t inputs_num_;
    size_t outputs_num_;
    size_t ir_outputs_num_;
    size_t attr_size_;
    uint8_t reserved_[24]; // Reserved field, 32+8, do not directly use when only 8-byte left
    // following by input-AnchorInstanceInfo, inputs-outputs-CompileTimeTensorDesc, RuntimeAttrs,
    // output-AnchorInstanceInfo
    uint64_t place_holder;

    /*
    AnchorInstanceInfo[ir_inputs_num_]
    CompileTimeTensorDesc[inputs_num_ + outputs_num_]
    RuntimeAttrsDef
    */
};

struct AnchorInstanceInfo {
    uint32_t instance_start_;
    uint32_t instantiation_num_;
    uint8_t reserved_[40];
};

struct CompileTimeTensorDesc {
    DataType data_type_;
    gert::StorageFormat storage_format_;
    uint8_t reserved_[40];
};

struct RuntimeAttrsDef {
    size_t attr_num;
    uint8_t reserved_[40]; // Reserved field, 32+8, do not directly use when only 8-byte left
    size_t offset[0];
};

struct KernelExtendInfo {
    const ge::char_t *kernel_name_;
    const ge::char_t *kernel_type_;
};

struct TilingData;

struct ExtendedTilingBuffer {
public:
    ExtendedTilingBuffer() = default;
    ~ExtendedTilingBuffer()
    {
        if (addr_) {
            std::free(addr_);
            addr_ = nullptr;
        }
    }

    aclnnStatus Init(size_t size)
    {
        addr_ = std::malloc(size);
        OP_CHECK(addr_ != nullptr, OP_LOGE(ACLNN_ERR_INNER, "failed to malloc size %zu.", size),
            return ACLNN_ERR_INNER);
        offset_ = 0;
        size_ = size;
        return ACLNN_SUCCESS;
    }

    void *Data() const
    {
        return static_cast<uint8_t *>(addr_) + offset_;
    }

    // Get the base address of the buffer
    void *BaseAddr() const
    {
        return addr_;
    }

    // Get the current offset
    off_t GetOffset() const
    {
        return offset_;
    }

    // Set the TilingData pointer to be updated when buffer enlarges
    void SetTilingDataPtr(TilingData **tilingDataPtr)
    {
        tilingDataPtr_ = tilingDataPtr;
    }

    // Set the TilingCtxOutput::tilingData_ pointer to be updated when buffer enlarges
    void SetTilingOutputDataPtr(TilingData **tilingOutputDataPtr)
    {
        tilingOutputDataPtr_ = tilingOutputDataPtr;
    }

    // Set the rtArg_.args pointer (void*** from RtsArg) to be updated when buffer enlarges
    // The argsOffset is the offset of rtArg_.args from the buffer base
    void SetRtsArgPtr(void ***rtsArgPtr, off_t argsOffset)
    {
        rtsArgPtr_ = rtsArgPtr;
        rtsArgOffset_ = argsOffset;
    }

    aclnnStatus Append(const void *data, size_t len)
    {
        if (offset_ + len > size_) {
            OP_CHECK(Enlarge(offset_ + len) == ACLNN_SUCCESS,
                OP_LOGE(ACLNN_ERR_INNER, "failed to enlarge, offset %ld, len %zu.", offset_, len),
                return ACLNN_ERR_INNER);
        }
        OP_CHECK(memcpy_s(static_cast<uint8_t *>(addr_) + offset_, size_ - offset_, data, len) == EOK,
            OP_LOGE(ACLNN_ERR_INNER, "failed to memcpy."), return ACLNN_ERR_INNER);
        offset_ += len;
        return ACLNN_SUCCESS;
    }

    aclnnStatus Seek(off_t len, std::ios_base::seekdir dir = std::ios_base::cur)
    {
        off_t newOffset = 0;
        switch (dir) {
            case std::ios_base::beg:
                newOffset = len;
                break;
            case std::ios_base::cur:
                newOffset = offset_ + len;
                break;
            case std::ios_base::end:
                newOffset = size_ + len;
                break;
            default:
                OP_LOGE(ACLNN_ERR_INNER, "invalid seek direction: %d.", dir);
                return ACLNN_ERR_INNER;
        }
        if (static_cast<size_t>(newOffset) > size_) {
            OP_CHECK(Enlarge(newOffset) == ACLNN_SUCCESS,
                OP_LOGE(ACLNN_ERR_INNER, "failed to enlarge, size %ld.", newOffset), return ACLNN_ERR_INNER);
        }
        offset_ = newOffset;
        OP_LOGD("seek len %ld offset %ld.", len, offset_);
        return ACLNN_SUCCESS;
    }

private:
    aclnnStatus Enlarge(size_t size);

    void *addr_{ nullptr };
    off_t offset_{ 0 };
    size_t size_{ 0 };
    TilingData **tilingDataPtr_{ nullptr };       // Pointer to TilingCtxHolder::tilingData_
    TilingData **tilingOutputDataPtr_{ nullptr }; // Pointer to TilingCtxOutput::tilingData_
    void ***rtsArgPtr_{ nullptr };                // Pointer to RtsArg::rtArg_.args
    off_t rtsArgOffset_{ 0 };                     // Offset of rtArg_.args from buffer base
};

struct TilingData {
    size_t capacity_;
    size_t data_size_;
    void *data_;
    ExtendedTilingBuffer *buffer_;
    uint8_t reserved_[32];
};

// Constants used by ExtendedTilingBuffer::Enlarge
constexpr size_t LAUNCH_ARG_SIZE = 128 * 1024;      // kernel launch arg size before tiling data

// Implementation of ExtendedTilingBuffer::Enlarge, must be after TilingData definition
inline aclnnStatus ExtendedTilingBuffer::Enlarge(size_t size)
{
    OP_CHECK(size_ != 0, OP_LOGE(ACLNN_ERR_INNER, "Current size is 0."), return ACLNN_ERR_INNER);
    constexpr size_t DOUBLE = 2;
    size_t newSize = size_;
    while (newSize < size) {
        newSize *= DOUBLE;
    }
    OP_LOGI("ExtendedTilingBuffer Enlarge, current size: %zu, new size: %zu", size_, newSize);
    void *newAddr = std::malloc(newSize);
    OP_CHECK(newAddr != nullptr, OP_LOGE(ACLNN_ERR_INNER, "failed to malloc size %zu.", newSize),
        return ACLNN_ERR_INNER);
    OP_CHECK(memcpy_s(newAddr, newSize, addr_, size_) == EOK, OP_LOGE(ACLNN_ERR_INNER, "failed to memcpy."),
        std::free(newAddr);
        return ACLNN_ERR_INNER);
    std::free(addr_);
    addr_ = newAddr;
    size_ = newSize;

    // Update the TilingData pointer if registered
    if (tilingDataPtr_ != nullptr && *tilingDataPtr_ != nullptr) {
        *tilingDataPtr_ = static_cast<TilingData *>(addr_);
        // Also update the data_ pointer inside TilingData
        (*tilingDataPtr_)->data_ = static_cast<uint8_t *>(addr_) + sizeof(TilingData) + LAUNCH_ARG_SIZE;
        OP_LOGI("ExtendedTilingBuffer updated TilingData ptr to %p, data_ to %p",
                *tilingDataPtr_, (*tilingDataPtr_)->data_);
    }
    // Update the TilingCtxOutput::tilingData_ pointer if registered
    if (tilingOutputDataPtr_ != nullptr) {
        *tilingOutputDataPtr_ = static_cast<TilingData *>(addr_);
        OP_LOGI("ExtendedTilingBuffer updated TilingCtxOutput::tilingData_ ptr to %p", *tilingOutputDataPtr_);
    }
    // Update the RtsArg::rtArg_.args pointer if registered
    if (rtsArgPtr_ != nullptr && *rtsArgPtr_ != nullptr) {
        **rtsArgPtr_ = static_cast<uint8_t *>(addr_) + rtsArgOffset_;
        OP_LOGI("ExtendedTilingBuffer updated RtsArg::rtArg_.args ptr to %p", **rtsArgPtr_);
    }
    return ACLNN_SUCCESS;
}

// Tiling output
struct TilingCtxOutput {
    uint64_t *tilingKey_;
    int64_t *numBlocks_;
    bool *atomicCleanFlag_;
    TilingData *tilingData_;
    gert::TypedContinuousVector<size_t> *workspaceSize_;
    int64_t *tilingCond_;
    uint8_t *scheduleMode_;
    uint32_t *dynUBufSize_;

    size_t inputNum_;
    size_t outputNum_;
};

constexpr size_t MAX_WORKSPACE_NUM = 64;            // max number of op workspace
constexpr size_t MAX_TILING_DATA_SIZE = 800 * 1024; // max raw tiling data size

// MAX_ATTR_STRING_SIZE limit has been removed. String attr capacity is now dynamically managed.
// The value is kept for reference only.
constexpr size_t MAX_ATTR_STRING_SIZE = 1024; // Reference: max op attr string length (limit removed)
// ATTR_CAPACITY is used as the initial capacity for attr storage.
// When attr data exceeds this size, it will automatically expand (2x growth factor).
constexpr size_t ATTR_CAPACITY = 32 * 1024;   // Initial attr capacity: max total op attr data size in Bytes
// MAX_OP_ARG_NUM is used as the initial capacity for op args (inputs/outputs).
// When arg count exceeds this value, it will automatically expand (2x growth factor).
constexpr size_t MAX_OP_ARG_NUM = 1024;       // Initial arg capacity: max op input/output arg count
constexpr size_t MAX_OP_TYPE_COUNT = 512;     // max registed op type
} // namespace op::internal

#endif
