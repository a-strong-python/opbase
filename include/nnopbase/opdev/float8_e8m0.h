/**
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#ifndef OP_API_FLOAT8_E8M0_H
#define OP_API_FLOAT8_E8M0_H

#include <cmath>
#include <cstdint>
#include <limits>
#include <ostream>

#include "opdev/fp16_t.h"
#include "opdev/bfloat16.h"

namespace op {

/**
 * @brief FP8 E8M0 floating-point format (scale format)
 *
 * Format: 8 exponent bits, 0 mantissa bits (unsigned)
 *         +--------+
 *         | EEEEEEEE|
 *         +--------+
 *
 * This is a special format used for scaling factors in MX formats.
 * It represents only positive powers of 2: value = 2^(exponent - bias)
 *
 * Follows OCP Microscaling Formats (MX) v1.0 specification.
 *
 * - Bias: 127
 * - Max value: 2^127 (0xFE, exponent=254)
 * - Min positive value: 2^-126 (0x01, exponent=1)
 * - NaN: 0xFF (exponent=255) - reserved for NaN
 * - Zero is represented by 0x00 (exponent=0)
 * - No infinity encoding (only NaN at 0xFF)
 */
struct float8_e8m0 {
    struct from_bits_t {};
    static constexpr from_bits_t from_bits()
    {
        return from_bits_t();
    }

    uint8_t value;

    // Constants for E8M0 format (unsigned, 8 exponent bits)
    static constexpr int EXP_BITS = 8;
    static constexpr int MAN_BITS = 0;
    static constexpr int EXP_BIAS = 127;
    static constexpr uint8_t EXP_MASK = 0xFF;       // 11111111 (all 8 bits for exponent)
    static constexpr uint8_t MAX_EXP = 0xFE;        // 254 (max normal exponent)
    static constexpr uint8_t NAN_EXP = 0xFF;        // 255 (NaN)
    static constexpr uint8_t ZERO_EXP = 0x00;       // 0 (zero)
    static constexpr uint8_t NAN_VALUE = 0xFF;      // 255 (NaN only, no infinity encoding)

    // Default constructor - initialize to zero
    float8_e8m0() : value(0) {}

    constexpr float8_e8m0(uint8_t bits, [[maybe_unused]] from_bits_t fromBits) : value(bits)
    {
    }

    float8_e8m0(float v)
    {
        value = float_to_float8_e8m0(v).value;
    }

    template<typename T>
    float8_e8m0 &operator=(T other)
    {
        value = float_to_float8_e8m0(static_cast<float>(other)).value;
        return *this;
    }

    operator float() const
    {
        return float8_e8m0_to_float(*this);
    }

    operator double() const
    {
        return static_cast<double>(float8_e8m0_to_float(*this));
    }

    float8_e8m0 &operator=(const double &dVal)
    {
        value = float_to_float8_e8m0(static_cast<float>(dVal)).value;
        return *this;
    }

    // Conversion to fp16_t
    operator fp16_t() const
    {
        return fp16_t(float8_e8m0_to_float(*this));
    }

    // Conversion to bfloat16
    operator bfloat16() const
    {
        return bfloat16(static_cast<float>(*this));
    }

    static constexpr float8_e8m0 epsilon()
    {
        // epsilon = nextafter(1.0) - 1.0 = 2.0 - 1.0 = 1.0
        return float8_e8m0(0x7F, from_bits());  // 2^0 = 1.0
    }

    static constexpr float8_e8m0 highest()
    {
        // 2^127 (exponent=254)
        return float8_e8m0(0xFE, from_bits());
    }

    static constexpr float8_e8m0 lowest()
    {
        // E8M0 is unsigned, lowest positive is min_positive
        return float8_e8m0::min_positive();
    }

    static constexpr float8_e8m0 min_positive()
    {
        // 2^-126 (exponent=1)
        return float8_e8m0(0x01, from_bits());
    }

    static constexpr float8_e8m0 one()
    {
        // 2^0 = 1.0 (exponent=127)
        return float8_e8m0(0x7F, from_bits());
    }

    bool IsZero() const
    {
        return value == 0;
    }

    bool IsNaN() const
    {
        // NaN: exponent = 255
        return value == NAN_VALUE;
    }

    bool IsInf() const
    {
        // E8M0 has no infinity encoding, only NaN at 0xFF
        return false;
    }

    // Get the exponent value (unbiased)
    int32_t GetExponent() const
    {
        if (IsZero() || IsNaN() || IsInf()) {
            return 0;
        }
        return static_cast<int32_t>(value) - EXP_BIAS;
    }

private:
    static float float8_e8m0_to_float(float8_e8m0 fp8)
    {
        if (fp8.IsZero()) {
            return 0.0f;
        }

        if (fp8.IsNaN()) {
            return std::nanf("");
        }

        // E8M0 has no infinity encoding, only NaN at 0xFF

        uint32_t exp = fp8.value;

        // E8M0: value = 2^(exp - 127)
        // FP32: value = 2^(exp - 127) with mantissa = 0
        // For E8M0, the FP32 exponent equals the E8M0 exponent (same bias)

        union {
            uint32_t u;
            float f;
        } result;
        result.u = (exp << 23);  // sign=0, exponent=exp, mantissa=0
        return result.f;
    }

    static float8_e8m0 float_to_float8_e8m0(float f)
    {
        if (std::isnan(f)) {
            return float8_e8m0(NAN_VALUE, from_bits());
        }

        if (f == 0.0f) {
            return float8_e8m0(0x00, from_bits());
        }

        // E8M0 is unsigned, negative values are not representable
        if (f < 0.0f) {
            return float8_e8m0(NAN_VALUE, from_bits());
        }

        // E8M0 has no infinity encoding, clamp to max value (0xFE)
        if (std::isinf(f)) {
            return float8_e8m0(0xFE, from_bits());
        }

        // E8M0 is unsigned, negative values are not representable
        if (f < 0.0f) {
            return float8_e8m0(NAN_VALUE, from_bits());
        }

        // E8M0 can only represent powers of 2
        // Find the exponent such that 2^exp is closest to f
        union {
            uint32_t u;
            float f;
        } fp32;
        fp32.f = f;

        uint32_t fp32_exp = (fp32.u >> 23) & 0xFF;
        uint32_t fp32_man = fp32.u & 0x7FFFFF;

        // Round to nearest power of 2
        // If mantissa >= 0x400000 (0.5), round up the exponent
        if (fp32_man >= 0x400000) {
            fp32_exp++;
        }

        // Handle overflow
        if (fp32_exp > 254) {
            // E8M0 has no infinity encoding, clamp to max value (0xFE)
            return float8_e8m0(0xFE, from_bits());
        }

        // Handle underflow (fp32_exp == 0 means denormal or zero)
        if (fp32_exp == 0) {
            return float8_e8m0(0x00, from_bits());
        }

        // E8M0 stores only the exponent (same bias as FP32)
        return float8_e8m0(static_cast<uint8_t>(fp32_exp), from_bits());
    }
};

inline std::ostream &operator<<(std::ostream &os, const float8_e8m0 &dt)
{
    os << static_cast<float>(dt);
    return os;
}

inline float8_e8m0 operator*(float8_e8m0 a, float8_e8m0 b)
{
    // Multiplying two powers of 2: 2^a * 2^b = 2^(a+b)
    if (a.IsZero() || b.IsZero()) {
        return float8_e8m0(0x00, float8_e8m0::from_bits());
    }
    if (a.IsNaN() || b.IsNaN()) {
        return float8_e8m0(float8_e8m0::NAN_VALUE, float8_e8m0::from_bits());
    }

    int32_t exp_a = a.GetExponent();
    int32_t exp_b = b.GetExponent();
    int32_t exp_result = exp_a + exp_b + float8_e8m0::EXP_BIAS;

    if (exp_result <= 0) {
        return float8_e8m0(0x00, float8_e8m0::from_bits());
    }
    if (exp_result >= 255) {
        // Overflow to max value (E8M0 has no infinity encoding)
        return float8_e8m0(0xFE, float8_e8m0::from_bits());
    }

    return float8_e8m0(static_cast<uint8_t>(exp_result), float8_e8m0::from_bits());
}

inline float8_e8m0 operator/(float8_e8m0 a, float8_e8m0 b)
{
    // Dividing two powers of 2: 2^a / 2^b = 2^(a-b)
    // Check NaN first (highest priority)
    if (a.IsNaN() || b.IsNaN()) {
        return float8_e8m0(float8_e8m0::NAN_VALUE, float8_e8m0::from_bits());
    }
    // Division by zero (including 0/0): E8M0 has no infinity, return NaN
    if (b.IsZero()) {
        return float8_e8m0(float8_e8m0::NAN_VALUE, float8_e8m0::from_bits());
    }
    // Zero divided by non-zero: result is zero
    if (a.IsZero()) {
        return float8_e8m0(0x00, float8_e8m0::from_bits());
    }
    // E8M0 has no infinity encoding, IsInf() always returns false

    int32_t exp_a = a.GetExponent();
    int32_t exp_b = b.GetExponent();
    int32_t exp_result = exp_a - exp_b + float8_e8m0::EXP_BIAS;

    if (exp_result <= 0) {
        return float8_e8m0(0x00, float8_e8m0::from_bits());
    }
    if (exp_result >= 255) {
        // Overflow: E8M0 has no infinity encoding, clamp to max value
        return float8_e8m0(0xFE, float8_e8m0::from_bits());
    }

    return float8_e8m0(static_cast<uint8_t>(exp_result), float8_e8m0::from_bits());
}

inline float8_e8m0 operator-([[maybe_unused]] float8_e8m0 a)
{
    // E8M0 is unsigned, negation is not defined
    return float8_e8m0(float8_e8m0::NAN_VALUE, float8_e8m0::from_bits());
}

inline bool operator==(float8_e8m0 a, float8_e8m0 b)
{
    return a.value == b.value;
}

inline bool operator!=(float8_e8m0 a, float8_e8m0 b)
{
    return a.value != b.value;
}

inline bool operator<(float8_e8m0 a, float8_e8m0 b)
{
    return static_cast<float>(a) < static_cast<float>(b);
}

inline bool operator<=(float8_e8m0 a, float8_e8m0 b)
{
    return static_cast<float>(a) <= static_cast<float>(b);
}

inline bool operator>(float8_e8m0 a, float8_e8m0 b)
{
    return static_cast<float>(a) > static_cast<float>(b);
}

inline bool operator>=(float8_e8m0 a, float8_e8m0 b)
{
    return static_cast<float>(a) >= static_cast<float>(b);
}

inline float8_e8m0 &operator*=(float8_e8m0 &a, float8_e8m0 b)
{
    a = a * b;
    return a;
}

inline float8_e8m0 &operator/=(float8_e8m0 &a, float8_e8m0 b)
{
    a = a / b;
    return a;
}

} // namespace op

namespace std {

template<>
struct hash<op::float8_e8m0> {
    size_t operator()(const op::float8_e8m0 &v) const
    {
        return hash<float>()(static_cast<float>(v));
    }
};

using op::float8_e8m0;

inline bool isinf(const float8_e8m0 &a)
{
    return a.IsInf();
}

inline bool isnan(const float8_e8m0 &a)
{
    return a.IsNaN();
}

inline bool isfinite(const float8_e8m0 &a)
{
    // E8M0 has no infinity encoding, only NaN at 0xFF
    // Zero (0x00) is a valid finite value in this context
    return !a.IsNaN();
}

inline float8_e8m0 abs(const float8_e8m0 &a)
{
    // E8M0 is unsigned, so abs is identity
    return a;
}

inline float8_e8m0 sqrt(const float8_e8m0 &a)
{
    if (a.IsNaN()) {
        return float8_e8m0(float8_e8m0::NAN_VALUE, float8_e8m0::from_bits());
    }
    if (a.IsZero()) {
        return float8_e8m0(0x00, float8_e8m0::from_bits());
    }
    if (a.IsInf()) {
        return a;
    }
    // sqrt(2^n) = 2^(n/2)
    int32_t exp = a.GetExponent();
    if (exp % 2 != 0) {
        exp++;  // Round up for odd exponents
    }
    int32_t new_exp = exp / 2 + float8_e8m0::EXP_BIAS;
    return float8_e8m0(static_cast<uint8_t>(new_exp), float8_e8m0::from_bits());
}

inline float8_e8m0 pow(const float8_e8m0 &a, int n)
{
    if (a.IsNaN()) {
        return a;
    }
    if (a.IsZero()) {
        return float8_e8m0(0x00, float8_e8m0::from_bits());
    }
    // (2^e)^n = 2^(e*n)
    int32_t exp = a.GetExponent();
    int32_t new_exp = exp * n + float8_e8m0::EXP_BIAS;

    if (new_exp <= 0) {
        return float8_e8m0(0x00, float8_e8m0::from_bits());
    }
    if (new_exp >= 255) {
        // Overflow: E8M0 has no infinity encoding, clamp to max value
        return float8_e8m0(0xFE, float8_e8m0::from_bits());
    }

    return float8_e8m0(static_cast<uint8_t>(new_exp), float8_e8m0::from_bits());
}

template<>
class numeric_limits<op::float8_e8m0> {
public:
    static constexpr bool has_infinity = false;  // E8M0 has no infinity encoding
    static constexpr bool has_quiet_NaN = true;
    static constexpr bool has_signaling_NaN = false;
    static constexpr bool is_bounded = true;
    static constexpr bool is_exact = true;
    static constexpr bool is_integer = false;
    static constexpr bool is_iec559 = false;
    static constexpr bool is_modulo = false;
    static constexpr bool is_signed = false;  // E8M0 is unsigned
    static constexpr bool is_specialized = true;
    static constexpr int digits = 0;  // No mantissa bits
    static constexpr int digits10 = 0;
    static constexpr int max_digits10 = 0;
    static constexpr int min_exponent = -126;
    static constexpr int min_exponent10 = -38;
    static constexpr int max_exponent = 127;
    static constexpr int max_exponent10 = 38;
    static constexpr int radix = 2;
    static constexpr float round_error()
    {
        return 1.0f;  // No fractional precision
    }
    static constexpr float denorm_min()
    {
        return 0.0f;  // No denormals
    }

    static constexpr op::float8_e8m0 min()
    {
        return op::float8_e8m0::min_positive();
    }
    static constexpr op::float8_e8m0 lowest()
    {
        return op::float8_e8m0::min_positive();  // Unsigned, lowest = min
    }
    static constexpr op::float8_e8m0 max()
    {
        return op::float8_e8m0::highest();
    }
    static constexpr op::float8_e8m0 epsilon()
    {
        return op::float8_e8m0::epsilon();
    }
    static constexpr op::float8_e8m0 infinity()
    {
        // E8M0 has no infinity encoding, return max value
        return op::float8_e8m0::highest();
    }
    static constexpr op::float8_e8m0 quiet_NaN()
    {
        return op::float8_e8m0(op::float8_e8m0::NAN_VALUE, op::float8_e8m0::from_bits());
    }
    static constexpr op::float8_e8m0 signaling_NaN()
    {
        return quiet_NaN();
    }
};

} // namespace std

#endif // OP_API_FLOAT8_E8M0_H
