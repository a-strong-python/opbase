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
#include "exe_graph/runtime/kernel_run_context.h"
#include "kernel_utils.h"
#include "opdev/common_types.h"
#include "opdev/op_dfx.h"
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

    void *BaseAddr() const
    {
        return addr_;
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
    aclnnStatus Enlarge(size_t size)
    {
        OP_CHECK(size_ != 0, OP_LOGE(ACLNN_ERR_INNER, "Current size is 0."), return ACLNN_ERR_INNER);
        constexpr size_t DOUBLE = 2;
        size_t newSize = size_;
        while (newSize < size) {
            newSize *= DOUBLE;
        }
        void *newAddr = std::malloc(newSize);
        OP_CHECK(newAddr != nullptr, OP_LOGE(ACLNN_ERR_INNER, "failed to malloc size %zu.", newSize),
            return ACLNN_ERR_INNER);
        OP_CHECK(memcpy_s(newAddr, size_, addr_, size_) == EOK, OP_LOGE(ACLNN_ERR_INNER, "failed to memcpy."),
            std::free(newAddr);
            return ACLNN_ERR_INNER);
        std::free(addr_);
        addr_ = newAddr;
        size_ = newSize;
        return ACLNN_SUCCESS;
    }

    void *addr_{ nullptr };
    off_t offset_{ 0 };
    size_t size_{ 0 };
};

struct TilingData {
    size_t capacity_;
    size_t data_size_;
    void *data_;
    ExtendedTilingBuffer *buffer_;
    uint8_t reserved_[32];
};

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
constexpr size_t LAUNCH_ARG_SIZE = 128 * 1024;      // kernel launch arg size before tiling data (initial size)
constexpr size_t MAX_TILING_DATA_SIZE = 800 * 1024; // max raw tiling data size (initial size)

constexpr size_t MAX_ATTR_STRING_SIZE = 1024; // max op attr string length
constexpr size_t ATTR_CAPACITY = 32 * 1024;   // max total op attr data size in Bytes (initial size)
constexpr size_t MAX_OP_ARG_NUM = 1024;       // max op input/output arg count (initial size)
constexpr size_t MAX_OP_TYPE_COUNT = 512;     // max registed op type

// Dynamic capacity management structures for automatic expansion
struct DynamicComputeNodeInfo {
    ComputeNodeInfo *computeNodeInfo_{nullptr};
    AnchorInstanceInfo *anchorInfo_{nullptr};
    AnchorInstanceInfo *outputAnchorInfo_{nullptr};
    CompileTimeTensorDesc *compileDesc_{nullptr};
    RuntimeAttrsDef *attrDef_{nullptr};
    AsyncAnyValue *opInArg_{nullptr};
    void *attrDataStart_{nullptr};

    size_t computeNodeInfoSize_{0};
    size_t maxOpArgNum_{MAX_OP_ARG_NUM};  // current capacity
    size_t attrCapacity_{ATTR_CAPACITY};  // current capacity

    ~DynamicComputeNodeInfo()
    {
        std::free(computeNodeInfo_);
        std::free(opInArg_);
    }

private:
    // Helper: calculate new capacity using vector-like growth strategy
    static constexpr size_t CalculateNewCapacity(size_t currentCapacity, size_t requiredSize)
    {
        size_t newCapacity = currentCapacity;
        constexpr size_t growthFactor = 2;
        while (newCapacity < requiredSize) {
            newCapacity *= growthFactor;
        }
        return newCapacity;
    }

public:
    // Disable realloc, use malloc + memcpy + free
    aclnnStatus ExpandOpArgCapacity(size_t requiredSize)
    {
        if (requiredSize <= maxOpArgNum_) {
            return ACLNN_SUCCESS;
        }

        size_t newCapacity = CalculateNewCapacity(maxOpArgNum_, requiredSize);

        // Reallocate computeNodeInfo_
        size_t newComputeNodeInfoSize = sizeof(ComputeNodeInfo)
            + sizeof(AnchorInstanceInfo) * newCapacity
            + sizeof(CompileTimeTensorDesc) * newCapacity
            + sizeof(RuntimeAttrsDef) + attrCapacity_;

        void *newComputeNodeInfo = std::malloc(newComputeNodeInfoSize);
        OP_CHECK(newComputeNodeInfo != nullptr,
            OP_LOGE(ACLNN_ERR_INNER, "failed to malloc computeNodeInfo, size %zu.", newComputeNodeInfoSize),
            return ACLNN_ERR_INNER);

        // Copy old data
        size_t copySize = sizeof(ComputeNodeInfo)
            + sizeof(AnchorInstanceInfo) * maxOpArgNum_
            + sizeof(CompileTimeTensorDesc) * maxOpArgNum_
            + sizeof(RuntimeAttrsDef) + attrCapacity_;

        OP_CHECK(memcpy_s(newComputeNodeInfo, newComputeNodeInfoSize, computeNodeInfo_, copySize) == EOK,
            OP_LOGE(ACLNN_ERR_INNER, "failed to memcpy computeNodeInfo."),
            std::free(newComputeNodeInfo);
            return ACLNN_ERR_INNER);

        // Zero out the new portion
        size_t newSize = newComputeNodeInfoSize - copySize;
        if (newSize > 0) {
            (void)memset_s(static_cast<uint8_t *>(newComputeNodeInfo) + copySize, newSize, 0, newSize);
        }

        // Update pointers
        std::free(computeNodeInfo_);
        computeNodeInfo_ = static_cast<ComputeNodeInfo *>(newComputeNodeInfo);
        computeNodeInfoSize_ = newComputeNodeInfoSize;

        // Recalculate pointers based on new computeNodeInfo_
        anchorInfo_ = PtrCastTo<AnchorInstanceInfo>(&computeNodeInfo_->place_holder);
        compileDesc_ = PtrCastTo<CompileTimeTensorDesc>(anchorInfo_ + newCapacity);
        size_t attrOffset = sizeof(CompileTimeTensorDesc) * newCapacity;
        attrDef_ = PtrCastTo<RuntimeAttrsDef>(PtrShift(compileDesc_, attrOffset));
        attrDataStart_ = PtrCastTo<uint8_t>(attrDef_ + 1) + sizeof(size_t) * attrDef_->attr_num;

        // Update outputAnchorInfo pointer if it was set
        if (attrDef_ != nullptr) {
            outputAnchorInfo_ = PtrCastTo<AnchorInstanceInfo>(static_cast<uint8_t *>(attrDataStart_) + attrCapacity_);
        }

        size_t oldCapacity = maxOpArgNum_;
        maxOpArgNum_ = newCapacity;
        OP_LOGI("Expanded opArg capacity from %zu to %zu.", oldCapacity, maxOpArgNum_);
        return ACLNN_SUCCESS;
    }

    aclnnStatus ExpandAttrCapacity(size_t requiredSize)
    {
        if (requiredSize <= attrCapacity_) {
            return ACLNN_SUCCESS;
        }

        size_t newCapacity = CalculateNewCapacity(attrCapacity_, requiredSize);

        // Reallocate computeNodeInfo_ with new attr capacity
        size_t newComputeNodeInfoSize = sizeof(ComputeNodeInfo)
            + sizeof(AnchorInstanceInfo) * maxOpArgNum_
            + sizeof(CompileTimeTensorDesc) * maxOpArgNum_
            + sizeof(RuntimeAttrsDef) + newCapacity;

        void *newComputeNodeInfo = std::malloc(newComputeNodeInfoSize);
        OP_CHECK(newComputeNodeInfo != nullptr,
            OP_LOGE(ACLNN_ERR_INNER, "failed to malloc computeNodeInfo for attr expansion, size %zu.", newComputeNodeInfoSize),
            return ACLNN_ERR_INNER);

        // Calculate offsets for copy (including RuntimeAttrsDef::offset array)
        size_t baseSize = sizeof(ComputeNodeInfo)
            + sizeof(AnchorInstanceInfo) * maxOpArgNum_
            + sizeof(CompileTimeTensorDesc) * maxOpArgNum_
            + sizeof(RuntimeAttrsDef) + sizeof(size_t) * attrDef_->attr_num;
        size_t oldAttrDataSize = attrCapacity_;

        // Copy base data
        OP_CHECK(memcpy_s(newComputeNodeInfo, baseSize, computeNodeInfo_, baseSize) == EOK,
            OP_LOGE(ACLNN_ERR_INNER, "failed to memcpy computeNodeInfo base."),
            std::free(newComputeNodeInfo);
            return ACLNN_ERR_INNER);

        // Copy attr data
        void *oldAttrDataStart = attrDataStart_;
        void *newAttrDataStart = static_cast<uint8_t *>(newComputeNodeInfo) + baseSize + sizeof(size_t) * attrDef_->attr_num;
        OP_CHECK(memcpy_s(newAttrDataStart, newCapacity, oldAttrDataStart, oldAttrDataSize) == EOK,
            OP_LOGE(ACLNN_ERR_INNER, "failed to memcpy attr data."),
            std::free(newComputeNodeInfo);
            return ACLNN_ERR_INNER);

        // Zero out the new portion
        size_t newSize = newCapacity - oldAttrDataSize;
        if (newSize > 0) {
            (void)memset_s(static_cast<uint8_t *>(newAttrDataStart) + oldAttrDataSize, newSize, 0, newSize);
        }

        // Update pointers
        std::free(computeNodeInfo_);
        computeNodeInfo_ = static_cast<ComputeNodeInfo *>(newComputeNodeInfo);
        computeNodeInfoSize_ = newComputeNodeInfoSize;

        anchorInfo_ = PtrCastTo<AnchorInstanceInfo>(&computeNodeInfo_->place_holder);
        compileDesc_ = PtrCastTo<CompileTimeTensorDesc>(anchorInfo_ + maxOpArgNum_);
        size_t attrOffset = sizeof(CompileTimeTensorDesc) * maxOpArgNum_;
        attrDef_ = PtrCastTo<RuntimeAttrsDef>(PtrShift(compileDesc_, attrOffset));
        attrDataStart_ = PtrCastTo<uint8_t>(attrDef_ + 1) + sizeof(size_t) * attrDef_->attr_num;

        // Update outputAnchorInfo pointer
        outputAnchorInfo_ = PtrCastTo<AnchorInstanceInfo>(static_cast<uint8_t *>(attrDataStart_) + newCapacity);

        size_t oldAttrCapacity = attrCapacity_;
        attrCapacity_ = newCapacity;
        OP_LOGI("Expanded attr capacity from %zu to %zu.", oldAttrCapacity, attrCapacity_);
        return ACLNN_SUCCESS;
    }

    aclnnStatus ExpandOpInArgCapacity(size_t requiredSize)
    {
        if (requiredSize <= maxOpArgNum_) {
            return ACLNN_SUCCESS;
        }

        size_t newCapacity = CalculateNewCapacity(maxOpArgNum_, requiredSize);

        size_t newSize = sizeof(AsyncAnyValue) * newCapacity;
        void *newOpInArg = std::malloc(newSize);
        OP_CHECK(newOpInArg != nullptr,
            OP_LOGE(ACLNN_ERR_INNER, "failed to malloc opInArg, size %zu.", newSize),
            return ACLNN_ERR_INNER);

        // Copy old data
        size_t oldSize = sizeof(AsyncAnyValue) * maxOpArgNum_;
        OP_CHECK(memcpy_s(newOpInArg, newSize, opInArg_, oldSize) == EOK,
            OP_LOGE(ACLNN_ERR_INNER, "failed to memcpy opInArg."),
            std::free(newOpInArg);
            return ACLNN_ERR_INNER);

        // Zero out the new portion
        size_t zeroSize = newSize - oldSize;
        if (zeroSize > 0) {
            (void)memset_s(static_cast<uint8_t *>(newOpInArg) + oldSize, zeroSize, 0, zeroSize);
        }

        std::free(opInArg_);
        opInArg_ = static_cast<AsyncAnyValue *>(newOpInArg);

        size_t oldCapacity = maxOpArgNum_;
        maxOpArgNum_ = newCapacity;
        OP_LOGI("Expanded opInArg capacity from %zu to %zu.", oldCapacity, maxOpArgNum_);
        return ACLNN_SUCCESS;
    }
};

struct DynamicTilingBuffer {
    ExtendedTilingBuffer *buffer_{nullptr};
    size_t launchArgSize_{LAUNCH_ARG_SIZE};  // current capacity

    ~DynamicTilingBuffer()
    {
        delete buffer_;
    }

    // Reset buffer to initial position for next use
    void Reset()
    {
        if (buffer_ != nullptr) {
            (void)buffer_->Seek(sizeof(TilingData) + launchArgSize_, std::ios_base::beg);
        }
    }

    aclnnStatus ExpandLaunchArgSize(size_t requiredSize)
    {
        if (requiredSize <= launchArgSize_) {
            return ACLNN_SUCCESS;
        }

        // Calculate total new size needed (TilingData header + launch args + tiling data)
        size_t currentDataSize = buffer_->Data() != nullptr ?
            PtrOffset(buffer_->BaseAddr(), buffer_->Data()) : sizeof(TilingData);
        size_t additionalSize = requiredSize - launchArgSize_;
        size_t newOffset = currentDataSize + additionalSize;

        OP_CHECK(buffer_->Seek(newOffset) == ACLNN_SUCCESS,
            OP_LOGE(ACLNN_ERR_INNER, "failed to expand buffer for launch args, required %zu.", requiredSize),
            return ACLNN_ERR_INNER);

        size_t oldLaunchArgSize = launchArgSize_;
        launchArgSize_ = requiredSize;
        OP_LOGI("Expanded launch arg size from %zu to %zu.", oldLaunchArgSize, launchArgSize_);
        return ACLNN_SUCCESS;
    }

    aclnnStatus Init(size_t tilingDataSize)
    {
        size_t totalSize = sizeof(TilingData) + LAUNCH_ARG_SIZE + tilingDataSize;
        buffer_ = new (std::nothrow) ExtendedTilingBuffer();
        OP_CHECK(buffer_ != nullptr,
            OP_LOGE(ACLNN_ERR_INNER, "failed to create ExtendedTilingBuffer."),
            return ACLNN_ERR_INNER);

        aclnnStatus res = buffer_->Init(totalSize);
        OP_CHECK(res == ACLNN_SUCCESS,
            OP_LOGE(ACLNN_ERR_INNER, "failed to init buffer, size %zu.", totalSize),
            delete buffer_;
            buffer_ = nullptr;
            return ACLNN_ERR_INNER);

        launchArgSize_ = LAUNCH_ARG_SIZE;
        return ACLNN_SUCCESS;
    }
};

} // namespace op::internal

#endif
