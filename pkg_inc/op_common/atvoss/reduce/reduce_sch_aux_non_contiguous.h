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
 * \file reduce_sch_aux_non_contiguous.h
 * \brief Non-contiguous version of reduce schedule aux
 */

#ifndef _REDUCE_SCH_AUX_NON_CONTIGUOUS_H_
#define _REDUCE_SCH_AUX_NON_CONTIGUOUS_H_

#include "reduce_sch_aux.h"

namespace Ops {
namespace Base {
namespace ReduceOpTmpl
{

template <auto LoopInfo, class ReduceSch, bool IsStageOne, class OpDag = void>
class ReduceSchAuxNonContiguous : public ReduceSchAux<LoopInfo, ReduceSch, IsStageOne, OpDag>
{
public:
    using Parent = ReduceSchAux<LoopInfo, ReduceSch, IsStageOne, OpDag>;
    using typename Parent::ReduceOpBind;
    using typename Parent::ReduceOp;
    using typename Parent::Pattern;
    using typename Parent::InnerPattern;
    using typename Parent::DataType;
    using typename Parent::InDType;
    using typename Parent::PromoteDType;
    using typename Parent::OutDType;
    static constexpr int32_t Dim = Pattern::Dim;

    using Parent::sch_;
    using Parent::input_;
    using Parent::output_;
    using Parent::workspace_;
    using Parent::groupTiling_;
    using Parent::tiling_;
    using Parent::ubFactorA_;
    using Parent::ubFactorR_;
    using Parent::loopAAxisStep_;
    using Parent::loopRAxisStep_;
    using Parent::iterR_;
    using Parent::loopRStartIndex_;
    using Parent::loopREndIndex_;
    using Parent::loopAStartIndex_;
    using Parent::loopAEndIndex_;
    using Parent::bisectionPos_;
    using Parent::bisectionTail_;
    using Parent::cacheCount_;
    using Parent::isBlockAligned_;

    uint64_t loopAAxisSliceStep_ = 0;
    uint64_t sliceShapeFactorA_ = 0;
    uint64_t sliceNumFactorA_ = 0;
    uint64_t loopRAxisSliceStep_ = 0;
    uint64_t sliceShapeFactorR_ = 0;
    uint64_t sliceNumFactorR_ = 0;

    struct IterAddr {
        uint64_t start = 0;
        uint64_t stride = 1;
        uint64_t sliceStart = 0;
        uint64_t sliceStride = 1;
    } iterAddr_[Dim];

    __aicore__ inline ReduceSchAuxNonContiguous(ReduceSch* sch,
                                               GlobalTensor<uint8_t>* input,
                                               GlobalTensor<uint8_t>* output,
                                               GlobalTensor<uint8_t>* workspace,
                                               const ReduceOpTilingData* tiling) :
        Parent(sch, input, output, workspace, tiling)
    {
        // 特殊的非连续处理初始化
    }

    template <class... Args>
    __aicore__ inline void Process(Args... args)
    {
        Parent::SetLoopRange();
        Parent::SetIterRRange();

        if constexpr (LoopInfo->loopRCount == 0) {
            for (uint64_t i = Parent::loopAStartIndex_; i < Parent::loopAEndIndex_; i++) {
                Parent::CalculateIterA<LoopInfo->loopACount>(i);
                IterateInnerANonContiguous<0, LoopInfo->loopInnerACount>(i - Parent::loopAStartIndex_, args...);
            }
        } else {
            if (Parent::loopRStartIndex_ == Parent::loopREndIndex_) {
                return;
            }
            IterateInnerANonContiguous<0, LoopInfo->loopInnerACount>(0, args...);
        }
    }

private:
    template <int32_t LoopInnerAIdx, uint32_t LoopInnerACount, class... Args>
    __aicore__ inline void IterateInnerANonContiguous(uint64_t step, Args... args)
    {
        if constexpr (LoopInnerAIdx < LoopInnerACount) {
            constexpr auto axis = LoopInfo->loopInnerAAxis[LoopInnerAIdx];
            const uint64_t shape = tiling_->shape[axis];
            const uint64_t stride = tiling_->stride[axis];

            for (uint64_t i = 0; i < shape; i++) {
                this->iterAddr_[axis].start = i * stride;
                this->iterAddr_[axis].stride = 1;
                this->iterAddr_[axis].sliceStart = 0;
                this->iterAddr_[axis].sliceStride = 1;
                IterateInnerANonContiguous<LoopInnerAIdx + 1, LoopInnerACount>(step * shape + i, args...);
            }
        } else {
            ProcessNonContiguousTile(step, args...);
        }
    }

    template <class... Args>
    __aicore__ inline void ProcessNonContiguousTile(uint64_t step, Args... args)
    {
        ProcessNonContiguousData(step, args...);
    }

    template <class... Args>
    __aicore__ inline void ProcessNonContiguousData(uint64_t step, Args... args)
    {
        Parent::ProcessTile(step, args...);
        HandleNonContiguousPostProcessing();
    }

    __aicore__ inline void HandleNonContiguousPostProcessing()
    {

    }
};

}  // namespace ReduceOpTmpl
} // namespace Base
} // namespace Ops

#endif