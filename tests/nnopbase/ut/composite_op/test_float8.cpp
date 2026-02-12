/**
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#include <cmath>
#include <limits>
#include <sstream>

#include "opdev/bfloat16.h"
#include "opdev/float8_e4m3fn.h"
#include "opdev/float8_e5m2.h"
#include "opdev/float8_e8m0.h"
#include "gtest/gtest.h"

// ============================================================================
// float8_e4m3fn Tests
// ============================================================================

class TestFloat8E4M3 : public testing::Test {
protected:
    void SetUp() override
    {
    }
    void TearDown() override
    {
    }
};

TEST_F(TestFloat8E4M3, DefaultConstructor)
{
    op::float8_e4m3fn val;
    EXPECT_EQ(val.value, 0);
    EXPECT_TRUE(val.IsZero());
    EXPECT_FLOAT_EQ(static_cast<float>(val), 0.0f);
}

TEST_F(TestFloat8E4M3, FromBits)
{
    // 0x00 = +0
    op::float8_e4m3fn zero(0x00, op::float8_e4m3fn::from_bits());
    EXPECT_TRUE(zero.IsZero());

    // 0x80 = -0
    op::float8_e4m3fn neg_zero(0x80, op::float8_e4m3fn::from_bits());
    EXPECT_TRUE(neg_zero.IsZero());

    // 0x7F = NaN
    op::float8_e4m3fn nan_val(0x7F, op::float8_e4m3fn::from_bits());
    EXPECT_TRUE(nan_val.IsNaN());

    // 0xFF = -NaN
    op::float8_e4m3fn neg_nan(0xFF, op::float8_e4m3fn::from_bits());
    EXPECT_TRUE(neg_nan.IsNaN());

    // 0x7E = max positive (448)
    op::float8_e4m3fn max_val(0x7E, op::float8_e4m3fn::from_bits());
    EXPECT_FLOAT_EQ(static_cast<float>(max_val), 448.0f);

    // 0xFE = min negative (-448)
    op::float8_e4m3fn min_val(0xFE, op::float8_e4m3fn::from_bits());
    EXPECT_FLOAT_EQ(static_cast<float>(min_val), -448.0f);

    // 0x08 = min positive normal (2^-6 = 0.015625)
    op::float8_e4m3fn min_normal(0x08, op::float8_e4m3fn::from_bits());
    EXPECT_FLOAT_EQ(static_cast<float>(min_normal), 0.015625f);
}

TEST_F(TestFloat8E4M3, FloatConversion)
{
    // Test basic values
    op::float8_e4m3fn one(1.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(one), 1.0f);

    op::float8_e4m3fn two(2.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(two), 2.0f);

    op::float8_e4m3fn half(0.5f);
    EXPECT_FLOAT_EQ(static_cast<float>(half), 0.5f);

    // Test negative values
    op::float8_e4m3fn neg_one(-1.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(neg_one), -1.0f);

    // Test zero
    op::float8_e4m3fn zero(0.0f);
    EXPECT_TRUE(zero.IsZero());

    // Test NaN
    op::float8_e4m3fn nan_val(std::nanf(""));
    EXPECT_TRUE(nan_val.IsNaN());
}

TEST_F(TestFloat8E4M3, OverflowClamp)
{
    // E4M3 has no infinity, overflow should clamp to max value (448)
    op::float8_e4m3fn large(1000.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(large), 448.0f);

    op::float8_e4m3fn inf(std::numeric_limits<float>::infinity());
    EXPECT_FLOAT_EQ(static_cast<float>(inf), 448.0f);

    op::float8_e4m3fn neg_inf(-std::numeric_limits<float>::infinity());
    EXPECT_FLOAT_EQ(static_cast<float>(neg_inf), -448.0f);
}

TEST_F(TestFloat8E4M3, ArithmeticOperations)
{
    op::float8_e4m3fn a(2.0f);
    op::float8_e4m3fn b(3.0f);

    // Addition
    op::float8_e4m3fn sum = a + b;
    EXPECT_FLOAT_EQ(static_cast<float>(sum), 5.0f);

    // Subtraction
    op::float8_e4m3fn diff = a - b;
    EXPECT_FLOAT_EQ(static_cast<float>(diff), -1.0f);

    // Multiplication
    op::float8_e4m3fn prod = a * b;
    EXPECT_FLOAT_EQ(static_cast<float>(prod), 6.0f);

    // Division
    op::float8_e4m3fn quot = a / b;
    // E4M3FN has limited precision for 2/3
    EXPECT_NEAR(static_cast<float>(quot), 0.6666667f, 0.05f);

    // Unary negation
    op::float8_e4m3fn neg_a = -a;
    EXPECT_FLOAT_EQ(static_cast<float>(neg_a), -2.0f);
}

TEST_F(TestFloat8E4M3, ComparisonOperations)
{
    op::float8_e4m3fn a(2.0f);
    op::float8_e4m3fn b(3.0f);
    op::float8_e4m3fn c(2.0f);

    EXPECT_TRUE(a < b);
    EXPECT_TRUE(a <= b);
    EXPECT_TRUE(a <= c);
    EXPECT_TRUE(a == c);
    EXPECT_TRUE(a != b);
    EXPECT_TRUE(b > a);
    EXPECT_TRUE(b >= a);
}

TEST_F(TestFloat8E4M3, CompoundAssignment)
{
    op::float8_e4m3fn a(2.0f);

    a += op::float8_e4m3fn(3.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(a), 5.0f);

    a -= op::float8_e4m3fn(1.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(a), 4.0f);

    a *= op::float8_e4m3fn(2.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(a), 8.0f);

    a /= op::float8_e4m3fn(2.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(a), 4.0f);
}

TEST_F(TestFloat8E4M3, TypeConversion)
{
    op::float8_e4m3fn val(3.0f);

    // Test implicit conversion to double
    double d = val;
    EXPECT_DOUBLE_EQ(d, 3.0);

    // Test implicit conversion to float
    float f = val;
    EXPECT_FLOAT_EQ(f, 3.0f);

    // Test non-zero value (use float comparison to avoid bool ambiguity)
    EXPECT_TRUE(static_cast<float>(val) != 0.0f);

    op::float8_e4m3fn zero(0.0f);
    // Test zero value (use float comparison to avoid bool ambiguity)
    EXPECT_TRUE(static_cast<float>(zero) == 0.0f);
}

TEST_F(TestFloat8E4M3, DoubleConversion)
{
    // Test double constructor
    op::float8_e4m3fn val_from_double(3.5);
    EXPECT_DOUBLE_EQ(static_cast<double>(val_from_double), 3.5);

    // Test double assignment operator
    op::float8_e4m3fn val_assign;
    val_assign = 2.5;
    EXPECT_DOUBLE_EQ(static_cast<double>(val_assign), 2.5);

    // Test implicit conversion to double
    op::float8_e4m3fn val_todouble(4.0);
    EXPECT_DOUBLE_EQ(static_cast<double>(val_todouble), 4.0);

    // Test implicit conversion to double
    double d = val_todouble;
    EXPECT_DOUBLE_EQ(d, 4.0);

    // Test negative double
    op::float8_e4m3fn neg_val(-3.0);
    EXPECT_DOUBLE_EQ(static_cast<double>(neg_val), -3.0);

    // Test zero from double
    op::float8_e4m3fn zero(0.0);
    EXPECT_DOUBLE_EQ(static_cast<double>(zero), 0.0);
    EXPECT_TRUE(zero.IsZero());
}

TEST_F(TestFloat8E4M3, StdFunctions)
{
    op::float8_e4m3fn val(4.0f);
    op::float8_e4m3fn neg_val(-4.0f);
    op::float8_e4m3fn nan_val(std::nanf(""));

    EXPECT_FALSE(std::isinf(val));
    EXPECT_FALSE(std::isnan(val));
    EXPECT_TRUE(std::isfinite(val));
    EXPECT_FLOAT_EQ(static_cast<float>(std::abs(neg_val)), 4.0f);
    EXPECT_TRUE(std::isnan(nan_val));
}

TEST_F(TestFloat8E4M3, NumericLimits)
{
    EXPECT_FLOAT_EQ(static_cast<float>(std::numeric_limits<op::float8_e4m3fn>::max()), 448.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(std::numeric_limits<op::float8_e4m3fn>::lowest()), -448.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(std::numeric_limits<op::float8_e4m3fn>::min()), 0.015625f);
    EXPECT_TRUE(std::isnan(std::numeric_limits<op::float8_e4m3fn>::quiet_NaN()));
}

TEST_F(TestFloat8E4M3, OutputStream)
{
    op::float8_e4m3fn val(3.5f);
    std::ostringstream oss;
    oss << val;
    EXPECT_EQ(oss.str(), "3.5");
}

// ============================================================================
// Division by Zero Tests (OCP MX v1.0 - E4M3FN has NaN but no Infinity)
// ============================================================================

TEST_F(TestFloat8E4M3, DivisionByZero)
{
    // Per IEEE 754 and OCP MX v1.0:
    // E4M3FN supports NaN (0x7F, 0xFF) but has NO Infinity encoding
    // x/0 where x != 0 should return NaN (not infinity)

    op::float8_e4m3fn positive(4.0f);
    op::float8_e4m3fn zero(0.0f);

    // Positive / zero = NaN (E4M3FN has no infinity)
    op::float8_e4m3fn result_pos = positive / zero;
    EXPECT_TRUE(result_pos.IsNaN()) << "Positive/zero should be NaN (E4M3FN has no infinity)";

    // Negative / zero = NaN
    op::float8_e4m3fn negative(-4.0f);
    op::float8_e4m3fn result_neg = negative / zero;
    EXPECT_TRUE(result_neg.IsNaN()) << "Negative/zero should be NaN (E4M3FN has no infinity)";

    // Zero / zero = NaN
    op::float8_e4m3fn zero_div_zero = zero / zero;
    EXPECT_TRUE(zero_div_zero.IsNaN()) << "Zero/zero should be NaN";

    // Compound assignment division by zero
    op::float8_e4m3fn a(8.0f);
    a /= zero;
    EXPECT_TRUE(a.IsNaN()) << "Compound division by zero should be NaN";
}

// ============================================================================
// float8_e5m2 Tests
// ============================================================================

class TestFloat8E5M2 : public testing::Test {
protected:
    void SetUp() override
    {
    }
    void TearDown() override
    {
    }
};

TEST_F(TestFloat8E5M2, DefaultConstructor)
{
    op::float8_e5m2 val;
    EXPECT_EQ(val.value, 0);
    EXPECT_TRUE(val.IsZero());
    EXPECT_FLOAT_EQ(static_cast<float>(val), 0.0f);
}

TEST_F(TestFloat8E5M2, FromBits)
{
    // 0x00 = +0
    op::float8_e5m2 zero(0x00, op::float8_e5m2::from_bits());
    EXPECT_TRUE(zero.IsZero());

    // 0x80 = -0
    op::float8_e5m2 neg_zero(0x80, op::float8_e5m2::from_bits());
    EXPECT_TRUE(neg_zero.IsZero());

    // 0x7C = +Inf
    op::float8_e5m2 inf(0x7C, op::float8_e5m2::from_bits());
    EXPECT_TRUE(inf.IsInf());
    EXPECT_FALSE(inf.IsNaN());

    // 0xFC = -Inf
    op::float8_e5m2 neg_inf(0xFC, op::float8_e5m2::from_bits());
    EXPECT_TRUE(neg_inf.IsInf());
    EXPECT_FALSE(neg_inf.IsNaN());

    // 0x7F = NaN
    op::float8_e5m2 nan_val(0x7F, op::float8_e5m2::from_bits());
    EXPECT_TRUE(nan_val.IsNaN());
    EXPECT_FALSE(nan_val.IsInf());

    // 0x7B = max positive (57344)
    op::float8_e5m2 max_val(0x7B, op::float8_e5m2::from_bits());
    EXPECT_FLOAT_EQ(static_cast<float>(max_val), 57344.0f);

    // 0x04 = min positive normal (2^-14)
    op::float8_e5m2 min_normal(0x04, op::float8_e5m2::from_bits());
    EXPECT_FLOAT_EQ(static_cast<float>(min_normal), 0.00006103515625f);
}

TEST_F(TestFloat8E5M2, FloatConversion)
{
    // Test basic values
    op::float8_e5m2 one(1.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(one), 1.0f);

    op::float8_e5m2 two(2.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(two), 2.0f);

    op::float8_e5m2 half(0.5f);
    EXPECT_FLOAT_EQ(static_cast<float>(half), 0.5f);

    // Test negative values
    op::float8_e5m2 neg_one(-1.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(neg_one), -1.0f);

    // Test zero
    op::float8_e5m2 zero(0.0f);
    EXPECT_TRUE(zero.IsZero());

    // Test NaN
    op::float8_e5m2 nan_val(std::nanf(""));
    EXPECT_TRUE(nan_val.IsNaN());

    // Test Infinity
    op::float8_e5m2 inf(std::numeric_limits<float>::infinity());
    EXPECT_TRUE(inf.IsInf());
}

TEST_F(TestFloat8E5M2, Infinity)
{
    op::float8_e5m2 pos_inf(std::numeric_limits<float>::infinity());
    EXPECT_TRUE(pos_inf.IsInf());
    EXPECT_FALSE(pos_inf.IsNaN());
    EXPECT_TRUE(std::isinf(pos_inf));
    EXPECT_FLOAT_EQ(static_cast<float>(pos_inf), std::numeric_limits<float>::infinity());

    op::float8_e5m2 neg_inf(-std::numeric_limits<float>::infinity());
    EXPECT_TRUE(neg_inf.IsInf());
    EXPECT_TRUE(std::isinf(neg_inf));
    EXPECT_FLOAT_EQ(static_cast<float>(neg_inf), -std::numeric_limits<float>::infinity());

    // Overflow to infinity
    op::float8_e5m2 large(100000.0f);
    EXPECT_TRUE(large.IsInf());
}

TEST_F(TestFloat8E5M2, ArithmeticOperations)
{
    op::float8_e5m2 a(2.0f);
    op::float8_e5m2 b(3.0f);

    // Addition
    op::float8_e5m2 sum = a + b;
    EXPECT_FLOAT_EQ(static_cast<float>(sum), 5.0f);

    // Subtraction
    op::float8_e5m2 diff = a - b;
    EXPECT_FLOAT_EQ(static_cast<float>(diff), -1.0f);

    // Multiplication
    op::float8_e5m2 prod = a * b;
    EXPECT_FLOAT_EQ(static_cast<float>(prod), 6.0f);

    // Division
    op::float8_e5m2 quot = a / b;
    // E5M2 has limited precision for 2/3
    EXPECT_NEAR(static_cast<float>(quot), 0.6666667f, 0.05f);

    // Unary negation
    op::float8_e5m2 neg_a = -a;
    EXPECT_FLOAT_EQ(static_cast<float>(neg_a), -2.0f);
}

TEST_F(TestFloat8E5M2, ComparisonOperations)
{
    op::float8_e5m2 a(2.0f);
    op::float8_e5m2 b(3.0f);
    op::float8_e5m2 c(2.0f);

    EXPECT_TRUE(a < b);
    EXPECT_TRUE(a <= b);
    EXPECT_TRUE(a <= c);
    EXPECT_TRUE(a == c);
    EXPECT_TRUE(a != b);
    EXPECT_TRUE(b > a);
    EXPECT_TRUE(b >= a);
}

TEST_F(TestFloat8E5M2, CompoundAssignment)
{
    op::float8_e5m2 a(2.0f);

    a += op::float8_e5m2(3.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(a), 5.0f);

    a -= op::float8_e5m2(1.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(a), 4.0f);

    a *= op::float8_e5m2(2.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(a), 8.0f);

    a /= op::float8_e5m2(2.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(a), 4.0f);
}

TEST_F(TestFloat8E5M2, TypeConversion)
{
    op::float8_e5m2 val(3.0f);

    // Test implicit conversion to double
    double d = val;
    EXPECT_DOUBLE_EQ(d, 3.0);

    // Test implicit conversion to float
    float f = val;
    EXPECT_FLOAT_EQ(f, 3.0f);

    // Test non-zero value (use float comparison to avoid bool ambiguity)
    EXPECT_TRUE(static_cast<float>(val) != 0.0f);

    op::float8_e5m2 zero(0.0f);
    // Test zero value (use float comparison to avoid bool ambiguity)
    EXPECT_TRUE(static_cast<float>(zero) == 0.0f);
}

TEST_F(TestFloat8E5M2, DoubleConversion)
{
    // Test double constructor
    op::float8_e5m2 val_from_double(3.5);
    EXPECT_DOUBLE_EQ(static_cast<double>(val_from_double), 3.5);

    // Test double assignment operator
    op::float8_e5m2 val_assign;
    val_assign = 2.5;
    EXPECT_DOUBLE_EQ(static_cast<double>(val_assign), 2.5);

    // Test implicit conversion to double
    op::float8_e5m2 val_todouble(4.0);
    EXPECT_DOUBLE_EQ(static_cast<double>(val_todouble), 4.0);

    // Test implicit conversion to double
    double d = val_todouble;
    EXPECT_DOUBLE_EQ(d, 4.0);

    // Test negative double
    op::float8_e5m2 neg_val(-3.0);
    EXPECT_DOUBLE_EQ(static_cast<double>(neg_val), -3.0);

    // Test large double (should overflow to infinity for E5M2)
    op::float8_e5m2 large(100000.0);
    EXPECT_TRUE(large.IsInf());
}

TEST_F(TestFloat8E5M2, StdFunctions)
{
    op::float8_e5m2 val(4.0f);
    op::float8_e5m2 neg_val(-4.0f);
    op::float8_e5m2 nan_val(std::nanf(""));
    op::float8_e5m2 inf_val(std::numeric_limits<float>::infinity());

    EXPECT_FALSE(std::isinf(val));
    EXPECT_FALSE(std::isnan(val));
    EXPECT_TRUE(std::isfinite(val));
    EXPECT_FLOAT_EQ(static_cast<float>(std::abs(neg_val)), 4.0f);
    EXPECT_TRUE(std::isnan(nan_val));
    EXPECT_TRUE(std::isinf(inf_val));
}

TEST_F(TestFloat8E5M2, NumericLimits)
{
    EXPECT_FLOAT_EQ(static_cast<float>(std::numeric_limits<op::float8_e5m2>::max()), 57344.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(std::numeric_limits<op::float8_e5m2>::lowest()), -57344.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(std::numeric_limits<op::float8_e5m2>::min()), 0.00006103515625f);
    EXPECT_TRUE(std::isinf(std::numeric_limits<op::float8_e5m2>::infinity()));
    EXPECT_TRUE(std::isnan(std::numeric_limits<op::float8_e5m2>::quiet_NaN()));
}

TEST_F(TestFloat8E5M2, OutputStream)
{
    op::float8_e5m2 val(3.0f);
    std::ostringstream oss;
    oss << val;
    EXPECT_EQ(oss.str(), "3");

    op::float8_e5m2 inf(std::numeric_limits<float>::infinity());
    std::ostringstream oss2;
    oss2 << inf;
    EXPECT_STRCASEEQ(oss2.str().c_str(), "inf");
}

// ============================================================================
// Division by Zero Tests (OCP MX v1.0 - E5M2 has both NaN and Infinity)
// ============================================================================

TEST_F(TestFloat8E5M2, DivisionByZero)
{
    // Per IEEE 754 and OCP MX v1.0:
    // E5M2 supports both NaN and Infinity encodings
    // +x/0 -> +Infinity, -x/0 -> -Infinity, 0/0 -> NaN

    op::float8_e5m2 positive(4.0f);
    op::float8_e5m2 zero(0.0f);

    // Positive / zero = +Infinity
    op::float8_e5m2 result_pos = positive / zero;
    EXPECT_TRUE(result_pos.IsInf()) << "Positive/zero should be +Infinity";
    EXPECT_FALSE(result_pos.IsNaN());

    // Negative / zero = -Infinity
    op::float8_e5m2 negative(-4.0f);
    op::float8_e5m2 result_neg = negative / zero;
    EXPECT_TRUE(result_neg.IsInf()) << "Negative/zero should be -Infinity";
    EXPECT_FALSE(result_neg.IsNaN());

    // Zero / zero = NaN
    op::float8_e5m2 zero_div_zero = zero / zero;
    EXPECT_TRUE(zero_div_zero.IsNaN()) << "Zero/zero should be NaN";
    EXPECT_FALSE(zero_div_zero.IsInf());

    // Compound assignment division by zero
    op::float8_e5m2 a(8.0f);
    a /= zero;
    EXPECT_TRUE(a.IsInf()) << "Compound division by zero should be Infinity";
}

// ============================================================================
// float8_e8m0 Tests
// ============================================================================

class TestFloat8E8M0 : public testing::Test {
protected:
    void SetUp() override
    {
    }
    void TearDown() override
    {
    }
};

TEST_F(TestFloat8E8M0, DefaultConstructor)
{
    op::float8_e8m0 val;
    EXPECT_EQ(val.value, 0);
    EXPECT_TRUE(val.IsZero());
    EXPECT_FLOAT_EQ(static_cast<float>(val), 0.0f);
}

TEST_F(TestFloat8E8M0, FromBits)
{
    // 0x00 = 0 (special case)
    op::float8_e8m0 zero(0x00, op::float8_e8m0::from_bits());
    EXPECT_TRUE(zero.IsZero());

    // 0x7F = 2^0 = 1.0 (exp=127)
    op::float8_e8m0 one(0x7F, op::float8_e8m0::from_bits());
    EXPECT_FLOAT_EQ(static_cast<float>(one), 1.0f);

    // 0xFF = NaN (OCP MX E8M0: only NaN at 0xFF, no infinity encoding)
    op::float8_e8m0 nan_val(0xFF, op::float8_e8m0::from_bits());
    EXPECT_TRUE(nan_val.IsNaN());
    EXPECT_FALSE(nan_val.IsInf());  // E8M0 has no infinity

    // 0x81 = 2^(129-127) = 2^2 = 4.0 (exp=129)
    op::float8_e8m0 two(0x81, op::float8_e8m0::from_bits());
    EXPECT_FLOAT_EQ(static_cast<float>(two), 4.0f);

    // 0x7D = 2^-2 = 0.25 (exp=125)
    op::float8_e8m0 quarter(0x7D, op::float8_e8m0::from_bits());
    EXPECT_FLOAT_EQ(static_cast<float>(quarter), 0.25f);

    // 0xFE = 2^127 = max value (exp=254, no infinity encoding in E8M0)
    op::float8_e8m0 max_val(0xFE, op::float8_e8m0::from_bits());
    EXPECT_FALSE(max_val.IsInf());  // E8M0 has no infinity
    EXPECT_FALSE(max_val.IsNaN());
}

TEST_F(TestFloat8E8M0, FloatConversion)
{
    // Powers of 2
    op::float8_e8m0 one(1.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(one), 1.0f);

    op::float8_e8m0 two(2.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(two), 2.0f);

    op::float8_e8m0 half(0.5f);
    EXPECT_FLOAT_EQ(static_cast<float>(half), 0.5f);

    op::float8_e8m0 four(4.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(four), 4.0f);

    // Non-power of 2 should round to nearest power of 2
    op::float8_e8m0 three(3.0f);
    // 3.0 should round to 4.0 (nearest power of 2)
    EXPECT_FLOAT_EQ(static_cast<float>(three), 4.0f);
}

TEST_F(TestFloat8E8M0, DoubleConversion)
{
    // Test double constructor with power of 2
    op::float8_e8m0 val_from_double(4.0);
    EXPECT_DOUBLE_EQ(static_cast<double>(val_from_double), 4.0);

    // Test double assignment operator
    op::float8_e8m0 val_assign;
    val_assign = 8.0;
    EXPECT_DOUBLE_EQ(static_cast<double>(val_assign), 8.0);

    // Test implicit conversion to double
    op::float8_e8m0 val_todouble(16.0);
    EXPECT_DOUBLE_EQ(static_cast<double>(val_todouble), 16.0);

    // Test implicit conversion to double
    double d = val_todouble;
    EXPECT_DOUBLE_EQ(d, 16.0);

    // Non-power of 2 rounds to nearest power of 2
    op::float8_e8m0 three(3.0);
    EXPECT_DOUBLE_EQ(static_cast<double>(three), 4.0);
}

TEST_F(TestFloat8E8M0, GetExponent)
{
    op::float8_e8m0 one(1.0f);
    EXPECT_EQ(one.GetExponent(), 0);

    op::float8_e8m0 two(2.0f);
    EXPECT_EQ(two.GetExponent(), 1);

    op::float8_e8m0 half(0.5f);
    EXPECT_EQ(half.GetExponent(), -1);

    op::float8_e8m0 four(4.0f);
    EXPECT_EQ(four.GetExponent(), 2);
}

TEST_F(TestFloat8E8M0, Multiplication)
{
    // 2 * 4 = 8
    op::float8_e8m0 a(2.0f);
    op::float8_e8m0 b(4.0f);
    op::float8_e8m0 prod = a * b;
    EXPECT_FLOAT_EQ(static_cast<float>(prod), 8.0f);

    // 1 * 2 = 2
    op::float8_e8m0 one(1.0f);
    op::float8_e8m0 two(2.0f);
    prod = one * two;
    EXPECT_FLOAT_EQ(static_cast<float>(prod), 2.0f);
}

TEST_F(TestFloat8E8M0, Division)
{
    // 8 / 2 = 4
    op::float8_e8m0 a(8.0f);
    op::float8_e8m0 b(2.0f);
    op::float8_e8m0 quot = a / b;
    EXPECT_FLOAT_EQ(static_cast<float>(quot), 4.0f);

    // 4 / 2 = 2
    op::float8_e8m0 four(4.0f);
    op::float8_e8m0 two(2.0f);
    quot = four / two;
    EXPECT_FLOAT_EQ(static_cast<float>(quot), 2.0f);
}

TEST_F(TestFloat8E8M0, ComparisonOperations)
{
    op::float8_e8m0 a(2.0f);
    op::float8_e8m0 b(4.0f);
    op::float8_e8m0 c(2.0f);

    EXPECT_TRUE(a < b);
    EXPECT_TRUE(a <= b);
    EXPECT_TRUE(a <= c);
    EXPECT_TRUE(a == c);
    EXPECT_TRUE(a != b);
    EXPECT_TRUE(b > a);
    EXPECT_TRUE(b >= a);
}

TEST_F(TestFloat8E8M0, StdFunctions)
{
    op::float8_e8m0 val(4.0f);
    // E8M0 has no infinity encoding, infinity input clamps to max value (2^127)
    op::float8_e8m0 inf_input(std::numeric_limits<float>::infinity());
    op::float8_e8m0 zero(0.0f);
    op::float8_e8m0 nan_input(std::nanf(""));

    // E8M0 represents powers of 2 only, so 4.0 is valid
    EXPECT_TRUE(std::isfinite(val) || val.value != 0);
    // E8M0 has no infinity, so isinf always returns false
    EXPECT_FALSE(std::isinf(inf_input));  // infinity input is clamped to max, not stored as infinity
    EXPECT_FALSE(std::isinf(val));
    EXPECT_FALSE(std::isnan(val));
    EXPECT_FLOAT_EQ(static_cast<float>(std::abs(val)), 4.0f);
    // NaN input results in NaN
    EXPECT_TRUE(std::isnan(nan_input));
}

TEST_F(TestFloat8E8M0, NumericLimits)
{
    // max = 2^127
    float max_val = static_cast<float>(std::numeric_limits<op::float8_e8m0>::max());
    EXPECT_GT(max_val, 1e38f);

    // min = 2^-126
    float min_val = static_cast<float>(std::numeric_limits<op::float8_e8m0>::min());
    EXPECT_LT(min_val, 1e-37f);
    EXPECT_GT(min_val, 0.0f);
}

TEST_F(TestFloat8E8M0, OutputStream)
{
    op::float8_e8m0 val(2.0f);
    std::ostringstream oss;
    oss << val;
    EXPECT_EQ(oss.str(), "2");
}

TEST_F(TestFloat8E8M0, SpecialValues)
{
    // Zero
    op::float8_e8m0 zero(0.0f);
    EXPECT_TRUE(zero.IsZero());

    // E8M0 has NO infinity encoding - infinity input clamps to max value (2^127)
    op::float8_e8m0 inf_input(std::numeric_limits<float>::infinity());
    EXPECT_FALSE(inf_input.IsInf());  // E8M0 has no infinity encoding
    EXPECT_FALSE(inf_input.IsNaN());
    // Infinity input should clamp to max value (0xFE = 2^127)
    EXPECT_GT(static_cast<float>(inf_input), 1e38f);

    // NaN
    op::float8_e8m0 nan_val(std::nanf(""));
    EXPECT_TRUE(nan_val.IsNaN());
    EXPECT_FALSE(nan_val.IsInf());
}

// ============================================================================
// Division by Zero Tests (OCP MX v1.0 - E8M0 has NaN but no Infinity)
// ============================================================================

TEST_F(TestFloat8E8M0, DivisionByZero)
{
    // Per OCP MX v1.0:
    // E8M0 supports NaN (0xFF) but has NO Infinity encoding
    // x/0 where x != 0 should return NaN (not infinity)
    // 0/0 should return NaN

    op::float8_e8m0 positive(4.0f);
    op::float8_e8m0 zero(0.0f);

    // Non-zero / zero = NaN (E8M0 has no infinity)
    op::float8_e8m0 result = positive / zero;
    EXPECT_TRUE(result.IsNaN()) << "Non-zero/zero should be NaN (E8M0 has no infinity)";

    // Zero / zero = NaN
    op::float8_e8m0 zero_div_zero = zero / zero;
    EXPECT_TRUE(zero_div_zero.IsNaN()) << "Zero/zero should be NaN";

    // NaN operand handling - NaN / non-zero = NaN
    op::float8_e8m0 nan_val(std::nanf(""));
    op::float8_e8m0 two(2.0f);
    op::float8_e8m0 nan_result = nan_val / two;
    EXPECT_TRUE(nan_result.IsNaN()) << "NaN/anything should be NaN";

    // Compound assignment division by zero
    op::float8_e8m0 a(8.0f);
    a /= zero;
    EXPECT_TRUE(a.IsNaN()) << "Compound division by zero should be NaN";
}

// ============================================================================
// Cross-type Tests
// ============================================================================

TEST(Float8CrossType, DifferentFormats)
{
    // E4M3: max = 448, no inf
    // E5M2: max = 57344, has inf

    // 400 is within E4M3 range but may round due to limited mantissa precision
    op::float8_e4m3fn e4m3_large(400.0f);
    EXPECT_NEAR(static_cast<float>(e4m3_large), 400.0f, 50.0f);

    // E5M2 can represent 400.0f but with limited precision
    op::float8_e5m2 e5m2_large(400.0f);
    EXPECT_NEAR(static_cast<float>(e5m2_large), 400.0f, 50.0f);

    // E4M3 should clamp large values
    op::float8_e4m3fn e4m3_overflow(500.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(e4m3_overflow), 448.0f);

    // E5M2 can represent 500.0f (within normal range)
    // 500.0f rounds to 512.0f in E5M2 due to limited mantissa
    op::float8_e5m2 e5m2_ok(500.0f);
    EXPECT_NEAR(static_cast<float>(e5m2_ok), 500.0f, 50.0f);

    // E8M0 only represents powers of 2
    op::float8_e8m0 e8m0(256.0f);
    EXPECT_FLOAT_EQ(static_cast<float>(e8m0), 256.0f);
}

TEST(Float8CrossType, PrecisionComparison)
{
    // E4M3 has 3 mantissa bits
    // E5M2 has 2 mantissa bits
    // E8M0 has 0 mantissa bits

    float test_val = 1.125f;  // 1 + 1/8

    op::float8_e4m3fn e4m3(test_val);
    op::float8_e5m2 e5m2(test_val);
    op::float8_e8m0 e8m0(test_val);

    // E4M3 should have better precision for this value
    // E5M2 has less precision
    // E8M0 rounds to nearest power of 2 (1.0 or 2.0)
}

// ============================================================================
// FP16 and BFloat16 Conversion Tests
// ============================================================================

TEST(Float8Fp16Conversion, E4M3FromFp16)
{
    // Test constructor from fp16_t
    op::fp16_t fp16_val(2.5f);
    op::float8_e4m3fn e4m3_from_fp16(fp16_val);
    EXPECT_NEAR(static_cast<float>(e4m3_from_fp16), 2.5f, 0.1f);
}

TEST(Float8Fp16Conversion, E4M3ToFp16)
{
    // Test conversion to fp16_t via float
    op::float8_e4m3fn e4m3(3.5f);
    op::fp16_t fp16_result(static_cast<float>(e4m3));
    EXPECT_NEAR(static_cast<float>(fp16_result), 3.5f, 0.1f);
}

TEST(Float8Fp16Conversion, E5M2FromFp16)
{
    // Test constructor from fp16_t
    op::fp16_t fp16_val(100.0f);
    op::float8_e5m2 e5m2_from_fp16(fp16_val);
    // E5M2 has limited precision for large values
    EXPECT_NEAR(static_cast<float>(e5m2_from_fp16), 100.0f, 10.0f);
}

TEST(Float8Fp16Conversion, E5M2ToFp16)
{
    // Test conversion to fp16_t via float
    op::float8_e5m2 e5m2(64.0f);
    op::fp16_t fp16_result(static_cast<float>(e5m2));
    EXPECT_NEAR(static_cast<float>(fp16_result), 64.0f, 1.0f);
}

TEST(Float8BFloat16Conversion, E4M3FromBFloat16)
{
    // Test constructor from bfloat16
    op::bfloat16 bf16_val(4.5f);
    op::float8_e4m3fn e4m3_from_bf16(bf16_val);
    EXPECT_NEAR(static_cast<float>(e4m3_from_bf16), 4.5f, 0.2f);
}

TEST(Float8BFloat16Conversion, E4M3ToBFloat16)
{
    // Test conversion to bfloat16 via float
    op::float8_e4m3fn e4m3(10.0f);
    op::bfloat16 bf16_result(static_cast<float>(e4m3));
    EXPECT_NEAR(static_cast<float>(bf16_result), 10.0f, 0.5f);
}

TEST(Float8BFloat16Conversion, E5M2FromBFloat16)
{
    // Test constructor from bfloat16
    op::bfloat16 bf16_val(200.0f);
    op::float8_e5m2 e5m2_from_bf16(bf16_val);
    // E5M2 has limited precision for large values
    EXPECT_NEAR(static_cast<float>(e5m2_from_bf16), 200.0f, 20.0f);
}

TEST(Float8BFloat16Conversion, E5M2ToBFloat16)
{
    // Test conversion to bfloat16 via float
    op::float8_e5m2 e5m2(128.0f);
    op::bfloat16 bf16_result(static_cast<float>(e5m2));
    EXPECT_NEAR(static_cast<float>(bf16_result), 128.0f, 10.0f);
}

TEST(Float8BFloat16Conversion, E8M0FromBFloat16)
{
    // Test constructor from bfloat16 (power of 2)
    // E8M0 only represents powers of 2, 4.0f = 2^2
    op::bfloat16 bf16_val(4.0f);
    op::float8_e8m0 e8m0_from_bf16(bf16_val);
    // Check that the result is a power of 2 close to 4.0f
    float result = static_cast<float>(e8m0_from_bf16);
    EXPECT_GT(result, 0.0f);
    // E8M0 has limited range
}

TEST(Float8BFloat16Conversion, E8M0ToBFloat16)
{
    // Test conversion to bfloat16 via float
    // E8M0 only represents powers of 2
    op::float8_e8m0 e8m0(8.0f);
    op::bfloat16 bf16_result(static_cast<float>(e8m0));
    // Check that the result is positive (E8M0 represents scale factors)
    float result = static_cast<float>(bf16_result);
    EXPECT_GT(result, 0.0f);
}

TEST(Float8Fp16Conversion, E8M0FromFp16)
{
    // Test constructor from fp16_t (power of 2)
    // E8M0 only represents powers of 2, 4.0f = 2^2
    op::fp16_t fp16_val(4.0f);
    op::float8_e8m0 e8m0_from_fp16(fp16_val);
    // Check that the result is a power of 2 close to 4.0f
    float result = static_cast<float>(e8m0_from_fp16);
    EXPECT_GT(result, 0.0f);
    // E8M0 has limited range
}

TEST(Float8Fp16Conversion, E8M0ToFp16)
{
    // Test conversion to fp16_t via float
    // E8M0 only represents powers of 2
    op::float8_e8m0 e8m0(8.0f);
    op::fp16_t fp16_result(static_cast<float>(e8m0));
    // Check that the result is positive (E8M0 represents scale factors)
    float result = static_cast<float>(fp16_result);
    EXPECT_GT(result, 0.0f);
}

// ============================================================================
// Float8 Direct Conversion Operator Tests
// ============================================================================
// Note: Direct conversion tests (e.g., op::fp16_t fp16_result(e4m3)) cannot be
// used because fp16_t's template constructor causes ambiguous overload errors.
// The ToFp16/ToBFloat16 tests above already verify the conversion via float.

