/**
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

/*!
 * \file bfloat16.cpp
 * \brief BFloat16 type conversion operators to float8/float6/float4 types
 */
#include "opdev/bfloat16.h"
#include "opdev/float8_e4m3fn.h"
#include "opdev/float8_e5m2.h"
#include "opdev/float8_e8m0.h"
#include "opdev/float6_e3m2.h"
#include "opdev/float6_e2m3.h"
#include "opdev/float4_e2m1.h"
#include "opdev/float4_e1m2.h"
#include "opdev/hifloat4.h"

namespace op {

// Conversion operators from bfloat16 to float8/float6/float4 types
bfloat16::operator float8_e4m3fn() const
{
    return float8_e4m3fn(static_cast<float>(*this));
}

bfloat16::operator float8_e5m2() const
{
    return float8_e5m2(static_cast<float>(*this));
}

bfloat16::operator float8_e8m0() const
{
    return float8_e8m0(static_cast<float>(*this));
}

bfloat16::operator float6_e3m2() const
{
    return float6_e3m2(static_cast<float>(*this));
}

bfloat16::operator float6_e2m3() const
{
    return float6_e2m3(static_cast<float>(*this));
}

bfloat16::operator float4_e2m1() const
{
    return float4_e2m1(static_cast<float>(*this));
}

bfloat16::operator float4_e1m2() const
{
    return float4_e1m2(static_cast<float>(*this));
}

bfloat16::operator hifloat4() const
{
    return hifloat4(static_cast<float>(*this));
}

} // namespace op
