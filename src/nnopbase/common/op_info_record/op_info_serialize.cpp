/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#include "op_info_serialize.h"
#include "dump/adump_pub.h"
#include "mmpa/mmpa_api.h"
#include <set>
#include <mutex>
#include <fstream>
#include "opdev/op_log.h"
#include "opdev/op_errno.h"

#include "tiling_context_to_json.h"
#include "ini_parse.h"
#include <stdlib.h>
#include <string.h>
#include <vector>

namespace aclnnOpInfoRecord {
enum class OpInfoType {
    OP_INFO = 0,
    OP_INFO_FOR_DEBUG,
    OP_INFO_FOR_OPCOMPILE
};

namespace {
int g_opTypeBlackListEnvInit = 0;
std::mutex g_opInfoStatisticsLck;
std::set<nlohmann::json> g_opInfoStatistics;
std::set<nlohmann::json> g_opInfoStatisticsDebug;
std::set<nlohmann::json> g_opInfoStatisticsOpcompile;
constexpr char FILE_TYPE_SPLIT_CHAR = '.';

std::set<std::string> g_opTypeWhiteList = {
    "FlashAttentionScore",
    "FlashAttentionScoreGrad",
    "MatMulV2",
    "MatMul",
    "BatchMatMulV2",
    "BatchMatMul",
    "Transpose",
    "TransData",
    "GeluGrad",
    "Gelu",
    "FastGelu",
    "FastGeluGrad",
    "SoftmaxV2",
    "SoftmxGrad",
    "LayerNorm",
    "LayerNormXBackpropV2",
    "LayerNormXBackpropV3",
    "LayerNormBetaGammaBackpropV2",
    "LayerNormV3",
    "Renorm",
};

std::set<std::string> g_opTypeBlackList = {
    "ReduceSum",
    "ReduceMin",
    "ReduceMax",
    "ArgMinWithValue",
    "FusedInferAttentionScore",
    "MoeDistributeCombine",
    "MoeDistributeCombineV2",
    "MoeDistributeDispatch",
    "MoeDistributeDispatchV2",
    "GatherV2",
    "GatherV3",
    "ArgMaxWithValue",
    "Range"
};

constexpr int JSON_INDENT = 2;

void OpTypeGetOpList(char *env, std::set<std::string> &list)
{
    if (!env) {
        return;
    }
    char *next = env;
    char *cur = env;
    do {
        char buf[256] = {0};
        next = strstr(cur, ":");
        if (next) {
            strncpy(buf, cur, next - cur);
            cur = next + 1;
        } else {
            strcpy(buf, cur);
        }
        std::string op(buf);
        list.emplace(op);
    } while(next);
}

void OpTypeBlackListEnvInit(void)
{
    if (g_opTypeBlackListEnvInit) {
        return;
    }
    char *addBlack = getenv("SC_BLOCK_OP");
    char *delBlack = getenv("SC_ALLOW_OP");
    std::set<std::string> addList;
    std::set<std::string> delList;
    OpTypeGetOpList(addBlack, addList);
    OpTypeGetOpList(delBlack, delList);
    for (auto op : addList) {
        OP_LOGW("Add Block op : %s!", op.c_str());
        g_opTypeBlackList.emplace(op);
    }
    for (auto op : delList) {
        OP_LOGW("Add allow op : %s!", op.c_str());
        g_opTypeBlackList.erase(op);
    }
    for (auto op : g_opTypeBlackList) {
        OP_LOGW("Final Block op : %s", op.c_str());
    }
    g_opTypeBlackListEnvInit = 1;
}

int32_t ReadJsonInfo(const std::string &binaryInfoPath, nlohmann::json &binaryInfoConfig)
{
    char opInfoPath[MMPA_MAX_PATH] = {0};
    const int32_t ret = mmRealPath(binaryInfoPath.c_str(), opInfoPath, MMPA_MAX_PATH);
    if (ret != EN_OK) {
        OP_LOGW("Get jsonfile path for %s failed.", binaryInfoPath.c_str());
        return ACLNN_ERR_INNER_LOAD_JSON_FAILED;
    }
    OP_LOGI("Get jsonfile path: %s", opInfoPath);
    std::ifstream ifs(opInfoPath);
    if (!ifs.is_open()) { return ACLNN_ERR_INNER_LOAD_JSON_FAILED; }
    try {
        ifs >> binaryInfoConfig;
        ifs.close();
    } catch (const nlohmann::json::exception &e) {
        OP_LOGE(ACLNN_ERR_INNER_LOAD_JSON_FAILED, "Read jsonfile [%s] failed, reason %s.", opInfoPath, e.what());
        ifs.close();
        return ACLNN_ERR_INNER_LOAD_JSON_FAILED;
    }
    OP_LOGI("Read jsonfile [%s] successfully.", opInfoPath);
    return 0;
}


std::string GetFirstShapeStr(const nlohmann::json &j)
{
    if (j.is_null()) {
        return "";
    }
    nlohmann::json tmpJ = j;
    if (j.is_array()) {
        if (j.size() < 1) {
            return "";
        }
        if (j[0].is_null()) {
            return "";
        }
        tmpJ = j[0];
    }
    OP_LOGD("[%s] try to get first shape str!", j.dump().c_str());
    std::string str = tmpJ["dtype"].get<std::string>() + "_" + tmpJ["format"].get<std::string>() + "_";
    for (size_t idx = 0UL; idx < tmpJ["shape"].size(); idx++) {
        str += std::to_string(tmpJ["shape"][idx].get<int64_t>()) + "_";
    }
    return str;
}

int32_t DumpJsonToFile(const nlohmann::json &opJson, const OpInfoType type)
{
    static uint32_t cnt = 0;
    static uint32_t cntDebug = 0;
    static uint32_t cntOpcompile = 0;
    if (opJson.is_null()) {
        return 0;
    }
    // input 首节点为dynamic需要处理
    if (!opJson["inputs"].is_array()) {
        OP_LOGE(ACLNN_ERR_INNER,
            "DumpJsonToFile cannot record node[%s] because the input quantity is null!",
            opJson["op_type"].get<std::string>().c_str());
        return 0;
    }
    std::string fileName = opJson["op_type"].get<std::string>() + "_";
    if (opJson["inputs"].size() >= 1) {
        fileName += GetFirstShapeStr(opJson["inputs"][0]);
    }
    if (type == OpInfoType::OP_INFO) {
        fileName += std::to_string(cnt++) + ".json";
        fileName = std::to_string(getpid()) + "/" + fileName;
    } else if (type == OpInfoType::OP_INFO_FOR_DEBUG) {
        fileName += std::to_string(cntDebug++) + ".json";
        fileName = std::to_string(getpid()) + "_debug/" + fileName;
    } else {
        fileName += std::to_string(cntOpcompile++) + ".json";
        fileName = std::to_string(getpid()) + "_opcompile/" + fileName;
    }
    OP_LOGI("DumpJsonToFile start to record json[%s]!", fileName.c_str());
    std::string jStr = opJson.dump(JSON_INDENT);
    if (Adx::AdumpSaveToFile(jStr.c_str(), jStr.size(), fileName.c_str(), Adx::SaveType::OVERWRITE) != 0) {
        OP_LOGE(ACLNN_ERR_INNER, "DumpJsonToFile dump node[%s] json file failed!", opJson["node_name"].get<std::string>().c_str());
        return -1;
    }

    OP_LOGI("DumpJsonToFile json[%s] success!", fileName.c_str());
    return 0;
}

int32_t DumpJson(const std::set<nlohmann::json> &gOpInfoStatistics, const OpInfoType type)
{
    int32_t ret = 0;
    int32_t tmpRes = 0;
    for (const auto &item : gOpInfoStatistics) {
        try {
            tmpRes = DumpJsonToFile(item, type);
        } catch (nlohmann::json::exception &e) {
            ret = -1;
        }
        if (ret == 0 && tmpRes == -1) {
            ret = -1;
        }
    }
    return ret;
}

void AddJsonToOpInfoCompile(const nlohmann::json &opJson)
{
    if (g_opTypeBlackList.find(opJson["op_type"]) == g_opTypeBlackList.cend()) {
        g_opInfoStatisticsOpcompile.emplace(opJson);
    } else {
        OP_LOGD("TilingContextToJson node type[%s] is in black list!",
            opJson["op_type"].get<std::string>().c_str());
    }
}

void AddJsonToOpInfo(const nlohmann::json &opJson)
{
    OpTypeBlackListEnvInit();
    if (g_opTypeWhiteList.find(opJson["op_type"]) == g_opTypeWhiteList.cend()) {
        OP_LOGD("TilingContextToJson node type[%s] not in white list!",
            opJson["op_type"].get<std::string>().c_str());
    } else {
        g_opInfoStatistics.emplace(opJson);
    }
}

void AddJsonToOpInfoDebug(const nlohmann::json &opJson)
{
    g_opInfoStatisticsDebug.emplace(opJson);
}

}  // namespace

int32_t OpInfoDump(void)
{
    int32_t ret = 0;
    std::lock_guard<std::mutex> lck(g_opInfoStatisticsLck);
    OP_LOGI("Op info record start to dump %zu json!", g_opInfoStatistics.size());
    ret = DumpJson(g_opInfoStatistics, OpInfoType::OP_INFO);
    g_opInfoStatistics.clear();
    OP_LOGI("Op info record start to dump %zu op compile json!", g_opInfoStatisticsOpcompile.size());
    ret = DumpJson(g_opInfoStatisticsOpcompile, OpInfoType::OP_INFO_FOR_OPCOMPILE);
    g_opInfoStatisticsOpcompile.clear();
    OP_LOGI("Op info record start to dump %zu debug json!", g_opInfoStatisticsDebug.size());
    ret = DumpJson(g_opInfoStatisticsDebug, OpInfoType::OP_INFO_FOR_DEBUG);
    g_opInfoStatisticsDebug.clear();
    return ret;
}

/*
 * @brief: Extract Op Info from TilingContext and complete serialization.
 * @param [in] ctx: TilingContext
 * @return int32_t: 0 == SUCCESS, others is FAILED
 */
int32_t OpInfoSerialize(const gert::TilingContext *ctx, const aclnnOpInfoRecord::OpCompilerOption &opt,
    const aclnnOpInfoRecord::OpKernelInfo *kernelInfo)
{
    if (ctx == nullptr) {
        OP_LOGE(ACLNN_ERR_INNER, "OpInfoSerialize ctx is nullptr!");
        return -1;
    }
    IniParse iniInstance;
    std::map<std::string, std::string> iniConfigMap;
    if (iniInstance.GetIniParams(iniConfigMap) != 0) {
        OP_LOGE(ACLNN_ERR_INNER, "Get ini config map error.");
        return -1;
    }
    try {
        nlohmann::json builtInJsonConfig;
        const auto pos = kernelInfo->bin_info.rfind(FILE_TYPE_SPLIT_CHAR);
        if (pos == std::string::npos) {
            OP_LOGE(ACLNN_ERR_INNER, "Bin info is not a complete file path.");
            return -1;
        }
        std::string builtInJsonPath = kernelInfo->bin_info.substr(0, pos) + ".json";
        if (ReadJsonInfo(builtInJsonPath, builtInJsonConfig) != 0) {
            OP_LOGE(ACLNN_ERR_INNER, "Read json Info: %s failed.", builtInJsonPath.c_str());
            return -1;
        }
        if (!builtInJsonConfig.contains("supportInfo")) {
            OP_LOGE(ACLNN_ERR_INNER, "Json %s does not contains supportInfo keyword.", builtInJsonPath.c_str());
            return -1;
        }
        nlohmann::json jsonDebug = TilingContextToJson(ctx, iniConfigMap, builtInJsonConfig["supportInfo"]);
        if (jsonDebug.is_null()) {
            return 0;
        }
        jsonDebug["impl_mode"] = opt.impl_mode;
        jsonDebug["deterministic"] = opt.deterministic ? "true" : "false";
        std::lock_guard<std::mutex> lck(g_opInfoStatisticsLck);
        AddJsonToOpInfoCompile(jsonDebug); // dump json for compile, not needed "bin_type" and "bin_info"
        if (kernelInfo != nullptr) {
            jsonDebug["bin_type"] = kernelInfo->bin_type;
            jsonDebug["bin_info"] = kernelInfo->bin_info;
        }
        AddJsonToOpInfo(jsonDebug);
        AddJsonToOpInfoDebug(jsonDebug);
    } catch (nlohmann::json::exception &e) {
        OP_LOGE(ACLNN_ERR_INNER, "OpInfoSerialize json exception:%s!", e.what());
        return -1;
    }
    return 0;
}
}  // namespace aclnnOpInfoRecord
