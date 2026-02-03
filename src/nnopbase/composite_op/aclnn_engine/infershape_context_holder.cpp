/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#include "infershape_context_holder.h"
#include "kernel_utils.h"

namespace op {
namespace internal {

constexpr size_t INFER_SHAPE_VALUES_OFFSET = 2;

void InferShapeContextHolder::BuildInferShapeContext()
{
    ctxCapacity_ = INITIAL_OP_ARG_NUM;
    auto ctxSize = sizeof(KernelRunContext) + sizeof(AsyncAnyValue *) * (ctxCapacity_ + inferShapeValueNum_);
    inferShapeCtx_ = static_cast<KernelRunContext *>(malloc(ctxSize));
    OP_CHECK(inferShapeCtx_ != nullptr, OP_LOGE(ACLNN_ERR_INNER, "malloc failed. %zu", ctxSize), return);
    (void)memset_s(inferShapeCtx_, ctxSize, 0, ctxSize);
    size_t sz = sizeof(AsyncAnyValue) * inferShapeValueNum_;
    inferShapeValues_ = static_cast<AsyncAnyValue *>(malloc(sz));
    OP_CHECK(inferShapeValues_ != nullptr, OP_LOGE(ACLNN_ERR_INNER, "malloc failed. %zu", sz), return);
}

aclnnStatus InferShapeContextHolder::ResizeInferShapeCtx(size_t requiredCapacity)
{
    if (requiredCapacity <= ctxCapacity_) {
        return ACLNN_SUCCESS;
    }

    size_t newCapacity = CalculateNextCapacity(ctxCapacity_, requiredCapacity);
    size_t newCtxSize = sizeof(KernelRunContext) + sizeof(AsyncAnyValue *) * (newCapacity + inferShapeValueNum_);
    KernelRunContext *newCtx = static_cast<KernelRunContext *>(realloc(inferShapeCtx_, newCtxSize));
    OP_CHECK(newCtx != nullptr, OP_LOGE(ACLNN_ERR_INNER, "failed to realloc inferShapeCtx to size %zu", newCapacity),
        return ACLNN_ERR_INNER);

    // Initialize newly allocated memory
    if (newCapacity > ctxCapacity_) {
        size_t oldValuesSize = sizeof(AsyncAnyValue *) * (ctxCapacity_ + inferShapeValueNum_);
        size_t newValuesSize = sizeof(AsyncAnyValue *) * (newCapacity + inferShapeValueNum_);
        (void)memset_s(reinterpret_cast<uint8_t *>(newCtx) + sizeof(KernelRunContext) + oldValuesSize,
                       newValuesSize - oldValuesSize, 0, newValuesSize - oldValuesSize);
    }

    inferShapeCtx_ = newCtx;
    ctxCapacity_ = newCapacity;
    OP_LOGI("Successfully expanded inferShapeCtx capacity to %zu", newCapacity);
    return ACLNN_SUCCESS;
}

aclnnStatus InferShapeContextHolder::UpdateInferShapeContext(const KernelContextHolder *kernelCtx)
{
    CHECK_COND(kernelCtx != nullptr, ACLNN_ERR_RUNTIME_ERROR, "kernelCtx is NULL");

    size_t requiredSize = kernelCtx->inputNum_ + kernelCtx->outputNum_ + inferShapeValueNum_;
    OP_CHECK(ResizeInferShapeCtx(requiredSize) == ACLNN_SUCCESS,
        OP_LOGE(ACLNN_ERR_INNER, "failed to resize inferShapeCtx for required size %zu", requiredSize),
        return ACLNN_ERR_INNER);

    inferShapeCtx_->compute_node_info = kernelCtx->computeNodeInfo_;
    inferShapeCtx_->kernel_extend_info = &kernelCtx->kernelExtendInfo_;

    inferShapeCtx_->input_size = kernelCtx->inputNum_ + inferShapeValueNum_;
    inferShapeCtx_->output_size = kernelCtx->outputNum_;
    inferShapeCtx_->output_start = inferShapeCtx_->values + inferShapeCtx_->input_size;

    for (size_t i = 0; i < kernelCtx->inputNum_; ++i) {
        inferShapeCtx_->values[i] = kernelCtx->opInArg_ + i;
    }
    inferShapeCtx_->values[kernelCtx->inputNum_ + 1] = inferShapeValues_;
    inferShapeCtx_->values[kernelCtx->inputNum_ + INFER_SHAPE_VALUES_OFFSET] = inferShapeValues_ + 1;

    for (size_t i = 0; i < kernelCtx->outputNum_; ++i) {
        inferShapeCtx_->values[i + inferShapeCtx_->input_size] = kernelCtx->opInArg_ + kernelCtx->inputNum_ + i;
    }
    return ACLNN_SUCCESS;
}

InferShapeContextHolder::~InferShapeContextHolder()
{
    FREE(inferShapeCtx_);
    FREE(inferShapeValues_);
}
}
}
