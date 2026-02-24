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
    inferShapeCtxSize_ = sizeof(KernelRunContext) + sizeof(AsyncAnyValue *) * (ctxOpArgCapacity_ + inferShapeValueNum_);
    inferShapeCtx_ = static_cast<KernelRunContext *>(malloc(inferShapeCtxSize_));
    OP_CHECK(inferShapeCtx_ != nullptr, OP_LOGE(ACLNN_ERR_INNER, "malloc failed. %zu", inferShapeCtxSize_), return);
    size_t sz = sizeof(AsyncAnyValue) * inferShapeValueNum_;
    inferShapeValues_ = static_cast<AsyncAnyValue *>(malloc(sz));
    OP_CHECK(inferShapeValues_ != nullptr, OP_LOGE(ACLNN_ERR_INNER, "malloc failed. %zu", sz), return);
}

aclnnStatus InferShapeContextHolder::UpdateInferShapeContext(const KernelContextHolder *kernelCtx) const
{
    CHECK_COND(kernelCtx != nullptr, ACLNN_ERR_RUNTIME_ERROR, "kernelCtx is NULL");

    // Check if we need to expand capacity
    size_t requiredCapacity = kernelCtx->inputNum_ + kernelCtx->outputNum_ + inferShapeValueNum_;
    if (requiredCapacity > ctxOpArgCapacity_) {
        OP_LOGI("InferShape context capacity %zu insufficient, need %zu, expanding...",
                ctxOpArgCapacity_, requiredCapacity);
        // const_cast is safe here as we're only expanding capacity, not changing logical state
        aclnnStatus ret = const_cast<InferShapeContextHolder *>(this)->ExpandInferShapeCtxCapacity(requiredCapacity);
        if (ret != ACLNN_SUCCESS) {
            OP_LOGE(ACLNN_ERR_INNER, "Failed to expand infer shape context capacity.");
            return ACLNN_ERR_INNER;
        }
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

aclnnStatus InferShapeContextHolder::ExpandInferShapeCtxCapacity(size_t requiredCapacity)
{
    // Vector-style growth: double the capacity until it meets the requirement
    constexpr size_t DOUBLE = 2;
    size_t newCapacity = ctxOpArgCapacity_;
    while (newCapacity < requiredCapacity) {
        newCapacity *= DOUBLE;
    }

    OP_LOGI("Expanding infer shape context capacity from %zu to %zu", ctxOpArgCapacity_, newCapacity);

    // Calculate new size
    size_t newCtxSize = sizeof(KernelRunContext) + sizeof(AsyncAnyValue *) * (newCapacity + inferShapeValueNum_);

    // Allocate new context (禁用realloc, 使用malloc+memcpy)
    KernelRunContext *newCtx = static_cast<KernelRunContext *>(malloc(newCtxSize));
    OP_CHECK(newCtx != nullptr,
        OP_LOGE(ACLNN_ERR_INNER, "Failed to malloc new inferShapeCtx. size: %zu", newCtxSize),
        return ACLNN_ERR_INNER);

    // Copy old data and zero out new space
    OP_CHECK(memcpy_s(newCtx, newCtxSize, inferShapeCtx_, inferShapeCtxSize_) == EOK,
        OP_LOGE(ACLNN_ERR_INNER, "Failed to memcpy inferShapeCtx."),
        free(newCtx);
        return ACLNN_ERR_INNER);

    // Zero out the newly allocated space
    size_t additionalSize = newCtxSize - inferShapeCtxSize_;
    if (additionalSize > 0) {
        (void)memset_s(static_cast<uint8_t *>(static_cast<void *>(newCtx)) + inferShapeCtxSize_,
                      additionalSize, 0, additionalSize);
    }

    // Free old memory and update pointer
    free(inferShapeCtx_);
    inferShapeCtx_ = newCtx;
    inferShapeCtxSize_ = newCtxSize;
    ctxOpArgCapacity_ = newCapacity;

    OP_LOGI("Successfully expanded infer shape context capacity to %zu", ctxOpArgCapacity_);
    return ACLNN_SUCCESS;
}

}
}
