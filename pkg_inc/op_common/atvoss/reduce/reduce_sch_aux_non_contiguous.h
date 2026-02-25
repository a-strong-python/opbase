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
struct ReduceSchAuxNonContiguous : public ReduceSchAux<LoopInfo, ReduceSch, IsStageOne, OpDag>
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

    __aicore__ inline ReduceSchAuxNonContiguous(ReduceSch* sch, GlobalTensor<uint8_t>* input,
                                                GlobalTensor<uint8_t>* output, GlobalTensor<uint8_t>* workspace,
                                                const ReduceOpTilingData* tiling) :
                                                Parent(sch, input, output, workspace, tiling)
    {
        for (uint64_t i = 0; i < Dim; i++) {
            iterAddr_[i].stride = tiling_->sliceShape[i];
            iterAddr_[i].sliceStride = tiling_->sliceNum[i];
        }
    }

    __aicore__ inline void CalcAxisStep(
        uint64_t sliceNum, uint64_t sliceShape, uint64_t ubFactor, uint64_t& axisStep, uint64_t& axisSliceStep)
    {
        if (ubFactor <= sliceShape) { // ub切在sliceShape
            axisStep = Ops::Base::CeilDiv(sliceShape, ubFactor);
            axisSliceStep = 1;
        } else { // ub切在sliceNum
            axisStep = sliceShape;
            axisSliceStep = Ops::Base::CeilDiv(sliceNum, Ops::Base::CeilDiv(ubFactor, sliceShape));
        }
    }

    __aicore__ inline void ComputeIterAddress(int32_t axis, uint64_t step, uint64_t stepSize,
                                              uint64_t sliceShapeFactor, uint64_t sliceNumFactor)
    {
        auto curInSliceShape = step % stepSize;
        auto curInSliceNum = step / stepSize;
        this->iterAddr_[axis].start = curInSliceShape * sliceShapeFactor;
        this->iterAddr_[axis].sliceStart = curInSliceNum * sliceNumFactor;
        this->iterAddr_[axis].stride = tiling_->sliceShape[axis] - this->iterAddr_[axis].start;
        this->iterAddr_[axis].sliceStride = tiling_->shape[axis] / tiling_->sliceShape[axis] -
                                            this->iterAddr_[axis].sliceStart;
        if (likely(this->iterAddr_[axis].stride >= sliceShapeFactor)) {
            this->iterAddr_[axis].stride = sliceShapeFactor;
        }
        if (likely(this->iterAddr_[axis].sliceStride >= sliceNumFactor)) {
            this->iterAddr_[axis].sliceStride = sliceNumFactor;
        }
    }
 
    template<typename T>
    __aicore__ inline SliceFactors ComputeSliceFactors(T ubFactor, T sliceShape)
    {
        if (ubFactor <= sliceShape) {
            return {ubFactor, 1};
        } else {
            return {sliceShape, Ops::Base::CeilDiv(ubFactor, sliceShape)};
        }
    }

    __aicore__ inline void InitSliceFactors()
    {
        constexpr auto axisA = LoopInfo->loopAAxis[LoopInfo->loopACount - 1];
        auto factorsA = ComputeSliceFactors(ubFactorA_, tiling_->sliceShape[axisA]);
        sliceShapeFactorA_ = factorsA.sliceShapeFactor;
        sliceNumFactorA_ = factorsA.sliceNumFactor;

        if constexpr (LoopInfo->loopInnerRCount > 0) {
            constexpr auto axisR = LoopInfo->loopInnerRAxis[LoopInfo->loopInnerRCount - 1];
            auto factorsR = ComputeSliceFactors(ubFactorR_, tiling_->sliceShape[axisR]);
            sliceShapeFactorR_ = factorsR.sliceShapeFactor;
            sliceNumFactorR_ = factorsR.sliceNumFactor;
        } else {
            sliceShapeFactorR_ = ubFactorR_;
            sliceNumFactorR_ = 1;
        }
    }

    __aicore__ inline void SetLoopRange()
    {
        int32_t blockId = GetBlockIdx();
        if constexpr (IsBlockCutA<LoopInfo>()) {
            loopAStartIndex_ = blockId * tiling_->factorACntPerCore;
            loopAEndIndex_ = loopAStartIndex_ + tiling_->factorACntPerCore;
            if (unlikely(loopAEndIndex_ > tiling_->factorATotalCnt)) {
                loopAEndIndex_ = tiling_->factorATotalCnt;
            }
            constexpr int32_t aAxisIdx = LoopInfo->loopACount - 1;
            constexpr int32_t aAxis = LoopInfo->loopAAxis[aAxisIdx];
            CalcAxisStep(tiling_->sliceNum[aAxis], tiling_->sliceShape[aAxis], ubFactorA_,
                         loopAAxisStep_, loopAAxisSliceStep_);
            if constexpr (LoopInfo->loopInnerRCount > 0) {
                constexpr int32_t rAxisIdx = LoopInfo->loopInnerRCount - 1;
                constexpr int32_t rAxis = LoopInfo->loopInnerRAxis[rAxisIdx];
                CalcAxisStep(tiling_->sliceNum[rAxis], tiling_->sliceShape[rAxis], ubFactorR_,
                             loopRAxisStep_, loopRAxisSliceStep_);
            }
        } else {
            loopRStartIndex_ = blockId / tiling_->groupR * tiling_->factorRTotalCnt +
                               blockId % tiling_->groupR * tiling_->factorRCntPerCore;
            loopREndIndex_ = loopRStartIndex_ + tiling_->factorRCntPerCore;
            uint64_t maxRCnt = (blockId / tiling_->groupR + 1) * tiling_->factorRTotalCnt;
            uint64_t totalCnt = tiling_->factorATotalCnt * tiling_->factorRTotalCnt;
            maxRCnt = maxRCnt > totalCnt ? totalCnt : maxRCnt;
            if (unlikely(loopRStartIndex_ > maxRCnt)) {
                loopRStartIndex_ = maxRCnt;
            }
            if (unlikely(loopREndIndex_ > maxRCnt)) {
                loopREndIndex_ = maxRCnt;
            }
            constexpr int32_t rAxisIdx = LoopInfo->loopRCount - 1;
            constexpr int32_t rAxis = LoopInfo->loopRAxis[rAxisIdx];
            CalcAxisStep(tiling_->sliceNum[rAxis], tiling_->sliceShape[rAxis], ubFactorR_,
                         loopRAxisStep_, loopRAxisSliceStep_);
            if constexpr (LoopInfo->loopACount > 0) {
                constexpr int32_t aAxisIdx = LoopInfo->loopACount - 1;
                constexpr int32_t aAxis = LoopInfo->loopAAxis[aAxisIdx];
                CalcAxisStep(tiling_->sliceNum[aAxis], tiling_->sliceShape[aAxis], ubFactorA_,
                             loopAAxisStep_, loopAAxisSliceStep_);
            }
        }
        RUN_LOG(
            "loopAStartIndex:%ld, loopAEndIndex:%ld, loopAAxisStep:%ld, loopAAxisSliceStep:%ld, ubFactorA:%ld, "
            "loopRStartIndex:%ld, loopREndIndex:%ld, loopRAxisStep:%ld, loopRAxisSliceStep:%ld, ubFactorR:%ld\n",
            loopAStartIndex_, loopAEndIndex_, loopAAxisStep_, loopAAxisSliceStep_, ubFactorA_,
            loopRStartIndex_, loopREndIndex_, loopRAxisStep_, loopRAxisSliceStep_, ubFactorR_);
    }

    template <class... Args>
    __aicore__ inline void Process(Args... args)
    {   
        InitSliceFactors();
        SetLoopRange();
        Parent::SetIterRRange();

        if constexpr (LoopInfo->loopRCount == 0) {
            for (uint64_t i = loopAStartIndex_; i < loopAEndIndex_; i++) {
                CalculateIterA<LoopInfo->loopACount>(i);
                Parent::IterateInnerA<0, LoopInfo->loopInnerACount>(i - loopAStartIndex_, args...);
            }
        } else {
            if (loopRStartIndex_ == loopREndIndex_) {
                return;
            }
            Parent::IterateInnerA<0, LoopInfo->loopInnerACount>(0, args...);
        }
    }

    template <int32_t LoopAIdx>
    __aicore__ inline void CalculateIterA(uint64_t step)
    {
        if constexpr (LoopAIdx != 0) {
            constexpr auto axis = LoopInfo->loopAAxis[LoopAIdx - 1];
            if constexpr (LoopAIdx == LoopInfo->loopACount) {
                ComputeIterAddress(axis, step, this->loopAAxisSliceStep_, sliceShapeFactorA_, sliceNumFactorA_);
                if constexpr (LoopAIdx > 0) {
                    CalculateIterA<LoopAIdx - 1>(step / this->loopAAxisStep_);
                }
            } else {
                this->iterAddr_[axis].start = step % tiling_->shape[axis];
                this->iterAddr_[axis].stride = 1;
                CalculateIterA<LoopAIdx - 1>(step / tiling_->shape[axis]);
            }
        }
    }
};

}  // namespace ReduceOpTmpl
} // namespace Base
} // namespace Ops

#endif