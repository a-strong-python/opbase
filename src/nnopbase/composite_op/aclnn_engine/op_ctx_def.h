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

// Forward declaration
struct ExtendedRtsArgBuffer;

struct TilingData {
    size_t capacity_;
    size_t data_size_;
    void *data_;
    ExtendedRtsArgBuffer *buffer_;
    uint8_t reserved_[32];
};

// ExtendedRtsArgBuffer manages a contiguous memory buffer with three regions:
// [TilingData struct | launch_arg (dynamic) | tiling_host_data (dynamic)]
// - launch_arg: kernel launch arguments, can be dynamically extended
// - tiling_host_data: contains tiling data and host data, can be dynamically extended
struct ExtendedRtsArgBuffer {
public:
    ExtendedRtsArgBuffer() = default;
    ~ExtendedRtsArgBuffer()
    {
        if (addr_) {
            std::free(addr_);
            addr_ = nullptr;
        }
    }

    // Initialize with specified capacities for launch_arg and tiling_host_data
    aclnnStatus Init(size_t initLaunchArgCap, size_t initTilingHostDataCap)
    {
        launchArgCapacity_ = initLaunchArgCap;
        tilingHostDataCapacity_ = initTilingHostDataCap;
        tilingHostDataStart_ = sizeof(TilingData) + launchArgCapacity_;
        size_t totalSize = sizeof(TilingData) + launchArgCapacity_ + tilingHostDataCapacity_;

        addr_ = std::malloc(totalSize);
        OP_CHECK(addr_ != nullptr, OP_LOGE(ACLNN_ERR_INNER, "failed to malloc size %zu.", totalSize),
            return ACLNN_ERR_INNER);

        // Initialize offset to tiling_host_data start position
        offset_ = tilingHostDataStart_;
        size_ = totalSize;
        return ACLNN_SUCCESS;
    }

    void *Data() const
    {
        return static_cast<uint8_t *>(addr_) + offset_;
    }

    // === launch_arg related interfaces ===

    void *GetLaunchArgAddr() const
    {
        return static_cast<uint8_t *>(addr_) + sizeof(TilingData);
    }

    size_t GetLaunchArgCapacity() const
    {
        return launchArgCapacity_;
    }

    size_t GetLaunchArgSize() const
    {
        return launchArgSize_;
    }

    void SetLaunchArgSize(size_t size)
    {
        launchArgSize_ = size;
    }

    // Extend launch_arg region if needed (similar to std::vector expansion)
    aclnnStatus ExtendLaunchArg(size_t requiredSize)
    {
        if (requiredSize <= launchArgCapacity_) {
            return ACLNN_SUCCESS;
        }
        return EnlargeLaunchArg(requiredSize);
    }

    // === tiling_host_data related interfaces ===

    void *GetTilingHostDataAddr() const
    {
        return static_cast<uint8_t *>(addr_) + tilingHostDataStart_;
    }

    size_t GetTilingHostDataCapacity() const
    {
        return tilingHostDataCapacity_;
    }

    size_t GetTilingHostDataSize() const
    {
        return tilingHostDataSize_;
    }

    void SetTilingHostDataSize(size_t size)
    {
        tilingHostDataSize_ = size;
    }

    // Seek within tiling_host_data region
    aclnnStatus SeekTilingHostData(off_t len, std::ios_base::seekdir dir = std::ios_base::cur)
    {
        off_t newOffset = 0;
        switch (dir) {
            case std::ios_base::beg:
                newOffset = tilingHostDataStart_ + len;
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

        // Check if tiling_host_data region needs extension
        if (static_cast<size_t>(newOffset) > tilingHostDataStart_ + tilingHostDataCapacity_) {
            size_t requiredSize = newOffset - tilingHostDataStart_;
            OP_CHECK(EnlargeTilingHostData(requiredSize) == ACLNN_SUCCESS,
                OP_LOGE(ACLNN_ERR_INNER, "failed to enlarge tiling host data, size %ld.", requiredSize),
                return ACLNN_ERR_INNER);
        }
        offset_ = newOffset;
        tilingHostDataSize_ = offset_ - tilingHostDataStart_;
        OP_LOGD("seek tiling host data len %ld offset %ld.", len, offset_);
        return ACLNN_SUCCESS;
    }

    // Append data to tiling_host_data region
    aclnnStatus AppendTilingHostData(const void *data, size_t len)
    {
        size_t currentSize = offset_ - tilingHostDataStart_;
        if (currentSize + len > tilingHostDataCapacity_) {
            OP_CHECK(EnlargeTilingHostData(currentSize + len) == ACLNN_SUCCESS,
                OP_LOGE(ACLNN_ERR_INNER, "failed to enlarge tiling host data, size %zu.", currentSize + len),
                return ACLNN_ERR_INNER);
        }
        OP_CHECK(memcpy_s(static_cast<uint8_t *>(addr_) + offset_, size_ - offset_, data, len) == EOK,
            OP_LOGE(ACLNN_ERR_INNER, "failed to memcpy."), return ACLNN_ERR_INNER);
        offset_ += len;
        tilingHostDataSize_ = offset_ - tilingHostDataStart_;
        return ACLNN_SUCCESS;
    }

    // Reset offset to tiling_host_data start (for reuse in next iteration)
    void ResetOffset()
    {
        offset_ = tilingHostDataStart_;
    }

private:
    // Enlarge launch_arg region
    aclnnStatus EnlargeLaunchArg(size_t requiredSize)
    {
        OP_CHECK(launchArgCapacity_ != 0, OP_LOGE(ACLNN_ERR_INNER, "launch arg capacity is 0."),
            return ACLNN_ERR_INNER);
        constexpr size_t DOUBLE = 2;
        size_t newLaunchArgCap = launchArgCapacity_;
        while (newLaunchArgCap < requiredSize) {
            newLaunchArgCap *= DOUBLE;
        }

        size_t newTilingHostDataStart = sizeof(TilingData) + newLaunchArgCap;
        size_t newTotalSize = newTilingHostDataStart + tilingHostDataCapacity_;

        void *newAddr = std::malloc(newTotalSize);
        OP_CHECK(newAddr != nullptr, OP_LOGE(ACLNN_ERR_INNER, "failed to malloc size %zu.", newTotalSize),
            return ACLNN_ERR_INNER);

        // 1. Copy TilingData struct
        OP_CHECK(memcpy_s(newAddr, newTotalSize, addr_, sizeof(TilingData)) == EOK,
            OP_LOGE(ACLNN_ERR_INNER, "failed to memcpy TilingData."),
            std::free(newAddr); return ACLNN_ERR_INNER);

        // 2. Copy launch_arg data
        OP_CHECK(memcpy_s(static_cast<uint8_t *>(newAddr) + sizeof(TilingData),
                         newLaunchArgCap,
                         static_cast<uint8_t *>(addr_) + sizeof(TilingData),
                         launchArgSize_) == EOK,
            OP_LOGE(ACLNN_ERR_INNER, "failed to memcpy launch arg."),
            std::free(newAddr); return ACLNN_ERR_INNER);

        // 3. Copy tiling_host_data
        OP_CHECK(memcpy_s(static_cast<uint8_t *>(newAddr) + newTilingHostDataStart,
                         tilingHostDataCapacity_,
                         static_cast<uint8_t *>(addr_) + tilingHostDataStart_,
                         tilingHostDataSize_) == EOK,
            OP_LOGE(ACLNN_ERR_INNER, "failed to memcpy tiling host data."),
            std::free(newAddr); return ACLNN_ERR_INNER);

        // 4. Update state
        std::free(addr_);
        addr_ = newAddr;
        size_ = newTotalSize;
        launchArgCapacity_ = newLaunchArgCap;
        tilingHostDataStart_ = newTilingHostDataStart;
        offset_ = tilingHostDataStart_ + tilingHostDataSize_;

        // 5. Update TilingData pointer
        TilingData *tilingData = static_cast<TilingData *>(addr_);
        tilingData->data_ = GetTilingHostDataAddr();

        OP_LOGI("launch arg enlarged to %zu, tilingHostDataStart %zu",
                launchArgCapacity_, tilingHostDataStart_);
        return ACLNN_SUCCESS;
    }

    // Enlarge tiling_host_data region
    aclnnStatus EnlargeTilingHostData(size_t requiredSize)
    {
        OP_CHECK(tilingHostDataCapacity_ != 0, OP_LOGE(ACLNN_ERR_INNER, "tiling host data capacity is 0."),
            return ACLNN_ERR_INNER);
        constexpr size_t DOUBLE = 2;
        size_t newTilingHostDataCap = tilingHostDataCapacity_;
        while (newTilingHostDataCap < requiredSize) {
            newTilingHostDataCap *= DOUBLE;
        }

        size_t newTotalSize = tilingHostDataStart_ + newTilingHostDataCap;

        void *newAddr = std::malloc(newTotalSize);
        OP_CHECK(newAddr != nullptr, OP_LOGE(ACLNN_ERR_INNER, "failed to malloc size %zu.", newTotalSize),
            return ACLNN_ERR_INNER);

        // 1. Copy TilingData struct
        OP_CHECK(memcpy_s(newAddr, newTotalSize, addr_, sizeof(TilingData)) == EOK,
            OP_LOGE(ACLNN_ERR_INNER, "failed to memcpy TilingData."),
            std::free(newAddr); return ACLNN_ERR_INNER);

        // 2. Copy launch_arg data
        OP_CHECK(memcpy_s(static_cast<uint8_t *>(newAddr) + sizeof(TilingData),
                         launchArgCapacity_,
                         static_cast<uint8_t *>(addr_) + sizeof(TilingData),
                         launchArgSize_) == EOK,
            OP_LOGE(ACLNN_ERR_INNER, "failed to memcpy launch arg."),
            std::free(newAddr); return ACLNN_ERR_INNER);

        // 3. Copy tiling_host_data
        OP_CHECK(memcpy_s(static_cast<uint8_t *>(newAddr) + tilingHostDataStart_,
                         newTilingHostDataCap,
                         static_cast<uint8_t *>(addr_) + tilingHostDataStart_,
                         tilingHostDataSize_) == EOK,
            OP_LOGE(ACLNN_ERR_INNER, "failed to memcpy tiling host data."),
            std::free(newAddr); return ACLNN_ERR_INNER);

        // 4. Update state
        std::free(addr_);
        addr_ = newAddr;
        size_ = newTotalSize;
        tilingHostDataCapacity_ = newTilingHostDataCap;

        // 5. Update TilingData pointer
        TilingData *tilingData = static_cast<TilingData *>(addr_);
        tilingData->data_ = GetTilingHostDataAddr();
        tilingData->capacity_ = tilingHostDataCapacity_;

        OP_LOGI("tiling host data enlarged to %zu", tilingHostDataCapacity_);
        return ACLNN_SUCCESS;
    }

    void *addr_{ nullptr };
    off_t offset_{ 0 };
    size_t size_{ 0 };

    // launch_arg region management
    size_t launchArgCapacity_{ 0 };   // launch_arg capacity
    size_t launchArgSize_{ 0 };       // launch_arg current used size

    // tiling_host_data region management (contains tiling data and host data)
    size_t tilingHostDataStart_{ 0 };     // tiling_host_data start offset = sizeof(TilingData) + launchArgCapacity_
    size_t tilingHostDataCapacity_{ 0 };  // tiling_host_data capacity
    size_t tilingHostDataSize_{ 0 };      // tiling_host_data current used size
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
constexpr size_t LAUNCH_ARG_SIZE = 128 * 1024;      // kernel launch arg size before tiling data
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
