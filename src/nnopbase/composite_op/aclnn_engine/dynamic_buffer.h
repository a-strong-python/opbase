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

#include "aclnn/acl_meta.h"
#include "opdev/op_log.h"

namespace op {
namespace internal {

/**
 * @brief Universal dynamic buffer with automatic growth.
 *
 * A generic dynamic array that grows on demand, similar to std::vector
 * but uses malloc/realloc for POD types and flexible array structures.
 *
 * Features:
 * - Configurable initial capacity and growth factor
 * - Automatic 2x growth when capacity exceeded (like std::vector)
 * - RAII: automatic memory management
 * - Zero-initializes newly allocated memory
 *
 * Usage:
 *   // Simple POD array
 *   DynamicBuffer<AsyncAnyValue> args(64);
 *   args.Reserve(128);
 *   AsyncAnyValue* p = args.Data();
 *
 *   // Struct with flexible array member
 *   // e.g., struct Header { size_t count; Type items[]; };
 *   DynamicBuffer<Header, sizeof(Type)> ctx(64);
 *   ctx.Reserve(128);
 *   Header* h = ctx.Data();
 *   h->items[0] = ...;  // access flexible array
 *
 * @tparam T Base type (struct or POD type)
 * @tparam FlexibleElementSize Size of flexible array element (0 if no flexible array)
 */
template<typename T, size_t FlexibleElementSize = 0>
class DynamicBuffer {
public:
    static constexpr size_t DEFAULT_INITIAL_CAPACITY = 1024;
    static constexpr size_t GROWTH_FACTOR = 2;

    /**
     * @brief Construct with specified initial capacity
     * @param initialCapacity Initial number of elements (for flexible array)
     */
    explicit DynamicBuffer(size_t initialCapacity = DEFAULT_INITIAL_CAPACITY)
        : capacity_(initialCapacity), data_(nullptr)
    {
        Allocate();
    }

    /**
     * @brief Destructor - automatically frees memory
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
        : capacity_(other.capacity_), data_(other.data_)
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
            capacity_ = other.capacity_;
            data_ = other.data_;
            other.data_ = nullptr;
            other.capacity_ = 0;
        }
        return *this;
    }

    /**
     * @brief Ensure capacity for at least the specified number of elements
     * @param minCapacity Minimum required capacity
     * @return ACLNN_SUCCESS on success, error code on failure
     */
    aclnnStatus Reserve(size_t minCapacity)
    {
        if (minCapacity <= capacity_) {
            return ACLNN_SUCCESS;
        }

        // Double capacity until requirement is met
        size_t newCapacity = capacity_;
        while (newCapacity < minCapacity) {
            newCapacity *= GROWTH_FACTOR;
        }

        size_t newSize = CalculateSize(newCapacity);
        void* newData = std::realloc(data_, newSize);
        if (newData == nullptr) {
            OP_LOGE(ACLNN_ERR_INNER, "realloc failed for size %zu", newSize);
            return ACLNN_ERR_INNER;
        }

        // Initialize newly allocated memory
        size_t oldSize = CalculateSize(capacity_);
        if (newSize > oldSize) {
            (void)std::memset(static_cast<uint8_t*>(newData) + oldSize, 0, newSize - oldSize);
        }

        data_ = newData;
        capacity_ = newCapacity;
        OP_LOGI("DynamicBuffer resized to capacity %zu", capacity_);
        return ACLNN_SUCCESS;
    }

    /**
     * @brief Get pointer to the base structure
     */
    T* Data() const { return static_cast<T*>(data_); }

    /**
     * @brief Get current capacity (number of flexible array elements)
     */
    size_t Capacity() const { return capacity_; }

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
    void Allocate()
    {
        size_t size = CalculateSize(capacity_);
        data_ = std::malloc(size);
        if (data_ != nullptr) {
            (void)std::memset(data_, 0, size);
        } else {
            capacity_ = 0;
            OP_LOGE(ACLNN_ERR_INNER, "malloc failed for size %zu", size);
        }
    }

    static size_t CalculateSize(size_t capacity)
    {
        if constexpr (FlexibleElementSize == 0) {
            return sizeof(T) * capacity;
        } else {
            return sizeof(T) + FlexibleElementSize * capacity;
        }
    }

    size_t capacity_;  // Number of elements in flexible array
    void* data_;       // Pointer to allocated memory
};

/**
 * @brief Helper alias for simple POD arrays (no flexible array member)
 */
template<typename T>
using DynamicArray = DynamicBuffer<T, 0>;

/**
 * @brief Helper alias for KernelRunContext with flexible AsyncAnyValue* array
 * Layout: KernelRunContext + AsyncAnyValue*[capacity]
 */
using KernelRunContextBuffer = DynamicBuffer<KernelRunContext, sizeof(AsyncAnyValue*)>;

} // namespace internal
} // namespace op

#endif // __DYNAMIC_BUFFER_H__
