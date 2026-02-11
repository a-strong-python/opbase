/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#include "kernel_context_holder.h"
#include "opdev/data_type_utils.h"
#include "opdev/format_utils.h"
#include "kernel_utils.h"
#include "opdev/op_errno.h"

namespace op::internal {

void KernelContextHolder::BuildComputeNodeInfo()
{
    dynamicInfo_.computeNodeInfoSize_ = sizeof(ComputeNodeInfo)
        + sizeof(AnchorInstanceInfo) * dynamicInfo_.maxOpArgNum_
        + sizeof(CompileTimeTensorDesc) * dynamicInfo_.maxOpArgNum_
        + sizeof(RuntimeAttrsDef) + dynamicInfo_.attrCapacity_;
    dynamicInfo_.computeNodeInfo_ = static_cast<ComputeNodeInfo *>(malloc(dynamicInfo_.computeNodeInfoSize_));
    if (dynamicInfo_.computeNodeInfo_ == nullptr) {
        return;
    }
    (void)memset_s(dynamicInfo_.computeNodeInfo_, dynamicInfo_.computeNodeInfoSize_, 0, dynamicInfo_.computeNodeInfoSize_);
    dynamicInfo_.anchorInfo_ = PtrCastTo<AnchorInstanceInfo>(&dynamicInfo_.computeNodeInfo_->place_holder);
    // Set other pointers
    dynamicInfo_.compileDesc_ = PtrCastTo<CompileTimeTensorDesc>(dynamicInfo_.anchorInfo_ + dynamicInfo_.maxOpArgNum_);
    size_t attrOffset = sizeof(CompileTimeTensorDesc) * dynamicInfo_.maxOpArgNum_;
    dynamicInfo_.attrDef_ = PtrCastTo<RuntimeAttrsDef>(PtrShift(dynamicInfo_.compileDesc_, attrOffset));
    dynamicInfo_.attrDataStart_ = PtrCastTo<uint8_t>(dynamicInfo_.attrDef_ + 1);
    dynamicInfo_.outputAnchorInfo_ = PtrCastTo<AnchorInstanceInfo>(dynamicInfo_.attrDataStart_ + dynamicInfo_.attrCapacity_);
}

void KernelContextHolder::BuildOpInOutArg()
{
    size_t sz = sizeof(AsyncAnyValue) * dynamicInfo_.maxOpArgNum_;
    dynamicInfo_.opInArg_ = static_cast<AsyncAnyValue *>(malloc(sz));
    if (dynamicInfo_.opInArg_ == nullptr) {
        return;
    }
    (void)memset_s(dynamicInfo_.opInArg_, sz, 0, sz);
}

void KernelContextHolder::UpdateKernelExtendInfo(const char *kernelType, const char *kernelName)
{
    kernelExtendInfo_.kernel_type_ = kernelType;
    kernelExtendInfo_.kernel_name_ = kernelName;
}

void KernelContextHolder::UpdateCompileDescOffset(size_t irInputNum)
{
    dynamicInfo_.compileDesc_ = PtrCastTo<CompileTimeTensorDesc>(dynamicInfo_.anchorInfo_ + irInputNum);
    compileDesc_ = dynamicInfo_.compileDesc_;
}

void KernelContextHolder::UpdateAttrDefOffset(size_t inoutNum, size_t attrNum)
{
    size_t attrOffset = sizeof(CompileTimeTensorDesc) * inoutNum;
    dynamicInfo_.attrDef_ = PtrCastTo<RuntimeAttrsDef>(PtrShift(dynamicInfo_.compileDesc_, attrOffset));
    dynamicInfo_.attrDef_->attr_num = attrNum;
    dynamicInfo_.attrDataStart_ = PtrCastTo<uint8_t>(dynamicInfo_.attrDef_ + 1) + sizeof(size_t) * attrNum;
    // Update public member pointers
    attrDef_ = dynamicInfo_.attrDef_;
    attrDataStart_ = dynamicInfo_.attrDataStart_;
#ifdef DEBUG
    OP_LOGD("Adjust attr offset. [%zu]. inout num %zu. attr num: %zu,  %zu",
            attrOffset, inoutNum, attrNum, PtrOffset(dynamicInfo_.computeNodeInfo_, dynamicInfo_.attrDef_));
#endif
}

aclnnStatus KernelContextHolder::UpdateInputArg(size_t idx, const aclTensor *tensor)
{
    if (tensor == nullptr) {
        // Caution: RT2.0 seems not support null op input in the middle or op args
        OP_LOGI("Update Input Arg Tensor is NULL: [%zu]", idx);
        dynamicInfo_.anchorInfo_[idx].instance_start_ = inputNum_;
        dynamicInfo_.anchorInfo_[idx].instantiation_num_ = 0;
        return ACLNN_SUCCESS;
    }

#ifdef DEBUG
    OP_LOGD("Update Input Arg Tensor: [%zu]. %s", idx, tensor->ToString().GetString());
    if (tensor->GetPlacement() == gert::kOnHost) {
        OP_LOGD("Update Input arg HOST aclTensor. Size: %zu", tensor->Size());
        for (auto i = 0; i < tensor->Size(); i++) {
            uint64_t *p = (static_cast<uint64_t *>(tensor->GetData()) + i);
            OP_LOGD("Update Input arg HOST aclTensor Data: %lu", *p);
        }
    }
#endif
    // Check and expand capacity if needed
    if (inputNum_ >= dynamicInfo_.maxOpArgNum_) {
        aclnnStatus ret = dynamicInfo_.ExpandOpArgCapacity(inputNum_ + 1);
        if (ret != ACLNN_SUCCESS) {
            OP_LOGE(ACLNN_ERR_INNER, "Too many input args, current %zu, max %zu", inputNum_, dynamicInfo_.maxOpArgNum_);
            return ACLNN_ERR_INNER;
        }
        // Update pointers after expansion
        opInArg_ = dynamicInfo_.opInArg_;
        compileDesc_ = dynamicInfo_.compileDesc_;
    }
    dynamicInfo_.anchorInfo_[idx].instance_start_ = inputNum_;
    dynamicInfo_.anchorInfo_[idx].instantiation_num_ = 1;
    dynamicInfo_.compileDesc_[inputNum_].data_type_ = tensor->GetDataType();
    dynamicInfo_.compileDesc_[inputNum_].storage_format_.SetOriginFormat(tensor->GetOriginalFormat());
    dynamicInfo_.compileDesc_[inputNum_].storage_format_.SetStorageFormat(tensor->GetStorageFormat());
    dynamicInfo_.opInArg_[inputNum_].data.pointer = tensor->GetTensor();
    inputNum_++;
    return ACLNN_SUCCESS;
}

aclnnStatus KernelContextHolder::UpdateInputArg(size_t idx, const aclTensorList *tensorList)
{
    if (tensorList == nullptr || tensorList->Size() == 0) {
        OP_LOGD("Update Input Arg Tensor List is Null Or Empty");
        dynamicInfo_.anchorInfo_[idx].instance_start_ = inputNum_;
        dynamicInfo_.anchorInfo_[idx].instantiation_num_ = 0;
        return ACLNN_SUCCESS;
    }
    size_t start = inputNum_;
    for (size_t i = 0; i < tensorList->Size(); i++) {
        if (UpdateInputArg(idx, (*tensorList)[i]) != ACLNN_SUCCESS) {
            return ACLNN_ERR_INNER;
        };
    }
    if (inputNum_ == start) {
        OP_LOGD("Update Input Arg Tensor List contains only NULL tensor");
    }
    dynamicInfo_.anchorInfo_[idx].instance_start_ = start;
    dynamicInfo_.anchorInfo_[idx].instantiation_num_ = inputNum_ - start;
    return ACLNN_SUCCESS;
}

aclnnStatus KernelContextHolder::UpdateInputArg(size_t idx, OpArg &arg)
{
    switch (arg.type) {
        case OpArgType::OPARG_ACLTENSOR:
            return UpdateInputArg(idx, reinterpret_cast<aclTensor *>(arg->pointer));
        case OpArgType::OPARG_ACLTENSOR_LIST:
            return UpdateInputArg(idx, reinterpret_cast<aclTensorList *>(arg->pointer));
        default:
            OP_LOGE(ACLNN_ERR_INNER, "invalid input arg type %d.", static_cast<int>(arg.type));
            return ACLNN_ERR_INNER;
    }
}

aclnnStatus KernelContextHolder::UpdateOutputArg(size_t idx, const aclTensor *tensor)
{
    if (tensor == nullptr) {
        OP_LOGI("Update Output Arg Tensor List is Null [%zu]", idx);
        return ACLNN_SUCCESS;
    }
    // Check and expand capacity if needed
    if (inputNum_ + outputNum_ >= dynamicInfo_.maxOpArgNum_) {
        aclnnStatus ret = dynamicInfo_.ExpandOpArgCapacity(inputNum_ + outputNum_ + 1);
        if (ret != ACLNN_SUCCESS) {
            OP_LOGE(ACLNN_ERR_INNER, "Too many input/output args, allow:%zu. input: %zu, output: %zu",
                    dynamicInfo_.maxOpArgNum_, inputNum_, outputNum_);
            return ACLNN_ERR_INNER;
        }
        // Update pointers after expansion
        opInArg_ = dynamicInfo_.opInArg_;
        compileDesc_ = dynamicInfo_.compileDesc_;
    }
#ifdef DEBUG
    OP_LOGD("Update Output Arg Tensor: [%zu]. %s", idx, tensor->ToString().GetString());
#endif
    dynamicInfo_.compileDesc_[inputNum_ + outputNum_].data_type_ = tensor->GetDataType();
    dynamicInfo_.compileDesc_[inputNum_ + outputNum_].storage_format_.SetOriginFormat(tensor->GetOriginalFormat());
    dynamicInfo_.compileDesc_[inputNum_ + outputNum_].storage_format_.SetStorageFormat(tensor->GetStorageFormat());
    dynamicInfo_.opInArg_[inputNum_ + outputNum_].data.pointer = tensor->GetTensor();
    outputNum_++;
    return ACLNN_SUCCESS;
}

aclnnStatus KernelContextHolder::UpdateOutputArg(size_t idx, const aclTensorList *tensorList)
{
    if (tensorList == nullptr || tensorList->Size() == 0) {
        OP_LOGD("Update Output Arg Tensor List is Null Or Empty");
        return ACLNN_SUCCESS;
    }
    for (size_t i = 0; i < tensorList->Size(); i++) {
        if (UpdateOutputArg(idx, (*tensorList)[i]) != ACLNN_SUCCESS) {
            return ACLNN_ERR_INNER;
        };
    }
    return ACLNN_SUCCESS;
}

aclnnStatus KernelContextHolder::UpdateOutputArg(size_t idx, OpArg &arg)
{
    switch (arg.type) {
        case OpArgType::OPARG_ACLTENSOR:
            return UpdateOutputArg(idx, reinterpret_cast<aclTensor *>(arg->pointer));
        case OpArgType::OPARG_ACLTENSOR_LIST:
            return UpdateOutputArg(idx, reinterpret_cast<aclTensorList *>(arg->pointer));
        default:
            OP_LOGE(ACLNN_ERR_INNER, "invalid output arg type %d.", static_cast<int>(arg.type));
            return ACLNN_ERR_INNER;
    }
}

void KernelContextHolder::UpdateOutputArgIr(size_t idx, const aclTensor *tensor, size_t &seq) const
{
    if (tensor == nullptr) {
        // Caution: RT2.0 seems not support null op input in the middle or op args
        OP_LOGD("Update Input Arg Tensor is NULL: [%zu]", idx);
        dynamicInfo_.outputAnchorInfo_[idx].instance_start_ = seq;
        dynamicInfo_.outputAnchorInfo_[idx].instantiation_num_ = 0;
        return;
    }
    dynamicInfo_.outputAnchorInfo_[idx].instance_start_ = seq++;
    dynamicInfo_.outputAnchorInfo_[idx].instantiation_num_ = 1;
}

void KernelContextHolder::UpdateOutputArgIr(size_t idx, const aclTensorList *tensorList, size_t &seq) const
{
    if (tensorList == nullptr || tensorList->Size() == 0) {
        OP_LOGD("Update IR Output argList is Null Or Empty");
        dynamicInfo_.outputAnchorInfo_[idx].instance_start_ = seq;
        dynamicInfo_.outputAnchorInfo_[idx].instantiation_num_ = 0;
        return;
    }

    size_t start = seq;
    for (size_t i = 0; i < tensorList->Size(); i++) {
        UpdateOutputArgIr(idx, (*tensorList)[i], seq);
    }
    dynamicInfo_.outputAnchorInfo_[idx].instance_start_ = start;
    dynamicInfo_.outputAnchorInfo_[idx].instantiation_num_ = seq - start;
}

void KernelContextHolder::UpdateOutputArgIr(size_t idx, OpArg &arg, size_t &seq) const
{
    switch (arg.type) {
        case OpArgType::OPARG_ACLTENSOR:
            UpdateOutputArgIr(idx, reinterpret_cast<aclTensor *>(arg->pointer), seq);
            break;
        case OpArgType::OPARG_ACLTENSOR_LIST:
            UpdateOutputArgIr(idx, reinterpret_cast<aclTensorList *>(arg->pointer), seq);
            break;
        default:
            OP_LOGW("invalid output arg type %d.", static_cast<int>(arg.type));
            break;
    }
}

void KernelContextHolder::ResetComputeNodeInfo(const char *opType, size_t irInputNum, size_t irOutputNum)
{
    dynamicInfo_.computeNodeInfo_->node_type_ = opType;
    dynamicInfo_.computeNodeInfo_->node_name_ = opType;
    dynamicInfo_.computeNodeInfo_->ir_inputs_num_ = irInputNum;
    dynamicInfo_.computeNodeInfo_->attr_size_ = 0;
    dynamicInfo_.computeNodeInfo_->ir_outputs_num_ = irOutputNum;
    inputNum_ = 0;
    outputNum_ = 0;
    attrNum_ = 0;
    irInputNum_ = irInputNum;
    irOutputNum_ = irOutputNum;
}

void KernelContextHolder::FinalizeComputeNodeInfo(size_t attrNum)
{
    dynamicInfo_.computeNodeInfo_->inputs_num_ = inputNum_;
    dynamicInfo_.computeNodeInfo_->outputs_num_ = outputNum_;
    attrNum_ = attrNum;
    UpdateAttrDefOffset(inputNum_ + outputNum_, attrNum_);
}

KernelContextHolder::~KernelContextHolder()
{
    // DynamicComputeNodeInfo destructor handles cleanup
    // No need to explicitly free here
}

} // namespace op::internal
