/**
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#ifndef OP_API_FLOAT4_E1M2_H
#define OP_API_FLOAT4_E1M2_H

#include <cmath>
#include <cstdint>
#include <limits>
#include <ostream>

#include "opdev/fp16_t.h"
#include "opdev/bfloat16.h"

namespace op {

/**
 * @brief FP4 E1M2 floating-point format (extension format)
 *
 * Format: 1 sign bit, 1 exponent bit, 2 mantissa bits
 *         +---+--+---+
 *         | S |E |MM |
 *         +---+--+---+
 *
 * Note: This is an extension format, NOT part of OCP MX v1.0 specification.
 * OCP MX v1.0 only defines E2M1 as the FP4 format (MXFP4).
 *
 * This format follows the same general principles as OCP MX formats:
 * - Bias: 1
 * - Max normal value: 1.75 (0x7 = 0 1 11, exp=1, man=3 -> 2^0 * 1.75)
 * - Min normal value: -1.75 (0xF = 1 1 11, exp=1, man=3 -> -2^0 * 1.75)
 * - Min positive normal: 2^0 = 1.0 (0x4 = 0 1 00)
 * - Min positive denorm: 2^(1-bias) * (man/4) = 2^0 * 0.25 = 0.25 (0x1 = 0 0 01)
 * - No NaN representation (all bit patterns are valid numbers)
 * - No infinity representation
 */
struct float4_e1m2 {
    struct from_bits_t {};
    static constexpr from_bits_t from_bits()
    {
        return from_bits_t();
    }

    uint8_t value;

    // Constants for E1M2 format (OCP MX MXFP4)
    // Bit layout: bit3=sign, bit2=exp, bits1-0=man
    static constexpr int EXP_BITS = 1;
    static constexpr int MAN_BITS = 2;
    static constexpr int EXP_BIAS = 1;
    static constexpr uint8_t SIGN_MASK = 0x08;      // 1 0 00 (bit 3)
    static constexpr uint8_t EXP_MASK = 0x04;       // 0 1 00 (bit 2)
    static constexpr uint8_t MAN_MASK = 0x03;       // 0 0 11 (bits 1-0)
    static constexpr uint8_t MAX_EXP = 0x01;        // 1

    // Default constructor - initialize to zero
    float4_e1m2() : value(0) {}

    constexpr float4_e1m2(uint8_t bits, [[maybe_unused]] from_bits_t fromBits) : value(bits & 0x0F)
    {
    }

    float4_e1m2(float v)
    {
        value = float_to_float4_e1m2(v).value;
    }

    template<typename T>
    float4_e1m2 &operator=(T other)
    {
        value = float_to_float4_e1m2(static_cast<float>(other)).value;
        return *this;
    }

    operator float() const
    {
        return float4_e1m2_to_float(*this);
    }

    operator double() const
    {
        return static_cast<double>(float4_e1m2_to_float(*this));
    }

    float4_e1m2 &operator=(const double &dVal)
    {
        value = float_to_float4_e1m2(static_cast<float>(dVal)).value;
        return *this;
    }

    // Conversion to fp16_t
    operator fp16_t() const
    {
        return fp16_t(float4_e1m2_to_float(*this));
    }

    // Conversion to bfloat16
    operator bfloat16() const
    {
        return bfloat16(static_cast<float>(*this));
    }

    static constexpr float4_e1m2 epsilon()
    {
        // 2^-2 = 0.25 (the difference between 1.0 and next representable value)
        return float4_e1m2(0x01, from_bits());  // 0 0 01 = denorm 0.25
    }

    static constexpr float4_e1m2 highest()
    {
        // exp=1, man=3 -> 2^0 * 1.75 = 1.75 (0 1 11 = 0x7)
        return float4_e1m2(0x07, from_bits());
    }

    static constexpr float4_e1m2 lowest()
    {
        // OCP MX E1M2 has no NaN, all bit patterns are valid
        // 1 1 11 = sign=1, exp=1, man=3 -> -2^0 * 1.75 = -1.75
        return float4_e1m2(0x0F, from_bits());  // 1 1 11 = -1.75
    }

    static constexpr float4_e1m2 min_positive_normal()
    {
        // 2^0 = 1.0 (0 1 00)
        return float4_e1m2(0x04, from_bits());
    }

    bool IsZero() const
    {
        return (value & 0x07) == 0;  // 排除符号位
    }

    bool IsNaN() const
    {
        // OCP MX E1M2 has no NaN representation
        // All bit patterns represent valid numbers
        return false;
    }

    bool IsInf() const
    {
        // E1M2 has no infinity representation
        return false;
    }

private:
    union FP32 {
        uint32_t u;
        float f;
    };

    static float float4_e1m2_to_float(float4_e1m2 fp4)
    {
        if (fp4.IsZero()) {
            return (fp4.value & SIGN_MASK) ? -0.0f : 0.0f;
        }

        // OCP MX E1M2 has no NaN, all bit patterns are valid numbers

        uint32_t sign = (fp4.value & SIGN_MASK) >> 3;
        uint32_t exp = (fp4.value & EXP_MASK) >> MAN_BITS;
        uint32_t man = fp4.value & MAN_MASK;

        // FP32: 1 sign, 8 exp (bias 127), 23 man
        // FP4 E1M2: 1 sign, 1 exp (bias 1), 2 man
        // Using FP32_EXP_BIAS and FP32_MAN_LEN from fp16_t.h

        int32_t fp32_exp;
        uint32_t fp32_man = man << (FP32_MAN_LEN - MAN_BITS);

        if (exp == 0) {
            // Denormalized number
            // OCP MX E1M2: value = 2^(1-bias) * (man/4) = 2^0 * (man/4) = man/4
            if (man != 0) {
                // Denorm values: 0.25, 0.5, 0.75 for man=1,2,3
                // Find leading 1 position for normalization
                int shift = 0;
                uint32_t temp_man = man;
                while ((temp_man & (1 << MAN_BITS)) == 0 && shift < MAN_BITS) {
                    temp_man <<= 1;
                    shift++;
                }
                // Effective exponent for denorm is 1-bias=0
                // fp32_exp = FP32_BIAS + (1-bias) - shift = 127 - shift
                fp32_exp = 1 - EXP_BIAS + FP32_EXP_BIAS - shift;
                fp32_man = (temp_man & MAN_MASK) << (FP32_MAN_LEN - MAN_BITS);
            } else {
                fp32_exp = 0;
            }
        } else {
            // Normal number: value = 2^(1-1) * (1 + man/4) = (1 + man/4)
            fp32_exp = 1 - EXP_BIAS + FP32_EXP_BIAS;  // 127
            fp32_man |= (1 << FP32_MAN_LEN);  // Add implicit 1
        }

        FP32 result;
        result.u = (sign << 31) | ((fp32_exp & 0xFF) << FP32_MAN_LEN) | (fp32_man & 0x7FFFFF);
        return result.f;
    }

    static float4_e1m2 float_to_float4_e1m2(float f)
    {
        // OCP MX E1M2 has no NaN, clamp NaN input to max value (preserving sign)
        if (std::isnan(f)) {
            FP32 fp32_nan;
            fp32_nan.f = f;
            uint32_t sign = (fp32_nan.u >> 31) & 1;
            // Clamp to max: 0x07 for positive, 0x0F for negative
            return float4_e1m2(static_cast<uint8_t>((sign << 3) | 0x07), from_bits());
        }

        FP32 fp32;
        fp32.f = f;
        uint32_t sign = (fp32.u >> 31) & 1;
        uint32_t exp = (fp32.u >> 23) & 0xFF;
        uint32_t man = fp32.u & 0x7FFFFF;

        // Using FP32_EXP_BIAS and FP32_MAN_LEN from fp16_t.h

        if (exp == 0 && man == 0) {
            // Zero
            return float4_e1m2(static_cast<uint8_t>(sign << 3), from_bits());
        }

        if (std::isinf(f)) {
            // E1M2 has no infinity, clamp to max value
            // 0x07 = +1.75, 0x0F = -1.75
            return float4_e1m2(static_cast<uint8_t>((sign << 3) | 0x07), from_bits());
        }

        // Calculate E1M2 exponent
        int32_t fp4_exp;
        uint32_t fp4_man;

        if (exp == 0) {
            // Denormalized FP32 input
            fp4_exp = 1 - FP32_EXP_BIAS + EXP_BIAS;
            while ((man & 0x800000) == 0) {
                man <<= 1;
                fp4_exp--;
            }
            man &= 0x7FFFFF;
        } else {
            fp4_exp = static_cast<int32_t>(exp) - FP32_EXP_BIAS + EXP_BIAS;
        }

        // Round mantissa from 23 bits to 2 bits with round-to-nearest-even
        int mantissa_shift = FP32_MAN_LEN - MAN_BITS;
        uint32_t man_round_bit = (man >> (mantissa_shift - 1)) & 1;
        uint32_t man_sticky_bits = (man & ((1 << (mantissa_shift - 1)) - 1)) ? 1 : 0;
        uint32_t man_lsb = (man >> mantissa_shift) & 1;

        fp4_man = man >> mantissa_shift;
        if (man_round_bit && (man_sticky_bits || man_lsb)) {
            fp4_man++;
            if (fp4_man > MAN_MASK) {
                fp4_man = 0;
                fp4_exp++;
            }
        }

        // Handle overflow/underflow
        if (fp4_exp <= 0) {
            if (fp4_exp < -MAN_BITS) {
                return float4_e1m2(static_cast<uint8_t>(sign << 3), from_bits());
            }
            fp4_man = (fp4_man | (1 << MAN_BITS)) >> (1 - fp4_exp);
            fp4_exp = 0;
        } else if (fp4_exp >= static_cast<int32_t>(MAX_EXP + 1)) {
            // Overflow - for E1M2, max exp is 1
            // OCP MX E1M2 has no NaN, clamp to max value (preserving sign)
            // 0x07 = +1.75, 0x0F = -1.75
            return float4_e1m2(static_cast<uint8_t>((sign << 3) | 0x07), from_bits());
        }

        uint8_t result = static_cast<uint8_t>((sign << 3) | (fp4_exp << MAN_BITS) | (fp4_man & MAN_MASK));
        return float4_e1m2(result, from_bits());
    }
};

inline std::ostream &operator<<(std::ostream &os, const float4_e1m2 &dt)
{
    os << static_cast<float>(dt);
    return os;
}

inline float4_e1m2 operator+(float4_e1m2 a, float4_e1m2 b)
{
    return float4_e1m2(static_cast<float>(a) + static_cast<float>(b));
}

inline float4_e1m2 operator-(float4_e1m2 a, float4_e1m2 b)
{
    return float4_e1m2(static_cast<float>(a) - static_cast<float>(b));
}

inline float4_e1m2 operator*(float4_e1m2 a, float4_e1m2 b)
{
    return float4_e1m2(static_cast<float>(a) * static_cast<float>(b));
}

inline float4_e1m2 operator/(float4_e1m2 a, float4_e1m2 b)
{
    return float4_e1m2(static_cast<float>(a) / static_cast<float>(b));
}

inline float4_e1m2 operator-(float4_e1m2 a)
{
    a.value ^= float4_e1m2::SIGN_MASK;
    return a;
}

inline bool operator==(float4_e1m2 a, float4_e1m2 b)
{
    return a.value == b.value;
}

inline bool operator!=(float4_e1m2 a, float4_e1m2 b)
{
    return a.value != b.value;
}

inline bool operator<(float4_e1m2 a, float4_e1m2 b)
{
    return static_cast<float>(a) < static_cast<float>(b);
}

inline bool operator<=(float4_e1m2 a, float4_e1m2 b)
{
    return static_cast<float>(a) <= static_cast<float>(b);
}

inline bool operator>(float4_e1m2 a, float4_e1m2 b)
{
    return static_cast<float>(a) > static_cast<float>(b);
}

inline bool operator>=(float4_e1m2 a, float4_e1m2 b)
{
    return static_cast<float>(a) >= static_cast<float>(b);
}

inline float4_e1m2 &operator+=(float4_e1m2 &a, float4_e1m2 b)
{
    a = a + b;
    return a;
}

inline float4_e1m2 &operator-=(float4_e1m2 &a, float4_e1m2 b)
{
    a = a - b;
    return a;
}

inline float4_e1m2 &operator*=(float4_e1m2 &a, float4_e1m2 b)
{
    a = a * b;
    return a;
}

inline float4_e1m2 &operator/=(float4_e1m2 &a, float4_e1m2 b)
{
    a = a / b;
    return a;
}

inline float4_e1m2 operator++(float4_e1m2 &a)
{
    a += float4_e1m2(1.0f);
    return a;
}

inline float4_e1m2 operator--(float4_e1m2 &a)
{
    a -= float4_e1m2(1.0f);
    return a;
}

inline float4_e1m2 operator++(float4_e1m2 &a, int)
{
    float4_e1m2 original_value = a;
    ++a;
    return original_value;
}

inline float4_e1m2 operator--(float4_e1m2 &a, int)
{
    float4_e1m2 original_value = a;
    --a;
    return original_value;
}

} // namespace op

namespace std {

template<>
struct hash<op::float4_e1m2> {
    size_t operator()(const op::float4_e1m2 &v) const
    {
        return hash<float>()(static_cast<float>(v));
    }
};

using op::float4_e1m2;

inline bool isinf(const float4_e1m2 &a [[maybe_unused]])
{
    return false;  // E1M2 has no infinity
}

inline bool isnan(const float4_e1m2 &a)
{
    return a.IsNaN();
}

inline bool isfinite(const float4_e1m2 &a)
{
    return !a.IsNaN();
}

inline float4_e1m2 abs(const float4_e1m2 &a)
{
    return float4_e1m2(std::abs(static_cast<float>(a)));
}

inline float4_e1m2 exp(const float4_e1m2 &a)
{
    return float4_e1m2(std::exp(static_cast<float>(a)));
}

inline float4_e1m2 log(const float4_e1m2 &a)
{
    return float4_e1m2(std::log(static_cast<float>(a)));
}

inline float4_e1m2 sqrt(const float4_e1m2 &a)
{
    return float4_e1m2(std::sqrt(static_cast<float>(a)));
}

inline float4_e1m2 pow(const float4_e1m2 &a, const float4_e1m2 &b)
{
    return float4_e1m2(std::pow(static_cast<float>(a), static_cast<float>(b)));
}

inline float4_e1m2 sin(const float4_e1m2 &a)
{
    return float4_e1m2(std::sin(static_cast<float>(a)));
}

inline float4_e1m2 cos(const float4_e1m2 &a)
{
    return float4_e1m2(std::cos(static_cast<float>(a)));
}

inline float4_e1m2 tanh(const float4_e1m2 &a)
{
    return float4_e1m2(std::tanh(static_cast<float>(a)));
}

inline float4_e1m2 floor(const float4_e1m2 &a)
{
    return float4_e1m2(std::floor(static_cast<float>(a)));
}

inline float4_e1m2 ceil(const float4_e1m2 &a)
{
    return float4_e1m2(std::ceil(static_cast<float>(a)));
}

template<>
class numeric_limits<op::float4_e1m2> {
public:
    static constexpr bool has_infinity = false;
    static constexpr bool has_quiet_NaN = false;  // OCP MX E1M2 has no NaN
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
    static constexpr int min_exponent = 0;  // 2^0 for denorm (man/4)
    static constexpr int min_exponent10 = 0;
    static constexpr int max_exponent = 0;   // 2^0 for normal
    static constexpr int max_exponent10 = 0;
    static constexpr int radix = 2;
    static constexpr float round_error()
    {
        return 0.5f;
    }
    static constexpr float denorm_min()
    {
        return 0.25f;  // 2^0 * (1/4) = 0.25 (man=1, exp=0)
    }

    static constexpr op::float4_e1m2 min()
    {
        return op::float4_e1m2::min_positive_normal();
    }
    static constexpr op::float4_e1m2 lowest()
    {
        return op::float4_e1m2::lowest();
    }
    static constexpr op::float4_e1m2 max()
    {
        return op::float4_e1m2::highest();
    }
    static constexpr op::float4_e1m2 epsilon()
    {
        return op::float4_e1m2::epsilon();
    }
    static constexpr op::float4_e1m2 infinity()
    {
        return op::float4_e1m2::highest();  // No infinity, use max
    }
    static constexpr op::float4_e1m2 quiet_NaN()
    {
        // OCP MX E1M2 has no NaN, return zero as fallback
        return op::float4_e1m2(0x00, op::float4_e1m2::from_bits());
    }
    static constexpr op::float4_e1m2 signaling_NaN()
    {
        return quiet_NaN();
    }
};

} // namespace std

#endif // OP_API_FLOAT4_E1M2_H
