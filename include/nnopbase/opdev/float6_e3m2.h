/**
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#ifndef OP_API_FLOAT6_E3M2_H
#define OP_API_FLOAT6_E3M2_H

#include <cmath>
#include <cstdint>
#include <limits>
#include <ostream>

#include "opdev/fp16_t.h"
#include "opdev/bfloat16.h"

namespace op {

/**
 * @brief FP6 E3M2 floating-point format (OCP MX MXFP6)
 *
 * Format: 1 sign bit, 3 exponent bits, 2 mantissa bits
 *         +---+-----+--+
 *         | S | EEE |MM|
 *         +---+-----+--+
 *
 * Follows OCP Microscaling Formats (MX) v1.0 specification.
 *
 * - Bias: 3
 * - Max normal value: 28.0 (0x1F = 0 111 11, exp=7, man=3 -> 2^4 * 1.75 = 28.0)
 * - Min normal value: -28.0 (0x3F = 1 111 11)
 * - Min positive normal: 2^-2 = 0.25 (0x04 = 0 001 00)
 * - Min positive denorm: 2^(1-bias) * (man/4) = 0.0625 (0x01 = 0 000 01)
 * - No NaN representation (all bit patterns are valid numbers)
 * - No infinity representation
 */
struct float6_e3m2 {
    struct from_bits_t {};
    static constexpr from_bits_t from_bits()
    {
        return from_bits_t();
    }

    uint8_t value;

    // Constants for E3M2 format (OCP MX MXFP6)
    static constexpr int EXP_BITS = 3;
    static constexpr int MAN_BITS = 2;
    static constexpr int EXP_BIAS = 3;
    static constexpr uint8_t SIGN_MASK = 0x20;      // 1 000 00 (bit 5)
    static constexpr uint8_t EXP_MASK = 0x1C;       // 0 111 00 (bits 4-2)
    static constexpr uint8_t MAN_MASK = 0x03;       // 0 000 11 (bits 1-0)
    static constexpr uint8_t MAX_EXP = 0x07;        // 111

    // Default constructor - initialize to zero
    float6_e3m2() : value(0) {}

    constexpr float6_e3m2(uint8_t bits, [[maybe_unused]] from_bits_t fromBits) : value(bits & 0x3F)
    {
    }

    float6_e3m2(float v)
    {
        value = float_to_float6_e3m2(v).value;
    }

    template<typename T>
    float6_e3m2 &operator=(T other)
    {
        value = float_to_float6_e3m2(static_cast<float>(other)).value;
        return *this;
    }

    operator float() const
    {
        return float6_e3m2_to_float(*this);
    }

    operator double() const
    {
        return static_cast<double>(float6_e3m2_to_float(*this));
    }

    float6_e3m2 &operator=(const double &dVal)
    {
        value = float_to_float6_e3m2(static_cast<float>(dVal)).value;
        return *this;
    }

    // Conversion to fp16_t
    operator fp16_t() const
    {
        return fp16_t(float6_e3m2_to_float(*this));
    }

    // Conversion to bfloat16
    operator bfloat16() const
    {
        return bfloat16(static_cast<float>(*this));
    }

    static constexpr float6_e3m2 epsilon()
    {
        // 2^-2 = 0.25 (the difference between 1.0 and next representable value)
        return float6_e3m2(0x04, from_bits());  // 0 001 00 = 2^(1-3) * 1.0 = 0.25
    }

    static constexpr float6_e3m2 highest()
    {
        // 28.0 = 0x1F (0 111 11) -> exp=7, man=3 -> 2^4 * 1.75 = 28.0
        // OCP MX E3M2 has no NaN, all bit patterns are valid
        return float6_e3m2(0x1F, from_bits());
    }

    static constexpr float6_e3m2 lowest()
    {
        return float6_e3m2(0x3F, from_bits());  // 1 111 11 = -28.0
    }

    static constexpr float6_e3m2 min_positive_normal()
    {
        // 2^-2 = 0.25 (0 001 00)
        return float6_e3m2(0x04, from_bits());
    }

    bool IsZero() const
    {
        return (value & 0x1F) == 0;  // 排除符号位
    }

    bool IsNaN() const
    {
        // OCP MX E3M2 has no NaN representation
        // All bit patterns represent valid numbers
        return false;
    }

    bool IsInf() const
    {
        // E3M2 has no infinity representation
        return false;
    }

private:
    union FP32 {
        uint32_t u;
        float f;
    };

    static float float6_e3m2_to_float(float6_e3m2 fp6)
    {
        if (fp6.IsZero()) {
            return (fp6.value & SIGN_MASK) ? -0.0f : 0.0f;
        }

        // OCP MX E3M2 has no NaN, all bit patterns are valid numbers

        uint32_t sign = (fp6.value & SIGN_MASK) >> 5;
        uint32_t exp = (fp6.value & EXP_MASK) >> MAN_BITS;
        uint32_t man = fp6.value & MAN_MASK;

        // FP32: 1 sign, 8 exp (bias 127), 23 man
        // FP6 E3M2: 1 sign, 3 exp (bias 3), 2 man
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

    static float6_e3m2 float_to_float6_e3m2(float f)
    {
        // OCP MX E3M2 has no NaN, clamp NaN input to max value (preserving sign)
        if (std::isnan(f)) {
            FP32 fp32_nan;
            fp32_nan.f = f;
            uint32_t sign = (fp32_nan.u >> 31) & 1;
            // Clamp to max: 0x1F for positive (+28.0), 0x3F for negative (-28.0)
            return float6_e3m2(static_cast<uint8_t>((sign << 5) | 0x1F), from_bits());
        }

        FP32 fp32;
        fp32.f = f;
        uint32_t sign = (fp32.u >> 31) & 1;
        uint32_t exp = (fp32.u >> 23) & 0xFF;
        uint32_t man = fp32.u & 0x7FFFFF;

        // Using FP32_EXP_BIAS and FP32_MAN_LEN from fp16_t.h

        if (exp == 0 && man == 0) {
            // Zero
            return float6_e3m2(static_cast<uint8_t>(sign << 5), from_bits());
        }

        if (std::isinf(f)) {
            // E3M2 has no infinity, clamp to max value
            // 0x1F = 0 111 11 = +28.0, 0x3F = 1 111 11 = -28.0
            return float6_e3m2(static_cast<uint8_t>((sign << 5) | 0x1F), from_bits());
        }

        // Calculate E3M2 exponent
        int32_t fp6_exp;
        uint32_t fp6_man;

        if (exp == 0) {
            // Denormalized FP32 input
            fp6_exp = 1 - FP32_EXP_BIAS + EXP_BIAS;
            while ((man & 0x800000) == 0) {
                man <<= 1;
                fp6_exp--;
            }
            man &= 0x7FFFFF;
        } else {
            fp6_exp = static_cast<int32_t>(exp) - FP32_EXP_BIAS + EXP_BIAS;
        }

        // Round mantissa from 23 bits to 2 bits with round-to-nearest-even
        int mantissa_shift = FP32_MAN_LEN - MAN_BITS;
        uint32_t man_round_bit = (man >> (mantissa_shift - 1)) & 1;
        uint32_t man_sticky_bits = (man & ((1 << (mantissa_shift - 1)) - 1)) ? 1 : 0;
        uint32_t man_lsb = (man >> mantissa_shift) & 1;

        fp6_man = man >> mantissa_shift;
        if (man_round_bit && (man_sticky_bits || man_lsb)) {
            fp6_man++;
            if (fp6_man > MAN_MASK) {
                fp6_man = 0;
                fp6_exp++;
            }
        }

        // Handle overflow/underflow
        if (fp6_exp <= 0) {
            if (fp6_exp < -MAN_BITS) {
                return float6_e3m2(static_cast<uint8_t>(sign << 5), from_bits());
            }
            fp6_man = (fp6_man | (1 << MAN_BITS)) >> (1 - fp6_exp);
            fp6_exp = 0;
        } else if (fp6_exp >= static_cast<int32_t>(MAX_EXP + 1)) {
            // Overflow - for E3M2, max exp is 7
            // OCP MX E3M2 has no NaN, clamp to max value (preserving sign)
            // 0x1F = +28.0, 0x3F = -28.0
            return float6_e3m2(static_cast<uint8_t>((sign << 5) | 0x1F), from_bits());
        }

        uint8_t result = static_cast<uint8_t>((sign << 5) | (fp6_exp << MAN_BITS) | (fp6_man & MAN_MASK));
        return float6_e3m2(result, from_bits());
    }
};

inline std::ostream &operator<<(std::ostream &os, const float6_e3m2 &dt)
{
    os << static_cast<float>(dt);
    return os;
}

inline float6_e3m2 operator+(float6_e3m2 a, float6_e3m2 b)
{
    return float6_e3m2(static_cast<float>(a) + static_cast<float>(b));
}

inline float6_e3m2 operator-(float6_e3m2 a, float6_e3m2 b)
{
    return float6_e3m2(static_cast<float>(a) - static_cast<float>(b));
}

inline float6_e3m2 operator*(float6_e3m2 a, float6_e3m2 b)
{
    return float6_e3m2(static_cast<float>(a) * static_cast<float>(b));
}

inline float6_e3m2 operator/(float6_e3m2 a, float6_e3m2 b)
{
    return float6_e3m2(static_cast<float>(a) / static_cast<float>(b));
}

inline float6_e3m2 operator-(float6_e3m2 a)
{
    a.value ^= float6_e3m2::SIGN_MASK;
    return a;
}

inline bool operator==(float6_e3m2 a, float6_e3m2 b)
{
    return a.value == b.value;
}

inline bool operator!=(float6_e3m2 a, float6_e3m2 b)
{
    return a.value != b.value;
}

inline bool operator<(float6_e3m2 a, float6_e3m2 b)
{
    return static_cast<float>(a) < static_cast<float>(b);
}

inline bool operator<=(float6_e3m2 a, float6_e3m2 b)
{
    return static_cast<float>(a) <= static_cast<float>(b);
}

inline bool operator>(float6_e3m2 a, float6_e3m2 b)
{
    return static_cast<float>(a) > static_cast<float>(b);
}

inline bool operator>=(float6_e3m2 a, float6_e3m2 b)
{
    return static_cast<float>(a) >= static_cast<float>(b);
}

inline float6_e3m2 &operator+=(float6_e3m2 &a, float6_e3m2 b)
{
    a = a + b;
    return a;
}

inline float6_e3m2 &operator-=(float6_e3m2 &a, float6_e3m2 b)
{
    a = a - b;
    return a;
}

inline float6_e3m2 &operator*=(float6_e3m2 &a, float6_e3m2 b)
{
    a = a * b;
    return a;
}

inline float6_e3m2 &operator/=(float6_e3m2 &a, float6_e3m2 b)
{
    a = a / b;
    return a;
}

inline float6_e3m2 operator++(float6_e3m2 &a)
{
    a += float6_e3m2(1.0f);
    return a;
}

inline float6_e3m2 operator--(float6_e3m2 &a)
{
    a -= float6_e3m2(1.0f);
    return a;
}

inline float6_e3m2 operator++(float6_e3m2 &a, int)
{
    float6_e3m2 original_value = a;
    ++a;
    return original_value;
}

inline float6_e3m2 operator--(float6_e3m2 &a, int)
{
    float6_e3m2 original_value = a;
    --a;
    return original_value;
}

} // namespace op

namespace std {

template<>
struct hash<op::float6_e3m2> {
    size_t operator()(const op::float6_e3m2 &v) const
    {
        return hash<float>()(static_cast<float>(v));
    }
};

using op::float6_e3m2;

inline bool isinf(const float6_e3m2 &a [[maybe_unused]])
{
    return false;  // E3M2 has no infinity
}

inline bool isnan(const float6_e3m2 &a [[maybe_unused]])
{
    return false;  // OCP MX E3M2 has no NaN
}

inline bool isfinite(const float6_e3m2 &a [[maybe_unused]])
{
    return true;  // All bit patterns are valid finite numbers
}

inline float6_e3m2 abs(const float6_e3m2 &a)
{
    return float6_e3m2(std::abs(static_cast<float>(a)));
}

inline float6_e3m2 exp(const float6_e3m2 &a)
{
    return float6_e3m2(std::exp(static_cast<float>(a)));
}

inline float6_e3m2 log(const float6_e3m2 &a)
{
    return float6_e3m2(std::log(static_cast<float>(a)));
}

inline float6_e3m2 sqrt(const float6_e3m2 &a)
{
    return float6_e3m2(std::sqrt(static_cast<float>(a)));
}

inline float6_e3m2 pow(const float6_e3m2 &a, const float6_e3m2 &b)
{
    return float6_e3m2(std::pow(static_cast<float>(a), static_cast<float>(b)));
}

inline float6_e3m2 sin(const float6_e3m2 &a)
{
    return float6_e3m2(std::sin(static_cast<float>(a)));
}

inline float6_e3m2 cos(const float6_e3m2 &a)
{
    return float6_e3m2(std::cos(static_cast<float>(a)));
}

inline float6_e3m2 tanh(const float6_e3m2 &a)
{
    return float6_e3m2(std::tanh(static_cast<float>(a)));
}

inline float6_e3m2 floor(const float6_e3m2 &a)
{
    return float6_e3m2(std::floor(static_cast<float>(a)));
}

inline float6_e3m2 ceil(const float6_e3m2 &a)
{
    return float6_e3m2(std::ceil(static_cast<float>(a)));
}

template<>
class numeric_limits<op::float6_e3m2> {
public:
    static constexpr bool has_infinity = false;
    static constexpr bool has_quiet_NaN = false;  // OCP MX E3M2 has no NaN
    static constexpr bool has_signaling_NaN = false;
    static constexpr bool is_bounded = true;
    static constexpr bool is_exact = false;
    static constexpr bool is_integer = false;
    static constexpr bool is_iec559 = false;
    static constexpr bool is_modulo = false;
    static constexpr bool is_signed = true;
    static constexpr bool is_specialized = true;
    static constexpr int digits = 2;
    static constexpr int digits10 = 0;
    static constexpr int max_digits10 = 1;
    static constexpr int min_exponent = -2;
    static constexpr int min_exponent10 = 0;
    static constexpr int max_exponent = 4;
    static constexpr int max_exponent10 = 1;
    static constexpr int radix = 2;
    static constexpr float round_error()
    {
        return 0.5f;
    }
    static constexpr float denorm_min()
    {
        // OCP MX E3M2: min subnorm = S 000 01 = 2^(1-bias) * (0 + M/4) = 2^(-2) * 0.25 = 0.0625
        // Formula: (-1)^S * 2^(1-3) * (M/4) = M/16 where bias=3
        // When M=1: 1/16 = 0.0625
        return 0.0625f;
    }

    static constexpr op::float6_e3m2 min()
    {
        return op::float6_e3m2::min_positive_normal();
    }
    static constexpr op::float6_e3m2 lowest()
    {
        return op::float6_e3m2::lowest();
    }
    static constexpr op::float6_e3m2 max()
    {
        return op::float6_e3m2::highest();
    }
    static constexpr op::float6_e3m2 epsilon()
    {
        return op::float6_e3m2::epsilon();
    }
    static constexpr op::float6_e3m2 infinity()
    {
        return op::float6_e3m2::highest();  // No infinity, use max
    }
    static constexpr op::float6_e3m2 quiet_NaN()
    {
        // OCP MX E3M2 has no NaN, return zero as fallback
        return op::float6_e3m2(0x00, op::float6_e3m2::from_bits());
    }
    static constexpr op::float6_e3m2 signaling_NaN()
    {
        return quiet_NaN();
    }
};

} // namespace std

#endif // OP_API_FLOAT6_E3M2_H
