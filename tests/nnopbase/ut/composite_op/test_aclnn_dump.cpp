/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */
#include <string>
#include <vector>
#include "gtest/gtest.h"
#include "aclnn/aclnn_dump.h"
#include "opdev/data_type_utils.h"
#include "op_dfx_internal.h"

using namespace std;
using namespace op;

#define INPUT(x, y, z) aclTensor(x, y, z)
#define INIT_ACL_TENSOR_ARRAY(tensors, ...)  aclTensor tensors[] = {__VA_ARGS__}

class AclnnDumpApiTest : public testing::Test {
};

TEST_F(AclnnDumpApiTest, DumpOpTensors)
{
    aclrtStream stream = (aclrtStream)0x1234;
    aclnnStatus ret = aclnnDumpOpTensors(nullptr, nullptr, nullptr, 0, 0, nullptr);
    EXPECT_EQ(ret, ACLNN_ERR_PARAM_NULLPTR);
    ret = aclnnDumpOpTensors("opType", nullptr, nullptr, 0, 0, nullptr);
    EXPECT_EQ(ret, ACLNN_ERR_PARAM_NULLPTR);
    ret = aclnnDumpOpTensors("opType", "opName", nullptr, 0, 0, nullptr);
    EXPECT_EQ(ret, ACLNN_ERR_PARAM_NULLPTR);
    INIT_ACL_TENSOR_ARRAY(tensors, INPUT(op::DataType::DT_FLOAT, op::Format::FORMAT_NHWC, op::Format::FORMAT_ND),
                                   INPUT(op::DataType::DT_FLOAT, op::Format::FORMAT_NHWC, op::Format::FORMAT_ND));
    EXPECT_EQ(ret, ACLNN_ERR_PARAM_NULLPTR);
    ret = aclnnDumpOpTensors("opType", "opName", tensors, 1, 1, stream);
    EXPECT_EQ(ret, ACLNN_SUCCESS);
}
