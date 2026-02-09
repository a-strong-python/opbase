/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

/*!
 * \file math_util.h
 * \brief common math opeator funcions
 */

#ifndef OP_COMMON_OP_HOST_UTIL_MATH_UTIL_H
#define OP_COMMON_OP_HOST_UTIL_MATH_UTIL_H

#include <cstdint>
#include <algorithm>
#include <cmath>
#include <limits>
#include "op_common/op_host/util/opbase_export.h"

namespace Ops {
namespace Base {
constexpr int32_t SHIFT_2_BITS = 2;
constexpr int32_t SHIFT_4_BITS = 4;
constexpr int32_t SHIFT_8_BITS = 8;
constexpr int32_t SHIFT_16_BITS = 16;
constexpr int32_t SHIFT_32_BITS = 32;

constexpr uint32_t kRolScrambleLeft = 15;
constexpr uint32_t kRolScrambleRight = 17;
constexpr uint32_t kRolBodyLeft = 13;
constexpr uint32_t kRolBodyRight = 19;
constexpr uint32_t kChunkOffset = 5;
constexpr uint32_t kRolTailLeft = 8;
constexpr uint32_t kRolTailRight = 13;
constexpr uint32_t kReadSize = 16;
/**
 * if y is 0, return x
 */
template <typename T>
auto FloorDiv(T x, T y) -> typename std::enable_if<std::is_integral<T>::value, T>::type
{
    return y == 0 ? x : x / y;
}

/**
 * if align is 0, return 0
 */
template <typename T>
auto FloorAlign(T x, T align) -> typename std::enable_if<std::is_integral<T>::value, T>::type
{
    return align == 0 ? 0 : x / align * align;
}

/**
 * if y is 0, return x
 */
template <typename T>
auto CeilDiv(T x, T y) -> typename std::enable_if<std::is_signed<T>::value, T>::type
{
    if (y != 0 && x != 0) {
        const T quotient = x / y;
        return (x % y != 0 && ((x ^ y) >= 0)) ? (quotient + 1) : quotient;
    }

    return x;
}

/**
 * if y is 0, return x
 */
template <typename T>
auto CeilDiv(T x, T y) -> typename std::enable_if<std::is_unsigned<T>::value, T>::type
{
    if (y != 0 && x != 0) {
        const T quotient = x / y;
        return (x % y != 0) ? (quotient + 1) : quotient;
    }

    return x;
}

/**
 * if align is 0, return 0
 */
template <typename T>
auto CeilAlign(T x, T align) -> typename std::enable_if<std::is_integral<T>::value, T>::type
{
    if (align == 0) {
        return 0;
    }
    T div = CeilDiv(x, align);
    if (div > std::numeric_limits<T>::max() / align) {
        return std::numeric_limits<T>::max();
    }
    return div * align;
}

template <typename T>
auto IsFloatEqual(T a, T b) -> typename std::enable_if<std::is_floating_point<T>::value, bool>::type
{
    if (std::isnan(a) || std::isnan(b)) {
        return false;
    }
    if (std::isinf(a) || std::isinf(b)) {
        return std::signbit(a) == std::signbit(b);
    }
    return fabs(a - b) <= std::numeric_limits<T>::epsilon();
}

[[maybe_unused]] static uint64_t LastPow2(uint64_t n)
{
    n |= (n >> 1);
    n |= (n >> SHIFT_2_BITS);
    n |= (n >> SHIFT_4_BITS);
    n |= (n >> SHIFT_8_BITS);
    n |= (n >> SHIFT_16_BITS);
    n |= (n >> SHIFT_32_BITS);

    return std::max(static_cast<uint64_t>(1), n - (n >> 1));
}

[[maybe_unused]] static inline uint32_t MurmurScramble(uint32_t key)
{
    key *= static_cast<uint32_t>(0xcc9e2d51);
    key = (key << kRolScrambleLeft) | (key >> kRolScrambleRight);
    key *= static_cast<uint32_t>(0x1b873593);
    return key;
}

[[maybe_unused]] static uint32_t MurmurHash(const void* src, uint32_t srcLen, uint32_t seed = 271828)
{
    const uint32_t* key = static_cast<const uint32_t*>(src);
    uint32_t hash_key = seed;
    uint32_t tmp_key;
    // Read in blocks of 4
    for (uint32_t i = srcLen >> 2; i > 0U; i--) {
        // Get a source of differing results across endiannesses.
        tmp_key = *key;
        key++;
        hash_key ^= MurmurScramble(tmp_key);
        hash_key = (hash_key << kRolBodyLeft) | (hash_key >> kRolBodyRight);
        hash_key = hash_key * kChunkOffset + 0xe6546b64;
    }
    // Process the rest
    const uint8_t* rest_key = static_cast<const uint8_t*>(src);
    tmp_key = 0U;
    for (uint32_t i = srcLen & 3U; i != 0; i--) {
        tmp_key <<= kRolTailLeft;
        tmp_key |= rest_key[i - 1U];
    }
    hash_key ^= MurmurScramble(tmp_key);
    // Finalize
    hash_key ^= srcLen;
    hash_key ^= hash_key >> kReadSize;
    hash_key *= 0x85ebca6b;
    hash_key ^= hash_key >> kRolTailRight;
    hash_key *= 0xc2b2ae35;
    hash_key ^= hash_key >> kReadSize;
    return hash_key;
}

struct SplitResult {
    int32_t splitCount = 0;
    int64_t splitFactor = 0;
    int64_t splitTailFactor = 0;
};

[[maybe_unused]] static bool SplitIntoEqualByParts(int64_t splitLen, int32_t parts, SplitResult& splitResult)
{
    if (splitLen <= 0 || parts <= 0) {
        return false;
    }
    splitResult.splitCount = splitLen < parts ? splitLen : parts;
    splitResult.splitFactor = CeilDiv(splitLen, static_cast<int64_t>(splitResult.splitCount));
    splitResult.splitCount = CeilDiv(splitLen, splitResult.splitFactor);
    splitResult.splitTailFactor =
        (splitLen % splitResult.splitFactor == 0) ? splitResult.splitFactor : splitLen % splitResult.splitFactor;
    return true;
}

[[maybe_unused]] static bool SplitIntoEqualByFactor(int64_t splitLen, int32_t factor, SplitResult& splitResult)
{
    if (splitLen <= 0 || factor <= 0) {
        return false;
    }
    splitResult.splitFactor = splitLen < factor ? splitLen : factor;
    splitResult.splitCount = CeilDiv(splitLen, static_cast<int64_t>(splitResult.splitFactor));
    splitResult.splitTailFactor =
        (splitLen % splitResult.splitFactor == 0) ? splitResult.splitFactor : splitLen % splitResult.splitFactor;
    splitResult.splitFactor = (splitResult.splitCount == 1) ? 0 : splitResult.splitFactor;
    return true;
}
} // namespace Base
} // namespace Ops

#endif // OP_COMMON_OP_HOST_UTIL_MATH_UTIL_H
