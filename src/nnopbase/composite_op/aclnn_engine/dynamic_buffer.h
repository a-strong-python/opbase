/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OR ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#ifndef __DYNAMIC_BUFFER_H__
#define __DYNAMIC_BUFFER_H__

#include <cstddef>
#include <cstdlib>
#include <cstring>

#include "aclnn_op.h"
#include "opdev/op_log.h"
#include "op_ctx_def.h"

namespace op {
namespace internal {

/**
 * @brief A dynamic buffer class that automatically grows when needed.
 * Similar to std::vector but for raw memory buffers without object construction.
 *
 * Features:
 * - Initial capacity configurable (default: 64)
 * - Grows by doubling capacity when needed (like std::vector)
 * - RAII: automatically frees memory on destruction
 * - Zero-initializes newly allocated memory
 */
class DynamicBuffer {
public:
    static constexpr size_t DEFAULT_INITIAL_CAPACITY = 1024;
    static constexpr size_t GROWTH_FACTOR = 2;

    /**
     * @brief Construct a new Dynamic Buffer object
     * @param elementSize Size of each element in bytes
     * @param initialCapacity Initial capacity (number of elements)
     */
    explicit DynamicBuffer(size_t elementSize, size_t initialCapacity = DEFAULT_INITIAL_CAPACITY)
        : elementSize_(elementSize), capacity_(initialCapacity), data_(nullptr)
    {
        if (capacity_ > 0) {
            data_ = std::malloc(capacity_ * elementSize_);
            if (data_ != nullptr) {
                (void)std::memset(data_, 0, capacity_ * elementSize_);
            } else {
                capacity_ = 0;
                OP_LOGE(ACLNN_ERR_INNER, "malloc failed for size %zu", capacity_ * elementSize_);
            }
        }
    }

    /**
     * @brief Destroy the Dynamic Buffer object and free memory
     */
    ~DynamicBuffer()
    {
        if (data_ != nullptr) {
            std::free(data_);
            data_ = nullptr;
        }
    }

    // Disable copy, enable move
    DynamicBuffer(const DynamicBuffer&) = delete;
    DynamicBuffer& operator=(const DynamicBuffer&) = delete;
    DynamicBuffer(DynamicBuffer&& other) noexcept
        : elementSize_(other.elementSize_), capacity_(other.capacity_), data_(other.data_)
    {
        other.data_ = nullptr;
        other.capacity_ = 0;
    }
    DynamicBuffer& operator=(DynamicBuffer&& other) noexcept
    {
        if (this != &other) {
            if (data_ != nullptr) {
                std::free(data_);
            }
            elementSize_ = other.elementSize_;
            capacity_ = other.capacity_;
            data_ = other.data_;
            other.data_ = nullptr;
            other.capacity_ = 0;
        }
        return *this;
    }

    /**
     * @brief Ensure the buffer has at least the specified capacity
     * @param minCapacity Minimum required capacity (number of elements)
     * @return ACLNN_SUCCESS on success, error code on failure
     */
    aclnnStatus Reserve(size_t minCapacity)
    {
        if (minCapacity <= capacity_) {
            return ACLNN_SUCCESS;
        }

        // Double capacity until we meet the requirement
        size_t newCapacity = capacity_;
        while (newCapacity < minCapacity) {
            newCapacity = newCapacity * GROWTH_FACTOR;
        }

        size_t newSize = newCapacity * elementSize_;
        void* newData = std::realloc(data_, newSize);
        if (newData == nullptr) {
            OP_LOGE(ACLNN_ERR_INNER, "realloc failed for size %zu", newSize);
            return ACLNN_ERR_INNER;
        }

        // Initialize newly allocated memory
        if (newSize > capacity_ * elementSize_) {
            (void)std::memset(static_cast<uint8_t*>(newData) + capacity_ * elementSize_,
                             newSize - capacity_ * elementSize_, 0,
                             newSize - capacity_ * elementSize_);
        }

        data_ = newData;
        capacity_ = newCapacity;
        OP_LOGI("DynamicBuffer resized to capacity %zu", capacity_);
        return ACLNN_SUCCESS;
    }

    /**
     * @brief Get pointer to the raw data
     */
    void* Data() const { return data_; }

    /**
     * @brief Get pointer as specific type
     */
    template<typename T>
    T* As() const { return static_cast<T*>(data_); }

    /**
     * @brief Get current capacity (number of elements)
     */
    size_t Capacity() const { return capacity_; }

    /**
     * @brief Get element size in bytes
     */
    size_t ElementSize() const { return elementSize_; }

    /**
     * @brief Check if buffer is valid (allocated)
     */
    bool IsValid() const { return data_ != nullptr; }

    /**
     * @brief Release ownership of the internal buffer (caller takes ownership)
     */
    void* Release()
    {
        void* tmp = data_;
        data_ = nullptr;
        capacity_ = 0;
        return tmp;
    }

private:
    size_t elementSize_;  // Size of each element in bytes
    size_t capacity_;     // Current capacity (number of elements)
    void* data_;          // Pointer to the allocated memory
};


/**
 * @brief Dynamic buffer for KernelRunContext with flexible array member.
 *
 * Memory layout:
 *   KernelRunContext struct
 *   AsyncAnyValue* values[capacity] (flexible array)
 */
class KernelRunContextBuffer {
public:
    static constexpr size_t DEFAULT_INITIAL_CAPACITY = 1024;

    explicit KernelRunContextBuffer(size_t initialCapacity = DEFAULT_INITIAL_CAPACITY)
        : capacity_(initialCapacity), size_(0), data_(nullptr)
    {
        Allocate();
    }

    ~KernelRunContextBuffer()
    {
        if (data_ != nullptr) {
            std::free(data_);
            data_ = nullptr;
        }
    }

    // Disable copy
    KernelRunContextBuffer(const KernelRunContextBuffer&) = delete;
    KernelRunContextBuffer& operator=(const KernelRunContextBuffer&) = delete;

    aclnnStatus Reserve(size_t minCapacity)
    {
        if (minCapacity <= capacity_) {
            return ACLNN_SUCCESS;
        }

        size_t newCapacity = capacity_;
        while (newCapacity < minCapacity) {
            newCapacity *= DynamicBuffer::GROWTH_FACTOR;
        }

        size_t newSize = sizeof(KernelRunContext) + sizeof(AsyncAnyValue*) * newCapacity;
        void* newData = std::realloc(data_, newSize);
        if (newData == nullptr) {
            OP_LOGE(ACLNN_ERR_INNER, "realloc failed for KernelRunContext size %zu", newSize);
            return ACLNN_ERR_INNER;
        }

        // Initialize newly allocated memory
        size_t oldSize = sizeof(KernelRunContext) + sizeof(AsyncAnyValue*) * capacity_;
        if (newSize > oldSize) {
            (void)std::memset(static_cast<uint8_t*>(newData) + oldSize,
                             newSize - oldSize, 0, newSize - oldSize);
        }

        data_ = newData;
        capacity_ = newCapacity;
        OP_LOGI("KernelRunContextBuffer resized to capacity %zu", capacity_);
        return ACLNN_SUCCESS;
    }

    KernelRunContext* Context() const { return static_cast<KernelRunContext*>(data_); }
    size_t Capacity() const { return capacity_; }
    bool IsValid() const { return data_ != nullptr; }

private:
    void Allocate()
    {
        size_t size = sizeof(KernelRunContext) + sizeof(AsyncAnyValue*) * capacity_;
        data_ = std::malloc(size);
        if (data_ != nullptr) {
            (void)std::memset(data_, 0, size);
        } else {
            capacity_ = 0;
            OP_LOGE(ACLNN_ERR_INNER, "malloc failed for KernelRunContext size %zu", size);
        }
    }

    size_t capacity_;
    size_t size_;
    void* data_;
};


/**
 * @brief Dynamic buffer for ComputeNodeInfo with complex memory layout.
 *
 * Memory layout:
 *   ComputeNodeInfo struct
 *   AnchorInstanceInfo anchors[capacity]  (for both inputs and outputs)
 *   CompileTimeTensorDesc descs[capacity] (for both inputs and outputs)
 *   RuntimeAttrsDef + ATTR_CAPACITY bytes
 */
class ComputeNodeBuffer {
public:
    static constexpr size_t DEFAULT_INITIAL_CAPACITY = 1024;

    explicit ComputeNodeBuffer(size_t initialCapacity = DEFAULT_INITIAL_CAPACITY)
        : capacity_(initialCapacity), bufferSize_(0), data_(nullptr)
    {
        Allocate();
    }

    ~ComputeNodeBuffer()
    {
        if (data_ != nullptr) {
            std::free(data_);
            data_ = nullptr;
        }
    }

    // Disable copy
    ComputeNodeBuffer(const ComputeNodeBuffer&) = delete;
    ComputeNodeBuffer& operator=(const ComputeNodeBuffer&) = delete;

    aclnnStatus Reserve(size_t minCapacity)
    {
        if (minCapacity <= capacity_) {
            return ACLNN_SUCCESS;
        }

        size_t newCapacity = capacity_;
        while (newCapacity < minCapacity) {
            newCapacity *= DynamicBuffer::GROWTH_FACTOR;
        }

        size_t newSize = CalculateSize(newCapacity);
        void* newData = std::realloc(data_, newSize);
        if (newData == nullptr) {
            OP_LOGE(ACLNN_ERR_INNER, "realloc failed for ComputeNodeInfo size %zu", newSize);
            return ACLNN_ERR_INNER;
        }

        // Initialize newly allocated memory
        if (newSize > bufferSize_) {
            (void)std::memset(static_cast<uint8_t*>(newData) + bufferSize_,
                             newSize - bufferSize_, 0, newSize - bufferSize_);
        }

        data_ = newData;
        bufferSize_ = newSize;
        capacity_ = newCapacity;
        OP_LOGI("ComputeNodeBuffer resized to capacity %zu", capacity_);
        return ACLNN_SUCCESS;
    }

    ComputeNodeInfo* Info() const { return static_cast<ComputeNodeInfo*>(data_); }
    AnchorInstanceInfo* Anchors() const
    {
        return data_ ? reinterpret_cast<AnchorInstanceInfo*>(&Info()->place_holder) : nullptr;
    }
    CompileTimeTensorDesc* Descs(AnchorInstanceInfo* anchors, size_t irInputNum) const
    {
        return anchors ? reinterpret_cast<CompileTimeTensorDesc*>(anchors + irInputNum) : nullptr;
    }
    size_t Capacity() const { return capacity_; }
    size_t BufferSize() const { return bufferSize_; }
    bool IsValid() const { return data_ != nullptr; }

private:
    void Allocate()
    {
        bufferSize_ = CalculateSize(capacity_);
        data_ = std::malloc(bufferSize_);
        if (data_ != nullptr) {
            (void)std::memset(data_, 0, bufferSize_);
        } else {
            capacity_ = 0;
            bufferSize_ = 0;
            OP_LOGE(ACLNN_ERR_INNER, "malloc failed for ComputeNodeInfo size %zu", bufferSize_);
        }
    }

    static size_t CalculateSize(size_t capacity)
    {
        return sizeof(ComputeNodeInfo)
            + sizeof(AnchorInstanceInfo) * capacity
            + sizeof(CompileTimeTensorDesc) * capacity
            + sizeof(RuntimeAttrsDef) + ATTR_CAPACITY;
    }

    size_t capacity_;
    size_t bufferSize_;
    void* data_;
};

} // namespace internal
} // namespace op

#endif // __DYNAMIC_BUFFER_H__
