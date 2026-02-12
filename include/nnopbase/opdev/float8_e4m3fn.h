/**
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#ifndef OP_API_FLOAT8_E4M3FN_H
#define OP_API_FLOAT8_E4M3FN_H

#include <cmath>
#include <cstdint>
#include <limits>
#include <ostream>

#include "opdev/fp16_t.h"
#include "opdev/bfloat16.h"

namespace op {

/**
 * @brief FP8 E4M3FN floating-point format (OCP standard)
 *
 * Format: 1 sign bit, 4 exponent bits, 3 mantissa bits (FN = Finite Number)
 *         +---+----+---+
 *         | S | EEEE|MMM|
 *         +---+----+---+
 *
 * - Bias: 7
 * - Max normal value: 448 (0x7E)
 * - Min positive normal: 2^-6 = 0.015625 (0x08)
 * - Supports NaN (0x7F, 0xFF only)
 * - No infinity representation (max finite value is 448)
 */
struct float8_e4m3fn {
    struct from_bits_t {};
    static constexpr from_bits_t from_bits()
    {
        return from_bits_t();
    }

    uint8_t value;

    // Constants for E4M3FN format
    static constexpr int EXP_BITS = 4;
    static constexpr int MAN_BITS = 3;
    static constexpr int EXP_BIAS = 7;
    static constexpr uint8_t SIGN_MASK = 0x80;      // 1 0000 000
    static constexpr uint8_t EXP_MASK = 0x78;       // 0 1111 000
    static constexpr uint8_t MAN_MASK = 0x07;       // 0 0000 111
    static constexpr uint8_t MAX_EXP = 0x0F;        // 1111
    static constexpr uint8_t NAN_VALUE = 0x7F;      // 0 1111 111
    static constexpr uint8_t NEG_NAN_VALUE = 0xFF;  // 1 1111 111

    // Default constructor - initialize to zero
    float8_e4m3fn() : value(0) {}

    constexpr float8_e4m3fn(uint8_t bits, [[maybe_unused]] from_bits_t fromBits) : value(bits)
    {
    }

    float8_e4m3fn(float v)
    {
        value = float_to_float8_e4m3fn(v).value;
    }

    template<typename T>
    float8_e4m3fn &operator=(T other)
    {
        value = float_to_float8_e4m3fn(static_cast<float>(other)).value;
        return *this;
    }

    operator float() const
    {
        return float8_e4m3fn_to_float(*this);
    }

    operator double() const
    {
        return static_cast<double>(float8_e4m3fn_to_float(*this));
    }

    float8_e4m3fn &operator=(const double &dVal)
    {
        value = float_to_float8_e4m3fn(static_cast<float>(dVal)).value;
        return *this;
    }

    // Conversion to fp16_t
    operator fp16_t() const
    {
        return fp16_t(float8_e4m3fn_to_float(*this));
    }

    // Conversion to bfloat16
    operator bfloat16() const
    {
        return bfloat16(static_cast<float>(*this));
    }

    static constexpr float8_e4m3fn epsilon()
    {
        // 2^-3 = 0.125
        return float8_e4m3fn(0x20, from_bits());  // 0 0100 000 = 1.0, so epsilon is one mantissa step at 1.0
    }

    static constexpr float8_e4m3fn highest()
    {
        // 448.0 = 0x7E (0 1111 110)
        return float8_e4m3fn(0x7E, from_bits());
    }

    static constexpr float8_e4m3fn lowest()
    {
        // -448.0 = 0xFE (1 1111 110)
        return float8_e4m3fn(0xFE, from_bits());
    }

    static constexpr float8_e4m3fn min_positive_normal()
    {
        // 2^-6 = 0.015625 = 0x08 (0 0001 000)
        return float8_e4m3fn(0x08, from_bits());
    }

    bool IsZero() const
    {
        return (value & 0x7F) == 0;
    }

    bool IsNaN() const
    {
        return value == NAN_VALUE || value == NEG_NAN_VALUE;
    }

    bool IsInf() const
    {
        // E4M3FN has no infinity representation
        return false;
    }

private:
    union FP32 {
        uint32_t u;
        float f;
    };

    static float float8_e4m3fn_to_float(float8_e4m3fn fp8)
    {
        if (fp8.IsZero()) {
            return (fp8.value & SIGN_MASK) ? -0.0f : 0.0f;
        }

        if (fp8.IsNaN()) {
            return std::nanf("");
        }

        uint32_t sign = (fp8.value & SIGN_MASK) >> 7;
        uint32_t exp = (fp8.value & EXP_MASK) >> MAN_BITS;
        uint32_t man = fp8.value & MAN_MASK;

        // FP32: 1 sign, 8 exp (bias 127), 23 man
        // FP8 E4M3FN: 1 sign, 4 exp (bias 7), 3 man
        // Using FP32_EXP_BIAS and FP32_MAN_LEN from fp16_t.h

        int32_t fp32_exp = static_cast<int32_t>(exp) - EXP_BIAS + FP32_EXP_BIAS;
        uint32_t fp32_man = man << (FP32_MAN_LEN - MAN_BITS);

        if (exp == 0) {
            // Denormalized number
            if (man != 0) {
                // Normalize: shift mantissa left until leading 1
                int shift = 0;
                while ((man & (1 << MAN_BITS)) == 0) {
                    man <<= 1;
                    shift++;
                }
                man &= MAN_MASK;  // Remove implicit leading 1
                fp32_exp = 1 - EXP_BIAS + FP32_EXP_BIAS - shift;
                fp32_man = man << (FP32_MAN_LEN - MAN_BITS);
            }
        } else {
            // Normal number - add implicit leading 1
            fp32_man |= (1 << FP32_MAN_LEN);
        }

        FP32 result;
        result.u = (sign << 31) | ((fp32_exp & 0xFF) << FP32_MAN_LEN) | (fp32_man & 0x7FFFFF);
        return result.f;
    }

    static float8_e4m3fn float_to_float8_e4m3fn(float f)
    {
        if (std::isnan(f)) {
            return float8_e4m3fn(NAN_VALUE, from_bits());
        }

        FP32 fp32;
        fp32.f = f;
        uint32_t sign = (fp32.u >> 31) & 1;
        uint32_t exp = (fp32.u >> 23) & 0xFF;
        uint32_t man = fp32.u & 0x7FFFFF;

        // Using FP32_EXP_BIAS and FP32_MAN_LEN from fp16_t.h

        if (exp == 0 && man == 0) {
            // Zero
            return float8_e4m3fn(static_cast<uint8_t>(sign << 7), from_bits());
        }

        if (std::isinf(f)) {
            // E4M3FN has no infinity, clamp to max value
            return float8_e4m3fn(static_cast<uint8_t>((sign << 7) | 0x7E), from_bits());
        }

        // Calculate E4M3FN exponent
        int32_t fp8_exp;
        uint32_t fp8_man;

        if (exp == 0) {
            // Denormalized FP32 input
            fp8_exp = 1 - FP32_EXP_BIAS + EXP_BIAS;
            // Normalize the FP32 denormal
            while ((man & 0x800000) == 0) {
                man <<= 1;
                fp8_exp--;
            }
            man &= 0x7FFFFF;
        } else {
            fp8_exp = static_cast<int32_t>(exp) - FP32_EXP_BIAS + EXP_BIAS;
        }

        // Round mantissa from 23 bits to 3 bits with round-to-nearest-even
        int mantissa_shift = FP32_MAN_LEN - MAN_BITS;
        uint32_t man_round_bit = (man >> (mantissa_shift - 1)) & 1;
        uint32_t man_sticky_bits = (man & ((1 << (mantissa_shift - 1)) - 1)) ? 1 : 0;
        uint32_t man_lsb = (man >> mantissa_shift) & 1;

        fp8_man = man >> mantissa_shift;
        if (man_round_bit && (man_sticky_bits || man_lsb)) {
            fp8_man++;
            if (fp8_man > MAN_MASK) {
                fp8_man = 0;
                fp8_exp++;
            }
        }

        // Handle overflow/underflow
        if (fp8_exp <= 0) {
            // Underflow to zero or denormal
            if (fp8_exp < -MAN_BITS) {
                return float8_e4m3fn(static_cast<uint8_t>(sign << 7), from_bits());
            }
            // Create denormal
            fp8_man = (fp8_man | (1 << MAN_BITS)) >> (1 - fp8_exp);
            fp8_exp = 0;
        } else if (fp8_exp >= MAX_EXP) {
            // Overflow - clamp to max value (E4M3FN has no infinity)
            return float8_e4m3fn(static_cast<uint8_t>((sign << 7) | 0x7E), from_bits());
        }

        uint8_t result = static_cast<uint8_t>((sign << 7) | (fp8_exp << MAN_BITS) | (fp8_man & MAN_MASK));
        return float8_e4m3fn(result, from_bits());
    }
};

inline std::ostream &operator<<(std::ostream &os, const float8_e4m3fn &dt)
{
    os << static_cast<float>(dt);
    return os;
}

inline float8_e4m3fn operator+(float8_e4m3fn a, float8_e4m3fn b)
{
    return float8_e4m3fn(static_cast<float>(a) + static_cast<float>(b));
}

inline float8_e4m3fn operator-(float8_e4m3fn a, float8_e4m3fn b)
{
    return float8_e4m3fn(static_cast<float>(a) - static_cast<float>(b));
}

inline float8_e4m3fn operator*(float8_e4m3fn a, float8_e4m3fn b)
{
    return float8_e4m3fn(static_cast<float>(a) * static_cast<float>(b));
}

inline float8_e4m3fn operator/(float8_e4m3fn a, float8_e4m3fn b)
{
    // Division by zero: E4M3FN has no infinity encoding, return NaN
    if (b.IsZero()) {
        return float8_e4m3fn(float8_e4m3fn::NAN_VALUE, float8_e4m3fn::from_bits());
    }
    return float8_e4m3fn(static_cast<float>(a) / static_cast<float>(b));
}

inline float8_e4m3fn operator-(float8_e4m3fn a)
{
    a.value ^= float8_e4m3fn::SIGN_MASK;
    return a;
}

inline bool operator==(float8_e4m3fn a, float8_e4m3fn b)
{
    return a.value == b.value;
}

inline bool operator!=(float8_e4m3fn a, float8_e4m3fn b)
{
    return a.value != b.value;
}

inline bool operator<(float8_e4m3fn a, float8_e4m3fn b)
{
    return static_cast<float>(a) < static_cast<float>(b);
}

inline bool operator<=(float8_e4m3fn a, float8_e4m3fn b)
{
    return static_cast<float>(a) <= static_cast<float>(b);
}

inline bool operator>(float8_e4m3fn a, float8_e4m3fn b)
{
    return static_cast<float>(a) > static_cast<float>(b);
}

inline bool operator>=(float8_e4m3fn a, float8_e4m3fn b)
{
    return static_cast<float>(a) >= static_cast<float>(b);
}

inline float8_e4m3fn &operator+=(float8_e4m3fn &a, float8_e4m3fn b)
{
    a = a + b;
    return a;
}

inline float8_e4m3fn &operator-=(float8_e4m3fn &a, float8_e4m3fn b)
{
    a = a - b;
    return a;
}

inline float8_e4m3fn &operator*=(float8_e4m3fn &a, float8_e4m3fn b)
{
    a = a * b;
    return a;
}

inline float8_e4m3fn &operator/=(float8_e4m3fn &a, float8_e4m3fn b)
{
    a = a / b;
    return a;
}

inline float8_e4m3fn operator++(float8_e4m3fn &a)
{
    a += float8_e4m3fn(1.0f);
    return a;
}

inline float8_e4m3fn operator--(float8_e4m3fn &a)
{
    a -= float8_e4m3fn(1.0f);
    return a;
}

inline float8_e4m3fn operator++(float8_e4m3fn &a, int)
{
    float8_e4m3fn original_value = a;
    ++a;
    return original_value;
}

inline float8_e4m3fn operator--(float8_e4m3fn &a, int)
{
    float8_e4m3fn original_value = a;
    --a;
    return original_value;
}

} // namespace op

namespace std {

template<>
struct hash<op::float8_e4m3fn> {
    size_t operator()(const op::float8_e4m3fn &v) const
    {
        return hash<float>()(static_cast<float>(v));
    }
};

using op::float8_e4m3fn;

inline bool isinf(const float8_e4m3fn &a [[maybe_unused]])
{
    return false;  // E4M3FN has no infinity
}

inline bool isnan(const float8_e4m3fn &a)
{
    return a.IsNaN();
}

inline bool isfinite(const float8_e4m3fn &a)
{
    return !a.IsNaN();
}

inline float8_e4m3fn abs(const float8_e4m3fn &a)
{
    return float8_e4m3fn(std::abs(static_cast<float>(a)));
}

inline float8_e4m3fn exp(const float8_e4m3fn &a)
{
    return float8_e4m3fn(std::exp(static_cast<float>(a)));
}

inline float8_e4m3fn log(const float8_e4m3fn &a)
{
    return float8_e4m3fn(std::log(static_cast<float>(a)));
}

inline float8_e4m3fn sqrt(const float8_e4m3fn &a)
{
    return float8_e4m3fn(std::sqrt(static_cast<float>(a)));
}

inline float8_e4m3fn pow(const float8_e4m3fn &a, const float8_e4m3fn &b)
{
    return float8_e4m3fn(std::pow(static_cast<float>(a), static_cast<float>(b)));
}

inline float8_e4m3fn sin(const float8_e4m3fn &a)
{
    return float8_e4m3fn(std::sin(static_cast<float>(a)));
}

inline float8_e4m3fn cos(const float8_e4m3fn &a)
{
    return float8_e4m3fn(std::cos(static_cast<float>(a)));
}

inline float8_e4m3fn tanh(const float8_e4m3fn &a)
{
    return float8_e4m3fn(std::tanh(static_cast<float>(a)));
}

inline float8_e4m3fn floor(const float8_e4m3fn &a)
{
    return float8_e4m3fn(std::floor(static_cast<float>(a)));
}

inline float8_e4m3fn ceil(const float8_e4m3fn &a)
{
    return float8_e4m3fn(std::ceil(static_cast<float>(a)));
}

template<>
class numeric_limits<op::float8_e4m3fn> {
public:
    static constexpr bool has_infinity = false;
    static constexpr bool has_quiet_NaN = true;
    static constexpr bool has_signaling_NaN = false;
    static constexpr bool is_bounded = true;
    static constexpr bool is_exact = false;
    static constexpr bool is_integer = false;
    static constexpr bool is_iec559 = false;
    static constexpr bool is_modulo = false;
    static constexpr bool is_signed = true;
    static constexpr bool is_specialized = true;
    static constexpr int digits = 3;
    static constexpr int digits10 = 0;
    static constexpr int max_digits10 = 2;
    static constexpr int min_exponent = -6;
    static constexpr int min_exponent10 = -1;
    static constexpr int max_exponent = 9;
    static constexpr int max_exponent10 = 2;
    static constexpr int radix = 2;
    static constexpr float round_error()
    {
        return 0.5f;
    }
    static constexpr float denorm_min()
    {
        return 0.001953125f;  // 2^-9
    }

    static constexpr op::float8_e4m3fn min()
    {
        return op::float8_e4m3fn::min_positive_normal();
    }
    static constexpr op::float8_e4m3fn lowest()
    {
        return op::float8_e4m3fn::lowest();
    }
    static constexpr op::float8_e4m3fn max()
    {
        return op::float8_e4m3fn::highest();
    }
    static constexpr op::float8_e4m3fn epsilon()
    {
        return op::float8_e4m3fn::epsilon();
    }
    static constexpr op::float8_e4m3fn infinity()
    {
        return op::float8_e4m3fn::highest();  // No infinity, return max
    }
    static constexpr op::float8_e4m3fn quiet_NaN()
    {
        return op::float8_e4m3fn(op::float8_e4m3fn::NAN_VALUE, op::float8_e4m3fn::from_bits());
    }
    static constexpr op::float8_e4m3fn signaling_NaN()
    {
        return quiet_NaN();
    }
};

} // namespace std

#endif // OP_API_FLOAT8_E4M3FN_H
