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
#include "aclnn/aclnn_dump.h"
#include "dump/adump_pub.h"
#include "opdev/data_type_utils.h"
#include "op_dfx_internal.h"

#ifdef __cplusplus
extern "C" {
#endif

aclnnStatus aclnnDumpOpTensors(const char *opType, const char *opName, const aclTensor *tensors,
                               size_t inputTensorNum, size_t outputTensorNum, aclrtStream stream)
{
    CHECK_RET(opType != nullptr, ACLNN_ERR_PARAM_NULLPTR);
    CHECK_RET(opName != nullptr, ACLNN_ERR_PARAM_NULLPTR);
    CHECK_RET(tensors != nullptr, ACLNN_ERR_PARAM_NULLPTR);
    CHECK_RET(stream != nullptr, ACLNN_ERR_PARAM_NULLPTR);
    std::vector<Adx::TensorInfoV2> dumpTensors;
    std::vector<const aclTensor *> inputTensors;
    for (size_t i = 0; i < inputTensorNum; i++) {
        inputTensors.push_back(tensors + i);
    }
    op::internal::PrepareL2DumpTensor(dumpTensors, inputTensors, op::OpIOType::OpInputType);
    std::vector<const aclTensor *> outputTensors;
    for (size_t i = inputTensorNum; i < inputTensorNum + outputTensorNum; i++) {
        outputTensors.push_back(tensors + i);
    }
    op::internal::PrepareL2DumpTensor(dumpTensors, outputTensors, op::OpIOType::OpOutputType);
    auto res = Adx::AdumpDumpTensorV2(opType, opName, dumpTensors, stream);
    CHECK_RET(res == 0, ACLNN_ERR_INNER_OP_DUMP_TENSOR_DATA);
    return ACLNN_SUCCESS;
}

#ifdef __cplusplus
}
#endif
