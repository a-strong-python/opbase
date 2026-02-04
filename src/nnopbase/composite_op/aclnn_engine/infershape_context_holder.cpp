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
    // Use initial capacity instead of MAX_OP_ARG_NUM for dynamic growth
    inferShapeCtxArgCapacity_ = MAX_OP_ARG_INIT_CAPACITY;
    auto ctxSize = sizeof(KernelRunContext) + sizeof(AsyncAnyValue *) * (inferShapeCtxArgCapacity_ + inferShapeValueNum_);
    inferShapeCtx_ = static_cast<KernelRunContext *>(malloc(ctxSize));
    OP_CHECK(inferShapeCtx_ != nullptr, OP_LOGE(ACLNN_ERR_INNER, "malloc failed. %zu", ctxSize), return);
    (void)memset_s(inferShapeCtx_, ctxSize, 0, ctxSize);
    size_t sz = sizeof(AsyncAnyValue) * inferShapeValueNum_;
    inferShapeValues_ = static_cast<AsyncAnyValue *>(malloc(sz));
    OP_CHECK(inferShapeValues_ != nullptr, OP_LOGE(ACLNN_ERR_INNER, "malloc failed. %zu", sz), return);
    (void)memset_s(inferShapeValues_, sz, 0, sz);
}

aclnnStatus InferShapeContextHolder::UpdateInferShapeContext(const KernelContextHolder *kernelCtx) const
{
    CHECK_COND(kernelCtx != nullptr, ACLNN_ERR_RUNTIME_ERROR, "kernelCtx is NULL");

    // Ensure capacity before updating (cast away const for internal capacity management)
    auto *mutableThis = const_cast<InferShapeContextHolder *>(this);
    size_t requiredSize = kernelCtx->inputNum_ + inferShapeValueNum_;
    aclnnStatus ret = mutableThis->EnsureInferShapeCtxCapacity(requiredSize);
    OP_CHECK(ret == ACLNN_SUCCESS,
             OP_LOGE(ACLNN_ERR_INNER, "Failed to ensure inferShapeCtx capacity for %zu args", requiredSize),
             return ret);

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

aclnnStatus InferShapeContextHolder::EnsureInferShapeCtxCapacity(size_t requiredSize)
{
    if (inferShapeCtxArgCapacity_ >= requiredSize) {
        return ACLNN_SUCCESS;
    }
    OP_LOGI("need expand, inferShapeCtxArgCapacity_ is %zu and requiredSize is %zu",
             inferShapeCtxArgCapacity_, requiredSize);

    // Calculate new capacity following std::vector growth strategy
    size_t newCapacity = DynamicOpArgCapacity::CalculateNextCapacity(inferShapeCtxArgCapacity_, requiredSize);
    size_t newCtxSize = sizeof(KernelRunContext) + sizeof(AsyncAnyValue *) * (newCapacity + inferShapeValueNum_);
    size_t oldCtxSize = sizeof(KernelRunContext) + sizeof(AsyncAnyValue *) * (inferShapeCtxArgCapacity_ + inferShapeValueNum_);

    // Allocate new memory block (avoid realloc)
    KernelRunContext *newInferShapeCtx = static_cast<KernelRunContext *>(malloc(newCtxSize));
    OP_CHECK(newInferShapeCtx != nullptr,
             OP_LOGE(ACLNN_ERR_INNER, "Failed to allocate inferShapeCtx_ to capacity %zu", newCapacity),
             return ACLNN_ERR_INNER);

    // Copy old data to new memory
    errno_t rc = memcpy_s(newInferShapeCtx, newCtxSize, inferShapeCtx_, oldCtxSize);
    if (rc != EOK) {
        OP_LOGE(ACLNN_ERR_INNER, "Failed to copy inferShapeCtx_ data");
        std::free(newInferShapeCtx);
        return ACLNN_ERR_INNER;
    }

    // Initialize newly allocated memory
    if (newCapacity > inferShapeCtxArgCapacity_) {
        size_t newSize = newCtxSize - oldCtxSize;
        (void)memset_s(reinterpret_cast<uint8_t *>(newInferShapeCtx) + oldCtxSize, newSize, 0, newSize);
    }

    // Free old memory and update pointer
    std::free(inferShapeCtx_);
    inferShapeCtx_ = newInferShapeCtx;
    inferShapeCtxArgCapacity_ = newCapacity;
    OP_LOGI("InferShapeCtx arg capacity expanded to %zu", inferShapeCtxArgCapacity_);
    return ACLNN_SUCCESS;
}

InferShapeContextHolder::~InferShapeContextHolder()
{
    FREE(inferShapeCtx_);
    FREE(inferShapeValues_);
}
}
}
