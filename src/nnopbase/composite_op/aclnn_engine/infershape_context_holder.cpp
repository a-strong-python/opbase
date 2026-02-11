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
    auto ctxSize = sizeof(KernelRunContext) + sizeof(AsyncAnyValue *) * (maxOpArgNum_ + inferShapeValueNum_);
    inferShapeCtx_ = static_cast<KernelRunContext *>(malloc(ctxSize));
    OP_CHECK(inferShapeCtx_ != nullptr, OP_LOGE(ACLNN_ERR_INNER, "malloc failed. %zu", ctxSize), return);
    (void)memset_s(inferShapeCtx_, ctxSize, 0, ctxSize);
    size_t sz = sizeof(AsyncAnyValue) * inferShapeValueNum_;
    inferShapeValues_ = static_cast<AsyncAnyValue *>(malloc(sz));
    OP_CHECK(inferShapeValues_ != nullptr, OP_LOGE(ACLNN_ERR_INNER, "malloc failed. %zu", sz), return);
    (void)memset_s(inferShapeValues_, sz, 0, sz);
}

aclnnStatus InferShapeContextHolder::UpdateInferShapeContext(const KernelContextHolder *kernelCtx)
{
    CHECK_COND(kernelCtx != nullptr, ACLNN_ERR_RUNTIME_ERROR, "kernelCtx is NULL");

    // Check if we need to expand capacity
    size_t requiredArgs = kernelCtx->inputNum_ + kernelCtx->outputNum_;
    if (requiredArgs > maxOpArgNum_) {
        // Expand with vector-like strategy (double the capacity)
        size_t newCapacity = maxOpArgNum_;
        constexpr size_t growthFactor = 2;
        while (newCapacity < requiredArgs) {
            newCapacity *= growthFactor;
        }

        auto newCtxSize = sizeof(KernelRunContext) + sizeof(AsyncAnyValue *) * (newCapacity + inferShapeValueNum_);
        void *newCtx = std::malloc(newCtxSize);
        OP_CHECK(newCtx != nullptr, OP_LOGE(ACLNN_ERR_INNER, "malloc failed. %zu", newCtxSize),
            return ACLNN_ERR_INNER);

        // Copy old data
        size_t oldCtxSize = sizeof(KernelRunContext) + sizeof(AsyncAnyValue *) * (maxOpArgNum_ + inferShapeValueNum_);
        OP_CHECK(memcpy_s(newCtx, newCtxSize, inferShapeCtx_, oldCtxSize) == EOK,
            OP_LOGE(ACLNN_ERR_INNER, "failed to memcpy inferShapeCtx."),
            std::free(newCtx);
            return ACLNN_ERR_INNER);

        // Zero out new portion
        (void)memset_s(static_cast<uint8_t *>(newCtx) + oldCtxSize, newCtxSize - oldCtxSize, 0, newCtxSize - oldCtxSize);

        std::free(inferShapeCtx_);
        inferShapeCtx_ = static_cast<KernelRunContext *>(newCtx);
        size_t oldCapacity = maxOpArgNum_;
        maxOpArgNum_ = newCapacity;
        OP_LOGI("Expanded InferShapeContextHolder opArg capacity from %zu to %zu.", oldCapacity, maxOpArgNum_);
    }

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
