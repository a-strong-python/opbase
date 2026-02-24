/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

/**
 * @file test_dynamic_capacity.cpp
 * @brief Unit tests for dynamic capacity expansion feature
 */

#include "gtest/gtest.h"
#include <memory>
#include <vector>

#include "kernel_context_holder.h"
#include "infershape_context_holder.h"
#include "tilingctx_builder.h"
#include "op_ctx_def.h"
#include "acl/acl.h"
#include "aclnn/acl_meta.h"
#include "aclnn/aclnn_base.h"
#include "opdev/op_def.h"

class DynamicCapacityUT : public testing::Test {
protected:
    static void SetUpTestCase()
    {
        setenv("ASCEND_OPP_PATH", OP_API_COMMON_UT_SRC_DIR, 1);
        op::internal::GetThreadLocalContext().cacheHasFull_ = true;
    }

    static void TearDownTestCase() {}

    void SetUp() override {}
    void TearDown() override {}
};

/**
 * @brief Test backward compatibility - old constants still work
 */
TEST_F(DynamicCapacityUT, TestBackwardCompatibility)
{
    // Verify backward compatibility aliases exist
    EXPECT_EQ(op::internal::MAX_OP_ARG_NUM, op::internal::INITIAL_OP_ARG_NUM);
    EXPECT_EQ(op::internal::ATTR_CAPACITY, op::internal::INITIAL_ATTR_CAPACITY);

    // Verify they have expected values
    EXPECT_EQ(op::internal::INITIAL_OP_ARG_NUM, 1024);
    EXPECT_EQ(op::internal::INITIAL_ATTR_CAPACITY, 32 * 1024);
}

/**
 * @brief Test context holders can be created successfully
 */
TEST_F(DynamicCapacityUT, TestContextCreation)
{
    // These should all create successfully with default capacity
    op::internal::KernelContextHolder kernelCtx;
    EXPECT_NE(kernelCtx.computeNodeInfo_, nullptr);
    EXPECT_NE(kernelCtx.opInArg_, nullptr);

    op::internal::InferShapeContextHolder inferCtx;
    EXPECT_NE(inferCtx.inferShapeCtx_, nullptr);

    op::internal::TilingCtxHolder tilingCtx;
    EXPECT_NE(tilingCtx.tilingCtx_, nullptr);
}

/**
 * @brief Test initial capacity values
 */
TEST_F(DynamicCapacityUT, TestInitialCapacityValues)
{
    // Verify initial capacity constants
    EXPECT_GE(op::internal::INITIAL_OP_ARG_NUM, 1024);
    EXPECT_GE(op::internal::INITIAL_ATTR_CAPACITY, 32 * 1024);
}
