/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * You refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

/**
 * @file test_capacity_expansion.cpp
 * @brief Unit tests for automatic capacity expansion of ATTR_CAPACITY, MAX_OP_ARG_NUM, and LAUNCH_ARG_SIZE
 */

#include "gtest/gtest.h"
#include <memory>
#include <stdlib.h>

#include "acl/acl.h"
#include "aclnn/acl_meta.h"
#include "kernel_context_holder.h"
#include "tilingctx_builder.h"
#include "infershape_context_holder.h"
#include "op_ctx_def.h"
#include "opdev/op_def.h"

namespace op::internal {

class CapacityExpansionUT : public testing::Test {
protected:
    static void SetUpTestCase()
    {
        setenv("ASCEND_OPP_PATH", OP_API_COMMON_UT_SRC_DIR, 1);
        GetThreadLocalContext().cacheHasFull_ = true;
    }

    static void TearDownTestCase() {}

    // Helper function to initialize DynamicComputeNodeInfo
    void InitDynamicComputeNodeInfo(DynamicComputeNodeInfo &info)
    {
        // Allocate computeNodeInfo_
        info.computeNodeInfoSize_ = sizeof(ComputeNodeInfo)
            + sizeof(AnchorInstanceInfo) * info.maxOpArgNum_
            + sizeof(CompileTimeTensorDesc) * info.maxOpArgNum_
            + sizeof(RuntimeAttrsDef) + info.attrCapacity_;
        info.computeNodeInfo_ = static_cast<ComputeNodeInfo *>(malloc(info.computeNodeInfoSize_));
        ASSERT_NE(info.computeNodeInfo_, nullptr);
        (void)memset_s(info.computeNodeInfo_, info.computeNodeInfoSize_, 0, info.computeNodeInfoSize_);

        // Set up pointers
        info.anchorInfo_ = PtrCastTo<AnchorInstanceInfo>(&info.computeNodeInfo_->place_holder);
        info.compileDesc_ = PtrCastTo<CompileTimeTensorDesc>(info.anchorInfo_ + info.maxOpArgNum_);
        size_t attrOffset = sizeof(CompileTimeTensorDesc) * info.maxOpArgNum_;
        info.attrDef_ = PtrCastTo<RuntimeAttrsDef>(PtrShift(info.compileDesc_, attrOffset));
        info.attrDef_->attr_num = 0;
        info.attrDataStart_ = PtrCastTo<uint8_t>(info.attrDef_ + 1);
        info.outputAnchorInfo_ = PtrCastTo<AnchorInstanceInfo>(static_cast<uint8_t *>(info.attrDataStart_) + info.attrCapacity_);

        // Allocate opInArg_
        size_t opInArgSize = sizeof(AsyncAnyValue) * info.maxOpArgNum_;
        info.opInArg_ = static_cast<AsyncAnyValue *>(malloc(opInArgSize));
        ASSERT_NE(info.opInArg_, nullptr);
        (void)memset_s(info.opInArg_, opInArgSize, 0, opInArgSize);
    }
};

/**
 * @brief Test DynamicComputeNodeInfo::ExpandOpArgCapacity
 */
TEST_F(CapacityExpansionUT, ExpandOpArgCapacity_Test)
{
    DynamicComputeNodeInfo dynamicInfo;
    InitDynamicComputeNodeInfo(dynamicInfo);

    // Initial capacity should be MAX_OP_ARG_NUM
    EXPECT_EQ(dynamicInfo.maxOpArgNum_, MAX_OP_ARG_NUM);
    EXPECT_NE(dynamicInfo.computeNodeInfo_, nullptr);
    EXPECT_NE(dynamicInfo.opInArg_, nullptr);

    // Request expansion to 2 * MAX_OP_ARG_NUM
    size_t requiredSize = MAX_OP_ARG_NUM * 2;
    aclnnStatus ret = dynamicInfo.ExpandOpArgCapacity(requiredSize);
    EXPECT_EQ(ret, ACLNN_SUCCESS);

    // After expansion, capacity should be at least 2 * MAX_OP_ARG_NUM
    EXPECT_GE(dynamicInfo.maxOpArgNum_, requiredSize);

    // Verify pointers are still valid after expansion
    EXPECT_NE(dynamicInfo.computeNodeInfo_, nullptr);
    EXPECT_NE(dynamicInfo.anchorInfo_, nullptr);
    EXPECT_NE(dynamicInfo.compileDesc_, nullptr);

    // Request expansion again to verify further growth
    size_t newRequiredSize = dynamicInfo.maxOpArgNum_ * 2;
    ret = dynamicInfo.ExpandOpArgCapacity(newRequiredSize);
    EXPECT_EQ(ret, ACLNN_SUCCESS);
    EXPECT_GE(dynamicInfo.maxOpArgNum_, newRequiredSize);
}

/**
 * @brief Test DynamicComputeNodeInfo::ExpandAttrCapacity
 */
TEST_F(CapacityExpansionUT, ExpandAttrCapacity_Test)
{
    DynamicComputeNodeInfo dynamicInfo;
    InitDynamicComputeNodeInfo(dynamicInfo);

    // Initial capacity should be ATTR_CAPACITY
    EXPECT_EQ(dynamicInfo.attrCapacity_, ATTR_CAPACITY);

    // Request expansion to 2 * ATTR_CAPACITY
    size_t requiredSize = ATTR_CAPACITY * 2;
    aclnnStatus ret = dynamicInfo.ExpandAttrCapacity(requiredSize);
    EXPECT_EQ(ret, ACLNN_SUCCESS);

    // After expansion, capacity should be at least 2 * ATTR_CAPACITY
    EXPECT_GE(dynamicInfo.attrCapacity_, requiredSize);

    // Verify pointers are still valid after expansion
    EXPECT_NE(dynamicInfo.computeNodeInfo_, nullptr);
    EXPECT_NE(dynamicInfo.attrDataStart_, nullptr);
}

/**
 * @brief Test DynamicComputeNodeInfo::ExpandOpInArgCapacity
 */
TEST_F(CapacityExpansionUT, ExpandOpInArgCapacity_Test)
{
    DynamicComputeNodeInfo dynamicInfo;
    InitDynamicComputeNodeInfo(dynamicInfo);

    // Initial capacity should be MAX_OP_ARG_NUM
    EXPECT_EQ(dynamicInfo.maxOpArgNum_, MAX_OP_ARG_NUM);

    // Request expansion to 2 * MAX_OP_ARG_NUM
    size_t requiredSize = MAX_OP_ARG_NUM * 2;
    aclnnStatus ret = dynamicInfo.ExpandOpInArgCapacity(requiredSize);
    EXPECT_EQ(ret, ACLNN_SUCCESS);

    // After expansion, capacity should be at least 2 * MAX_OP_ARG_NUM
    EXPECT_GE(dynamicInfo.maxOpArgNum_, requiredSize);
    EXPECT_NE(dynamicInfo.opInArg_, nullptr);
}

/**
 * @brief Test that expansion doesn't happen when not needed
 */
TEST_F(CapacityExpansionUT, NoExpansionWhenNotNeeded_Test)
{
    DynamicComputeNodeInfo dynamicInfo;
    InitDynamicComputeNodeInfo(dynamicInfo);

    size_t originalCapacity = dynamicInfo.maxOpArgNum_;

    // Request size smaller than current capacity
    aclnnStatus ret = dynamicInfo.ExpandOpArgCapacity(originalCapacity / 2);
    EXPECT_EQ(ret, ACLNN_SUCCESS);

    // Capacity should remain unchanged
    EXPECT_EQ(dynamicInfo.maxOpArgNum_, originalCapacity);
}

/**
 * @brief Test DynamicTilingBuffer::ExpandLaunchArgSize
 */
TEST_F(CapacityExpansionUT, ExpandLaunchArgSize_Test)
{
    DynamicTilingBuffer dynamicBuffer;

    // Initialize buffer
    aclnnStatus ret = dynamicBuffer.Init(MAX_TILING_DATA_SIZE);
    EXPECT_EQ(ret, ACLNN_SUCCESS);
    EXPECT_NE(dynamicBuffer.buffer_, nullptr);

    // Initial launch arg size should be LAUNCH_ARG_SIZE
    EXPECT_EQ(dynamicBuffer.launchArgSize_, LAUNCH_ARG_SIZE);

    // Request expansion to 2 * LAUNCH_ARG_SIZE
    size_t requiredSize = LAUNCH_ARG_SIZE * 2;
    ret = dynamicBuffer.ExpandLaunchArgSize(requiredSize);
    EXPECT_EQ(ret, ACLNN_SUCCESS);

    // After expansion, capacity should be at least 2 * LAUNCH_ARG_SIZE
    EXPECT_GE(dynamicBuffer.launchArgSize_, requiredSize);
}

/**
 * @brief Test vector-like growth factor (doubling)
 */
TEST_F(CapacityExpansionUT, VectorLikeGrowthFactor_Test)
{
    DynamicComputeNodeInfo dynamicInfo;
    InitDynamicComputeNodeInfo(dynamicInfo);

    // Test that growth follows vector-like pattern (doubling)
    size_t originalCapacity = dynamicInfo.maxOpArgNum_;

    // Request 1.5x capacity - should expand to 2x
    aclnnStatus ret = dynamicInfo.ExpandOpArgCapacity(static_cast<size_t>(originalCapacity * 1.5));
    EXPECT_EQ(ret, ACLNN_SUCCESS);
    EXPECT_EQ(dynamicInfo.maxOpArgNum_, originalCapacity * 2);

    // Request 3x original capacity - should expand to 4x
    ret = dynamicInfo.ExpandOpArgCapacity(originalCapacity * 3);
    EXPECT_EQ(ret, ACLNN_SUCCESS);
    EXPECT_EQ(dynamicInfo.maxOpArgNum_, originalCapacity * 4);
}

/**
 * @brief Test KernelContextHolder with large number of args
 */
TEST_F(CapacityExpansionUT, KernelContextHolderLargeArgs_Test)
{
    KernelContextHolder holder;

    // Initial capacity check
    EXPECT_GE(holder.dynamicInfo_.maxOpArgNum_, MAX_OP_ARG_NUM);

    // Simulate adding many inputs/outputs to trigger expansion
    // This tests the integration with the actual KernelContextHolder class
    size_t requiredSize = MAX_OP_ARG_NUM + 1;
    aclnnStatus ret = holder.dynamicInfo_.ExpandOpArgCapacity(requiredSize);
    EXPECT_EQ(ret, ACLNN_SUCCESS);
    EXPECT_GE(holder.dynamicInfo_.maxOpArgNum_, requiredSize);
}

/**
 * @brief Test InferShapeContextHolder with large number of args
 */
TEST_F(CapacityExpansionUT, InferShapeContextHolderLargeArgs_Test)
{
    InferShapeContextHolder holder;

    // Initial capacity check
    EXPECT_EQ(holder.maxOpArgNum_, MAX_OP_ARG_NUM);

    // The expansion happens in UpdateInferShapeContext when kernelCtx has many args
    // For this test, we verify the initial state and capacity member
    EXPECT_NE(holder.inferShapeCtx_, nullptr);
    EXPECT_NE(holder.inferShapeValues_, nullptr);
}

/**
 * @brief Test TilingCtxHolder with large number of args
 */
TEST_F(CapacityExpansionUT, TilingCtxHolderLargeArgs_Test)
{
    TilingCtxHolder holder;

    // Initial capacity check
    EXPECT_EQ(holder.maxOpArgNum_, MAX_OP_ARG_NUM);
    EXPECT_NE(holder.tilingCtx_, nullptr);
    EXPECT_NE(holder.dynamicBuffer_.buffer_, nullptr);

    // Verify dynamic buffer is initialized
    EXPECT_EQ(holder.dynamicBuffer_.launchArgSize_, LAUNCH_ARG_SIZE);
}

/**
 * @brief Test minimum expansion trigger values
 */
TEST_F(CapacityExpansionUT, MinimumExpansionTrigger_Test)
{
    DynamicComputeNodeInfo dynamicInfo;
    InitDynamicComputeNodeInfo(dynamicInfo);

    // Test that expansion is only triggered when exceeding current capacity
    size_t currentCapacity = dynamicInfo.maxOpArgNum_;

    // Exactly at capacity - no expansion needed
    aclnnStatus ret = dynamicInfo.ExpandOpArgCapacity(currentCapacity);
    EXPECT_EQ(ret, ACLNN_SUCCESS);
    EXPECT_EQ(dynamicInfo.maxOpArgNum_, currentCapacity);

    // One more than capacity - expansion should trigger
    ret = dynamicInfo.ExpandOpArgCapacity(currentCapacity + 1);
    EXPECT_EQ(ret, ACLNN_SUCCESS);
    EXPECT_GT(dynamicInfo.maxOpArgNum_, currentCapacity);
}

/**
 * @brief Test ATTR_CAPACITY minimum expansion trigger
 */
TEST_F(CapacityExpansionUT, AttrCapacityMinimumExpansionTrigger_Test)
{
    DynamicComputeNodeInfo dynamicInfo;
    InitDynamicComputeNodeInfo(dynamicInfo);

    // Test that expansion is only triggered when exceeding current capacity
    size_t currentCapacity = dynamicInfo.attrCapacity_;

    // Exactly at capacity - no expansion needed
    aclnnStatus ret = dynamicInfo.ExpandAttrCapacity(currentCapacity);
    EXPECT_EQ(ret, ACLNN_SUCCESS);
    EXPECT_EQ(dynamicInfo.attrCapacity_, currentCapacity);

    // One more than capacity - expansion should trigger
    ret = dynamicInfo.ExpandAttrCapacity(currentCapacity + 1);
    EXPECT_EQ(ret, ACLNN_SUCCESS);
    EXPECT_GT(dynamicInfo.attrCapacity_, currentCapacity);
}

} // namespace op::internal
