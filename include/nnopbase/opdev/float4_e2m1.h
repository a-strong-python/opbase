/**
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#ifndef OP_API_FLOAT4_E2M1_H
#define OP_API_FLOAT4_E2M1_H

#include <cmath>
#include <cstdint>
#include <limits>
#include <ostream>

#include "opdev/fp16_t.h"
#include "opdev/bfloat16.h"

namespace op {

/**
 * @brief FP4 E2M1 floating-point format (OCP MX MXFP4)
 *
 * Format: 1 sign bit, 2 exponent bits, 1 mantissa bit
 *         +---+----+-+
 *         | S | EE |M|
 *         +---+----+-+
 *
 * Follows OCP Microscaling Formats (MX) v1.0 specification.
 *
 * - Bias: 1
 * - Max normal value: 6.0 (0x7 = 0 11 1, exp=3, man=1 -> 2^2 * 1.5 = 6.0)
 * - Min normal value: -6.0 (0xF = 1 11 1)
 * - Min positive normal: 2^0 = 1.0 (0x2 = 0 01 0)
 * - Min positive denorm: 2^(1-bias) * (man/2) = 2^0 * 0.5 = 0.5 (0x1 = 0 00 1)
 * - No NaN representation (all bit patterns are valid numbers)
 * - No infinity representation
 */
struct float4_e2m1 {
    struct from_bits_t {};
    static constexpr from_bits_t from_bits()
    {
        return from_bits_t();
    }

    uint8_t value;

    // Constants for E2M1 format
    // Bit layout: bit3=sign, bits2-1=exp, bit0=man
    static constexpr int EXP_BITS = 2;
    static constexpr int MAN_BITS = 1;
    static constexpr int EXP_BIAS = 1;
    static constexpr uint8_t SIGN_MASK = 0x08;      // 1 00 0 (bit 3)
    static constexpr uint8_t EXP_MASK = 0x06;       // 0 11 0 (bits 2-1)
    static constexpr uint8_t MAN_MASK = 0x01;       // 0 00 1 (bit 0)
    static constexpr uint8_t MAX_EXP = 0x03;        // 11

    // Default constructor - initialize to zero
    float4_e2m1() : value(0) {}

    constexpr float4_e2m1(uint8_t bits, [[maybe_unused]] from_bits_t fromBits) : value(bits & 0x0F)
    {
    }

    float4_e2m1(float v)
    {
        value = float_to_float4_e2m1(v).value;
    }

    template<typename T>
    float4_e2m1 &operator=(T other)
    {
        value = float_to_float4_e2m1(static_cast<float>(other)).value;
        return *this;
    }

    operator float() const
    {
        return float4_e2m1_to_float(*this);
    }

    operator double() const
    {
        return static_cast<double>(float4_e2m1_to_float(*this));
    }

    float4_e2m1 &operator=(const double &dVal)
    {
        value = float_to_float4_e2m1(static_cast<float>(dVal)).value;
        return *this;
    }

    // Conversion to fp16_t
    operator fp16_t() const
    {
        return fp16_t(float4_e2m1_to_float(*this));
    }

    // Conversion to bfloat16
    operator bfloat16() const
    {
        return bfloat16(static_cast<float>(*this));
    }

    static constexpr float4_e2m1 epsilon()
    {
        // 2^-1 = 0.5 (the difference between 1.0 and next representable value)
        return float4_e2m1(0x01, from_bits());  // 0 00 1 = denorm 0.5
    }

    static constexpr float4_e2m1 highest()
    {
        // exp=3, man=1 -> 2^2 * 1.5 = 6.0 (0 11 1 = 0x7)
        // OCP MX E2M1 has no NaN, all bit patterns are valid
        return float4_e2m1(0x07, from_bits());
    }

    static constexpr float4_e2m1 lowest()
    {
        // 1 11 1 = -6.0 (exp=3, man=1)
        return float4_e2m1(0x0F, from_bits());
    }

    static constexpr float4_e2m1 min_positive_normal()
    {
        // 2^0 = 1.0 (0 01 0)
        return float4_e2m1(0x02, from_bits());
    }

    bool IsZero() const
    {
        return (value & 0x07) == 0;  // 排除符号位
    }

    bool IsNaN() const
    {
        // OCP MX E2M1 has no NaN representation
        // All bit patterns represent valid numbers
        return false;
    }

    bool IsInf() const
    {
        // E2M1 has no infinity representation
        return false;
    }

private:
    union FP32 {
        uint32_t u;
        float f;
    };

    static float float4_e2m1_to_float(float4_e2m1 fp4)
    {
        if (fp4.IsZero()) {
            return (fp4.value & SIGN_MASK) ? -0.0f : 0.0f;
        }

        // OCP MX E2M1 has no NaN, all bit patterns are valid numbers

        uint32_t sign = (fp4.value & SIGN_MASK) >> 3;
        uint32_t exp = (fp4.value & EXP_MASK) >> MAN_BITS;
        uint32_t man = fp4.value & MAN_MASK;

        // FP32: 1 sign, 8 exp (bias 127), 23 man
        // FP4 E2M1: 1 sign, 2 exp (bias 1), 1 man
        // Using FP32_EXP_BIAS and FP32_MAN_LEN from fp16_t.h

        int32_t fp32_exp = static_cast<int32_t>(exp) - EXP_BIAS + FP32_EXP_BIAS;
        uint32_t fp32_man = man << (FP32_MAN_LEN - MAN_BITS);

        if (exp == 0) {
            // Denormalized number
            if (man != 0) {
                // OCP MX E2M1 denorm: value = 2^(1-bias) × (man/2) = 2^0 × 0.5 = 0.5
                // FP32 表示: exp=126 对应 2^(-1), 配合隐含的 1.0 得到 0.5
                // man=1 -> 0.5
                fp32_exp = 1 - EXP_BIAS + FP32_EXP_BIAS - 1;  // = 126, 对应 2^(-1)
                fp32_man = 0;  // FP32 隐含的 1.0 正好表示 E2M1 的 man/2 = 0.5
            }
        } else {
            // Normal number - add implicit leading 1
            fp32_man |= (1 << FP32_MAN_LEN);
        }

        FP32 result;
        result.u = (sign << 31) | ((fp32_exp & 0xFF) << FP32_MAN_LEN) | (fp32_man & 0x7FFFFF);
        return result.f;
    }

    static float4_e2m1 float_to_float4_e2m1(float f)
    {
        // OCP MX E2M1 has no NaN, clamp NaN input to max value (preserving sign)
        if (std::isnan(f)) {
            FP32 fp32_nan;
            fp32_nan.f = f;
            uint32_t sign = (fp32_nan.u >> 31) & 1;
            // Clamp to max: 0x07 for positive (+6.0), 0x0F for negative (-6.0)
            // 0x07 = 0 11 1 = 2^2 * 1.5 = 6.0
            return float4_e2m1(static_cast<uint8_t>((sign << 3) | 0x07), from_bits());
        }

        FP32 fp32;
        fp32.f = f;
        uint32_t sign = (fp32.u >> 31) & 1;
        uint32_t exp = (fp32.u >> 23) & 0xFF;
        uint32_t man = fp32.u & 0x7FFFFF;

        // Using FP32_EXP_BIAS and FP32_MAN_LEN from fp16_t.h

        if (exp == 0 && man == 0) {
            // Zero
            return float4_e2m1(static_cast<uint8_t>(sign << 3), from_bits());
        }

        if (std::isinf(f)) {
            // E2M1 has no infinity, clamp to max value
            // 0x07 = 0 11 1 = 2^2 * 1.5 = 6.0, 0x0F = -6.0
            return float4_e2m1(static_cast<uint8_t>((sign << 3) | 0x07), from_bits());
        }

        // Calculate E2M1 exponent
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

        // Round mantissa from 23 bits to 1 bit with round-to-nearest-even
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
                return float4_e2m1(static_cast<uint8_t>(sign << 3), from_bits());
            }
            fp4_man = (fp4_man | (1 << MAN_BITS)) >> (1 - fp4_exp);
            fp4_exp = 0;
        } else if (fp4_exp >= static_cast<int32_t>(MAX_EXP + 1)) {
            // Overflow - for E2M1, max exp is 3
            // OCP MX E2M1 has no NaN, clamp to max value (preserving sign)
            // 0x07 = 0 11 1 = +6.0, 0x0F = 1 11 1 = -6.0
            return float4_e2m1(static_cast<uint8_t>((sign << 3) | 0x07), from_bits());
        }

        uint8_t result = static_cast<uint8_t>((sign << 3) | (fp4_exp << MAN_BITS) | (fp4_man & MAN_MASK));
        return float4_e2m1(result, from_bits());
    }
};

inline std::ostream &operator<<(std::ostream &os, const float4_e2m1 &dt)
{
    os << static_cast<float>(dt);
    return os;
}

inline float4_e2m1 operator+(float4_e2m1 a, float4_e2m1 b)
{
    return float4_e2m1(static_cast<float>(a) + static_cast<float>(b));
}

inline float4_e2m1 operator-(float4_e2m1 a, float4_e2m1 b)
{
    return float4_e2m1(static_cast<float>(a) - static_cast<float>(b));
}

inline float4_e2m1 operator*(float4_e2m1 a, float4_e2m1 b)
{
    return float4_e2m1(static_cast<float>(a) * static_cast<float>(b));
}

inline float4_e2m1 operator/(float4_e2m1 a, float4_e2m1 b)
{
    return float4_e2m1(static_cast<float>(a) / static_cast<float>(b));
}

inline float4_e2m1 operator-(float4_e2m1 a)
{
    a.value ^= float4_e2m1::SIGN_MASK;
    return a;
}

inline bool operator==(float4_e2m1 a, float4_e2m1 b)
{
    return a.value == b.value;
}

inline bool operator!=(float4_e2m1 a, float4_e2m1 b)
{
    return a.value != b.value;
}

inline bool operator<(float4_e2m1 a, float4_e2m1 b)
{
    return static_cast<float>(a) < static_cast<float>(b);
}

inline bool operator<=(float4_e2m1 a, float4_e2m1 b)
{
    return static_cast<float>(a) <= static_cast<float>(b);
}

inline bool operator>(float4_e2m1 a, float4_e2m1 b)
{
    return static_cast<float>(a) > static_cast<float>(b);
}

inline bool operator>=(float4_e2m1 a, float4_e2m1 b)
{
    return static_cast<float>(a) >= static_cast<float>(b);
}

inline float4_e2m1 &operator+=(float4_e2m1 &a, float4_e2m1 b)
{
    a = a + b;
    return a;
}

inline float4_e2m1 &operator-=(float4_e2m1 &a, float4_e2m1 b)
{
    a = a - b;
    return a;
}

inline float4_e2m1 &operator*=(float4_e2m1 &a, float4_e2m1 b)
{
    a = a * b;
    return a;
}

inline float4_e2m1 &operator/=(float4_e2m1 &a, float4_e2m1 b)
{
    a = a / b;
    return a;
}

inline float4_e2m1 operator++(float4_e2m1 &a)
{
    a += float4_e2m1(1.0f);
    return a;
}

inline float4_e2m1 operator--(float4_e2m1 &a)
{
    a -= float4_e2m1(1.0f);
    return a;
}

inline float4_e2m1 operator++(float4_e2m1 &a, int)
{
    float4_e2m1 original_value = a;
    ++a;
    return original_value;
}

inline float4_e2m1 operator--(float4_e2m1 &a, int)
{
    float4_e2m1 original_value = a;
    --a;
    return original_value;
}

} // namespace op

namespace std {

template<>
struct hash<op::float4_e2m1> {
    size_t operator()(const op::float4_e2m1 &v) const
    {
        return hash<float>()(static_cast<float>(v));
    }
};

using op::float4_e2m1;

inline bool isinf(const float4_e2m1 &a [[maybe_unused]])
{
    return false;  // E2M1 has no infinity
}

inline bool isnan(const float4_e2m1 &a [[maybe_unused]])
{
    return false;  // OCP MX E2M1 has no NaN
}

inline bool isfinite(const float4_e2m1 &a [[maybe_unused]])
{
    return true;  // All bit patterns are valid finite numbers
}

inline float4_e2m1 abs(const float4_e2m1 &a)
{
    return float4_e2m1(std::abs(static_cast<float>(a)));
}

inline float4_e2m1 exp(const float4_e2m1 &a)
{
    return float4_e2m1(std::exp(static_cast<float>(a)));
}

inline float4_e2m1 log(const float4_e2m1 &a)
{
    return float4_e2m1(std::log(static_cast<float>(a)));
}

inline float4_e2m1 sqrt(const float4_e2m1 &a)
{
    return float4_e2m1(std::sqrt(static_cast<float>(a)));
}

inline float4_e2m1 pow(const float4_e2m1 &a, const float4_e2m1 &b)
{
    return float4_e2m1(std::pow(static_cast<float>(a), static_cast<float>(b)));
}

inline float4_e2m1 sin(const float4_e2m1 &a)
{
    return float4_e2m1(std::sin(static_cast<float>(a)));
}

inline float4_e2m1 cos(const float4_e2m1 &a)
{
    return float4_e2m1(std::cos(static_cast<float>(a)));
}

inline float4_e2m1 tanh(const float4_e2m1 &a)
{
    return float4_e2m1(std::tanh(static_cast<float>(a)));
}

inline float4_e2m1 floor(const float4_e2m1 &a)
{
    return float4_e2m1(std::floor(static_cast<float>(a)));
}

inline float4_e2m1 ceil(const float4_e2m1 &a)
{
    return float4_e2m1(std::ceil(static_cast<float>(a)));
}

template<>
class numeric_limits<op::float4_e2m1> {
public:
    static constexpr bool has_infinity = false;
    static constexpr bool has_quiet_NaN = false;  // OCP MX E2M1 has no NaN
    static constexpr bool has_signaling_NaN = false;
    static constexpr bool is_bounded = true;
    static constexpr bool is_exact = false;
    static constexpr bool is_integer = false;
    static constexpr bool is_iec559 = false;
    static constexpr bool is_modulo = false;
    static constexpr bool is_signed = true;
    static constexpr bool is_specialized = true;
    static constexpr int digits = 1;
    static constexpr int digits10 = 0;
    static constexpr int max_digits10 = 1;
    static constexpr int min_exponent = -2;  // 2^(-2) for denorm
    static constexpr int min_exponent10 = 0;
    static constexpr int max_exponent = 2;   // 2^2 for normal
    static constexpr int max_exponent10 = 0;
    static constexpr int radix = 2;
    static constexpr float round_error()
    {
        return 0.5f;
    }
    static constexpr float denorm_min()
    {
        return 0.5f;  // 2^0 * (1/2) = 0.5 (man=1, exp=0)
    }

    static constexpr op::float4_e2m1 min()
    {
        return op::float4_e2m1::min_positive_normal();
    }
    static constexpr op::float4_e2m1 lowest()
    {
        return op::float4_e2m1::lowest();
    }
    static constexpr op::float4_e2m1 max()
    {
        return op::float4_e2m1::highest();
    }
    static constexpr op::float4_e2m1 epsilon()
    {
        return op::float4_e2m1::epsilon();
    }
    static constexpr op::float4_e2m1 infinity()
    {
        return op::float4_e2m1::highest();  // No infinity, use max
    }
    static constexpr op::float4_e2m1 quiet_NaN()
    {
        // OCP MX E2M1 has no NaN, return zero as fallback
        return op::float4_e2m1(0x00, op::float4_e2m1::from_bits());
    }
    static constexpr op::float4_e2m1 signaling_NaN()
    {
        return quiet_NaN();
    }
};

} // namespace std

#endif // OP_API_FLOAT4_E2M1_H
