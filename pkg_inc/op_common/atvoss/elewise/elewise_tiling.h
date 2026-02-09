/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

/*!
 * \file elewise_tiling.h
 * \brief atvoss elewise template tiling
 */

#ifndef OP_COMMON_ATVOSS_ELEWISE_ELEWISE_TILING_H
#define OP_COMMON_ATVOSS_ELEWISE_ELEWISE_TILING_H

#include "elewise_base_struct.h"
#include "exe_graph/runtime/tiling_context.h"
#include "op_common/log/log.h"
#include "tiling/platform/platform_ascendc.h"

namespace Ops {
namespace Base {

using namespace optiling;

static constexpr uint64_t OP_KEY_OFFSET = 100000000000000;
static constexpr int64_t BITS_NUM = 8;
static constexpr int64_t DEFAULT_SCHEMODE = 1;
static constexpr int64_t REPEAT_BYTES = 256;
static constexpr uint64_t COMPUTE_KEY_OFFSET = 1000000;
static constexpr uint64_t COMPUTE_KEY = 0;
static constexpr uint64_t SCHEDULE_KEY = 100;
static constexpr int64_t MIN_TILING_BITS_SIZE_PER_CORE = 32768; // 4KB
static constexpr int64_t CACHE_LINE_BYTE_LENGTH = 512;

enum class BITS_SIZE
{
    BITS1_SIZE = 1,
    BITS8_SIZE = 8,
    BITS16_SIZE = 16,
    BITS32_SIZE = 32,
    BITS64_SIZE = 64
};

struct ComputeParams {
    int64_t maxDtypeBits;
    int64_t minDtypeBits;
    std::vector<int64_t> extraSize;
    std::vector<int64_t> bufferDivisor;
};

struct ElewiseTilingParams {
    int64_t coreNum;
    gert::Shape shape;
    int64_t ubSize;
    std::map<uint64_t, ComputeParams> computeMap;
};

struct ElewiseCompileInfo {
    uint64_t coreNum = 0;
    uint64_t ubSize = 0;
};

struct ElewiseTilingData {
    uint64_t innerKey;
    int64_t dim0;
    int64_t ubFormer;
    int64_t blockFormer;
    int64_t blockNum;
    int64_t coreNum;
    int64_t ubLoopOfFormerBlock;
    int64_t ubLoopOfTailBlock;
    int64_t ubTailOfFormerBlock;
    int64_t ubTailOfTailBlock;
    int64_t elemNum;
};

static uint64_t GetComputeKey()
{
    return COMPUTE_KEY;
}

static uint64_t GetScheduleKey()
{
    return SCHEDULE_KEY;
}

static int64_t GetMaxElemNum(int64_t ubSize, const ComputeParams& computeParams)
{
    int64_t minDtypeBits = computeParams.minDtypeBits;
    int64_t extraSize = computeParams.extraSize[0];
    int64_t bufferDivisor = computeParams.bufferDivisor[0];
    int64_t maxElemNums = (ubSize - extraSize) * BITS_NUM / bufferDivisor;
    int64_t alignFactor = REPEAT_BYTES * BITS_NUM / minDtypeBits;
    int64_t maxElemNumAlign = maxElemNums / alignFactor * alignFactor;
    return maxElemNumAlign;
}

static ge::graphStatus ElewiseTiling(
    const ElewiseTilingParams& elewiseTilingParams, ElewiseTilingData& elewiseTilingData)
{
    OP_LOGD("ElewiseTiling", "Enter ElewiseTiling.");
    int64_t dim0 = 1;
    for (uint64_t i = 0; i < elewiseTilingParams.shape.GetDimNum(); i++) {
        OP_CHECK_IF(
            elewiseTilingParams.shape.GetDim(i) == 0, OP_LOGE("ElewiseTiling", "elewiseTiling dim can not be 0"),
            return ge::GRAPH_FAILED);
        dim0 = dim0 * elewiseTilingParams.shape.GetDim(i);
    }

    uint64_t computeKey = GetComputeKey();

    auto iter = elewiseTilingParams.computeMap.find(computeKey);
    ComputeParams computeParams;
    if (iter != elewiseTilingParams.computeMap.end()) {
        computeParams = iter->second;
    } else {
        OP_LOGE("ElewiseTiling", "can not find computeKey");
        return ge::GRAPH_FAILED;
    }

    OP_CHECK_IF(
        elewiseTilingParams.coreNum == 0, OP_LOGE("ElewiseTiling", "coreNum can not be 0"), return ge::GRAPH_FAILED);

    OP_CHECK_IF(
        elewiseTilingParams.ubSize < computeParams.extraSize[0],
        OP_LOGE("ElewiseTiling", "ubSize is smaller than extra size"), return ge::GRAPH_FAILED);

    int64_t coreNum =
        (dim0 * computeParams.minDtypeBits + MIN_TILING_BITS_SIZE_PER_CORE - 1) / MIN_TILING_BITS_SIZE_PER_CORE;
    if (coreNum > elewiseTilingParams.coreNum) {
        coreNum = elewiseTilingParams.coreNum;
    }
    int64_t blockFormer =
        ((dim0 + coreNum - 1) / coreNum + CACHE_LINE_BYTE_LENGTH - 1) / CACHE_LINE_BYTE_LENGTH * CACHE_LINE_BYTE_LENGTH;
    int64_t blockNum = (dim0 + blockFormer - 1) / blockFormer;
    int64_t blockTail = dim0 - (blockNum - 1) * blockFormer;

    int64_t maxElemNum = GetMaxElemNum(elewiseTilingParams.ubSize, computeParams);
    int64_t ubFormer = maxElemNum;
    OP_CHECK_IF(ubFormer == 0, OP_LOGE("ElewiseTiling", "ubFormer can not be 0"), return ge::GRAPH_FAILED);
    int64_t ubLoopOfFormerBlock = (blockFormer + ubFormer - 1) / ubFormer;
    int64_t ubLoopOfTailBlock = (blockTail + ubFormer - 1) / ubFormer;
    int64_t ubTailOfFormerBlock = blockFormer - (ubLoopOfFormerBlock - 1) * ubFormer;
    int64_t ubTailOfTailBlock = blockTail - (ubLoopOfTailBlock - 1) * ubFormer;

    uint64_t scheduleKey = GetScheduleKey();

    elewiseTilingData.innerKey = computeKey * COMPUTE_KEY_OFFSET + scheduleKey;
    elewiseTilingData.dim0 = dim0;
    elewiseTilingData.blockFormer = blockFormer;
    elewiseTilingData.blockNum = blockNum;
    elewiseTilingData.ubFormer = ubFormer;
    elewiseTilingData.ubLoopOfFormerBlock = ubLoopOfFormerBlock;
    elewiseTilingData.ubLoopOfTailBlock = ubLoopOfTailBlock;
    elewiseTilingData.ubTailOfFormerBlock = ubTailOfFormerBlock;
    elewiseTilingData.ubTailOfTailBlock = ubTailOfTailBlock;
    elewiseTilingData.elemNum = maxElemNum;
    elewiseTilingData.coreNum = coreNum;
    return ge::GRAPH_SUCCESS;
}

static bool IsSameElewiseShape(const gert::Shape& shape1, const gert::Shape& shape2)
{
    if (shape1.IsScalar() || shape2.IsScalar() || shape1.GetShapeSize() == 1 || shape2.GetShapeSize() == 1) {
        return true;
    }

    if (shape1.GetDimNum() != shape2.GetDimNum()) {
        OP_LOGE(
            "ElewiseTiling", "elewise shape dim num is not equal, shape1 is %zu, shape2 is %zu", shape1.GetDimNum(),
            shape2.GetDimNum());
        return false;
    }

    for (size_t i = 0; i < shape1.GetDimNum(); i++) {
        if (shape1.GetDim(i) != shape2.GetDim(i)) {
            OP_LOGE(
                "ElewiseTiling", "elewise shape dim %zu not equal, shape1 is %ld, shape2 is %ld", i, shape1.GetDim(i),
                shape2.GetDim(i));
            return false;
        }
    }

    return true;
}

class ElewiseBaseTiling
{
public:
    explicit ElewiseBaseTiling(gert::TilingContext* context) : context_(context)
    {}

    template <typename OpDag, bool CheckShape = true>
    ge::graphStatus DoTiling(EleBaseTilingData& eleTilingDataV2, int64_t extraSize = 0, int64_t extraBufferNum = 0)
    {
        ElewiseTilingData elewiseTilingData;
        auto status = DoTiling<OpDag, CheckShape>(elewiseTilingData, extraSize, extraBufferNum);
        if (status != ge::GRAPH_SUCCESS) {
            OP_LOGE(context_, "Do elewise tiling failed.");
            return ge::GRAPH_FAILED;
        }
        AdaptEleBaseTilingData(elewiseTilingData, eleTilingDataV2);
        return ge::GRAPH_SUCCESS;
    }

    template <typename OpDag, bool CheckShape>
    ge::graphStatus DoTiling(ElewiseTilingData& elewiseTilingData, int64_t extraSize = 0, int64_t extraBufferNum = 0)
    {
        auto status = GetPlatformInfo();
        if (status != ge::GRAPH_SUCCESS) {
            OP_LOGE(context_, "Get platform info failed.");
            return ge::GRAPH_FAILED;
        }
        status = GetShapeInfo<CheckShape>();
        if (status != ge::GRAPH_SUCCESS) {
            OP_LOGE(context_, "Get shape info faild.");
            return ge::GRAPH_FAILED;
        }
        ComputeParams params;
        params.maxDtypeBits = OpDag::MaxDtypeBytes * BITS_NUM;
        params.minDtypeBits = OpDag::MinDtypeBytes * BITS_NUM;
        params.extraSize = {extraSize};
        params.bufferDivisor = {(OpDag::BufferNum + extraBufferNum) * params.maxDtypeBits};

        ElewiseTilingParams elewiseTilingParams;
        elewiseTilingParams.shape = shape;
        elewiseTilingParams.coreNum = coreNum;
        elewiseTilingParams.ubSize = ubSize;
        elewiseTilingParams.computeMap = {{0, params}};
        status = ElewiseTiling(elewiseTilingParams, elewiseTilingData);
        if (status != ge::GRAPH_SUCCESS) {
            OP_LOGE(context_, "Do elewise tiling failed.");
            return ge::GRAPH_FAILED;
        }
        return ge::GRAPH_SUCCESS;
    }

    template <typename OpDag, bool CheckShape = true>
    ge::graphStatus DoTiling(EleBaseTilingData16B& eleTilingData16B, int64_t extraSize = 0, int64_t extraBufferNum = 0)
    {
        ElewiseTilingData elewiseTilingData;
        auto status = DoTiling<OpDag, CheckShape>(elewiseTilingData, extraSize, extraBufferNum);
        if (status != ge::GRAPH_SUCCESS) {
            OP_LOGE(context_, "Do elewise tiling failed.");
            return ge::GRAPH_FAILED;
        }
        AdaptEleBaseTilingData16B(elewiseTilingData, eleTilingData16B);
        return ge::GRAPH_SUCCESS;
    }

    template <typename OpDag, bool CheckShape = true>
    ge::graphStatus DoTiling24B(int64_t extraSize = 0, int64_t extraBufferNum = 0)
    {
        ElewiseTilingData elewiseTilingData;
        auto status = DoTiling<OpDag, CheckShape>(elewiseTilingData, extraSize, extraBufferNum);
        if (status != ge::GRAPH_SUCCESS) {
            OP_LOGE(context_, "Do elewise tiling failed.");
            return ge::GRAPH_FAILED;
        }
        return AdaptEleBaseTilingData24B(elewiseTilingData);
    }

    template <typename OpDag, bool CheckShape = true>
    ge::graphStatus DoTiling32B(int64_t extraSize = 0, int64_t extraBufferNum = 0)
    {
        ElewiseTilingData elewiseTilingData;
        auto status = DoTiling<OpDag, CheckShape>(elewiseTilingData, extraSize, extraBufferNum);
        if (status != ge::GRAPH_SUCCESS) {
            OP_LOGE(context_, "Do elewise tiling failed.");
            return ge::GRAPH_FAILED;
        }
        return AdaptEleBaseTilingData32B(elewiseTilingData);
    }

    // 4bits
    template <typename OpDag, bool CheckShape = true>
    ge::graphStatus DoTiling4Bits(EleBaseTilingData& eleTilingData, int64_t extraSize = 0, int64_t extraBufferNum = 0)
    {
        ElewiseTilingData elewiseTilingData;
        auto status = DoTiling4Bits<OpDag, CheckShape>(elewiseTilingData, extraSize, extraBufferNum);
        if (status != ge::GRAPH_SUCCESS) {
            OP_LOGE(context_, "Do elewise tiling failed.");
            return ge::GRAPH_FAILED;
        }
        AdaptEleBaseTilingData(elewiseTilingData, eleTilingData);
        return ge::GRAPH_SUCCESS;
    }

    template <typename OpDag, bool CheckShape>
    ge::graphStatus DoTiling4Bits(
        ElewiseTilingData& elewiseTilingData, int64_t extraSize = 0, int64_t extraBufferNum = 0)
    {
        auto status = GetPlatformInfo();
        if (status != ge::GRAPH_SUCCESS) {
            OP_LOGE(context_, "Get platform info failed.");
            return ge::GRAPH_FAILED;
        }
        status = GetShapeInfo<CheckShape>();
        if (status != ge::GRAPH_SUCCESS) {
            OP_LOGE(context_, "Get shape info faild.");
            return ge::GRAPH_FAILED;
        }
        ComputeParams params;
        params.maxDtypeBits = OpDag::MaxDtypeBytes * BITS_NUM;
        params.minDtypeBits = OpDag::MinDtypeBytes * BITS_NUM;
        params.extraSize = {extraSize};
        params.bufferDivisor = {(OpDag::BufferNum + extraBufferNum) * params.maxDtypeBits};

        // 合轴
        int64_t dim0 = 1;
        for (uint64_t i = 0; i < shape.GetDimNum(); i++) {
            OP_CHECK_IF(
                shape.GetDim(i) == 0, OP_LOGE("ElewiseBaseTiling::DoTiling4Bits", "elewiseTiling dim can not be 0"),
                return ge::GRAPH_FAILED);
            dim0 = dim0 * shape.GetDim(i);
        }
        // 两个fp4类型数据当做 一个int8类型数据看待，向上取整
        dim0 = (dim0 + 1) / 2;

        ElewiseTilingParams elewiseTilingParams;
        elewiseTilingParams.shape = gert::Shape({dim0});
        elewiseTilingParams.coreNum = coreNum;
        elewiseTilingParams.ubSize = ubSize;
        elewiseTilingParams.computeMap = {{0, params}};
        status = ElewiseTiling(elewiseTilingParams, elewiseTilingData);
        if (status != ge::GRAPH_SUCCESS) {
            OP_LOGE(context_, "Do elewise tiling failed.");
            return ge::GRAPH_FAILED;
        }
        return ge::GRAPH_SUCCESS;
    }

    template <typename T>
    void SetScalar(T value)
    {
        if (Ele24BTilingData != nullptr) {
            *reinterpret_cast<T*>(&Ele24BTilingData->scalarData[offset]) = value;
        } else if (Ele32BTilingData != nullptr) {
            *reinterpret_cast<T*>(&Ele32BTilingData->scalarData[offset]) = value;
        } else {
            *reinterpret_cast<T*>(&scalarData[offset]) = value;
        }
        offset += sizeof(T);
    }

    int64_t GetBlockDim()
    {
        return numBlocks;
    }
    int64_t GetNumBlocks();

private:
    int64_t GetScheMode()
    {
        return DEFAULT_SCHEMODE;
    }

    ge::graphStatus GetPlatformInfo()
    {
        auto platformInfo = context_->GetPlatformInfo();
        OP_CHECK_NULL_WITH_CONTEXT(context_, platformInfo);
        auto ascendcPlatform = platform_ascendc::PlatformAscendC(platformInfo);
        coreNum = ascendcPlatform.GetCoreNumAiv();
        uint64_t ubSizePlatForm = 0;
        ascendcPlatform.GetCoreMemSize(platform_ascendc::CoreMemType::UB, ubSizePlatForm);
        ubSize = ubSizePlatForm;

        return ge::GRAPH_SUCCESS;
    }

    template <bool CheckShape = true>
    ge::graphStatus GetShapeInfo()
    {
        auto outputShape = context_->GetOutputShape(0);
        if (outputShape == nullptr) {
            OP_LOGW(context_, "will ignore output shape check");
            for (uint64_t i = 0; i < context_->GetComputeNodeInputNum(); i++) {
                auto inputShape = context_->GetInputShape(i);
                if (inputShape == nullptr) {
                    OP_LOGI(context_, "Input[%lu] is nullptr, will ignore set max elewise shape.", i);
                    continue;
                }

                shape = inputShape->GetStorageShape();
                if (!(shape.IsScalar() || shape.GetShapeSize() == 1)) {
                    OP_LOGI(context_, "Input[%lu] is not scalar, will set max elewise shape", i);
                    break;
                }
            }
        } else {
            shape = outputShape->GetStorageShape();
        }
        if (!CheckShape) {
            return ge::GRAPH_SUCCESS;
        }
        for (uint64_t i = 0; i < context_->GetComputeNodeInputNum(); i++) {
            auto inputShape = context_->GetInputShape(i);
            OP_CHECK_NULL_WITH_CONTEXT(context_, inputShape);
            auto storageShape = inputShape->GetStorageShape();
            if (!IsSameElewiseShape(shape, storageShape)) {
                OP_LOGE(context_, "Input[%lu] shape is not equal with output shape", i);
                return ge::GRAPH_FAILED;
            }
        }
        return ge::GRAPH_SUCCESS;
    }

    void AdaptEleBaseTilingData(const ElewiseTilingData& elewiseTilingData, EleBaseTilingData& eleBaseTilingData)
    {
        eleBaseTilingData.scheMode = GetScheMode();
        eleBaseTilingData.dim0 = elewiseTilingData.dim0;
        eleBaseTilingData.blockFormer = elewiseTilingData.blockFormer;
        eleBaseTilingData.blockNum = elewiseTilingData.blockNum;
        eleBaseTilingData.ubFormer = elewiseTilingData.ubFormer;
        eleBaseTilingData.ubLoopOfFormerBlock = elewiseTilingData.ubLoopOfFormerBlock;
        eleBaseTilingData.ubLoopOfTailBlock = elewiseTilingData.ubLoopOfTailBlock;
        eleBaseTilingData.ubTailOfFormerBlock = elewiseTilingData.ubTailOfFormerBlock;
        eleBaseTilingData.ubTailOfTailBlock = elewiseTilingData.ubTailOfTailBlock;
        eleBaseTilingData.elemNum = elewiseTilingData.elemNum;
        eleBaseTilingData.coreNum = static_cast<int32_t>(elewiseTilingData.coreNum);
    }

    void AdaptEleBaseTilingData16B(
        const ElewiseTilingData& elewiseTilingData, EleBaseTilingData16B& eleBaseTilingData16B)
    {
        OP_LOGD("ElewiseTiling", "Enter AdaptEleBaseTilingData16B.");

        eleBaseTilingData16B.dim0 = elewiseTilingData.dim0;
        eleBaseTilingData16B.ubFormer = elewiseTilingData.ubFormer;
        eleBaseTilingData16B.coreNum = elewiseTilingData.coreNum;

        numBlocks = elewiseTilingData.blockNum;
    }

    ge::graphStatus AdaptEleBaseTilingData24B(const ElewiseTilingData& elewiseTilingData)
    {
        OP_LOGD("ElewiseTiling", "Enter AdaptEleBaseTilingData24B.");

        Ele24BTilingData = context_->GetTilingData<EleBaseTilingData24B>();
        OP_CHECK_IF(
            (Ele24BTilingData == nullptr),
            OP_LOGD(context_->GetNodeName(), "Get Ele24BTilingData from GE context failed"), return ge::GRAPH_FAILED);

        Ele24BTilingData->dim0 = elewiseTilingData.dim0;
        Ele24BTilingData->ubFormer = elewiseTilingData.ubFormer;
        Ele24BTilingData->coreNum = elewiseTilingData.coreNum;

        numBlocks = elewiseTilingData.blockNum;
        return ge::GRAPH_SUCCESS;
    }

    ge::graphStatus AdaptEleBaseTilingData32B(const ElewiseTilingData& elewiseTilingData)
    {
        OP_LOGD("ElewiseTiling", "Enter AdaptEleBaseTilingData32B.");

        Ele32BTilingData = context_->GetTilingData<EleBaseTilingData32B>();
        OP_CHECK_IF(
            (Ele32BTilingData == nullptr),
            OP_LOGD(context_->GetNodeName(), "Get Ele32BTilingData from GE context failed"), return ge::GRAPH_FAILED);

        Ele32BTilingData->dim0 = elewiseTilingData.dim0;
        Ele32BTilingData->ubFormer = elewiseTilingData.ubFormer;
        Ele32BTilingData->coreNum = elewiseTilingData.coreNum;

        numBlocks = elewiseTilingData.blockNum;
        return ge::GRAPH_SUCCESS;
    }
    EleBaseTilingData32B* Ele32BTilingData = nullptr;
    EleBaseTilingData24B* Ele24BTilingData = nullptr;
    char scalarData[ELEWISE_MAX_SCALAR_BYTES] = {0};
    gert::TilingContext* context_{nullptr};
    uint32_t offset = 0;
    int64_t numBlocks;
    uint64_t coreNum{0};
    uint64_t ubSize{0};
    gert::Shape shape;
};
} // namespace Base
} // namespace Ops
#endif // OP_COMMON_ATVOSS_ELEWISE_ELEWISE_TILING_H
