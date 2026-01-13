/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#include <set>
#include "aicpu_json_load_manager.h"
#include <fstream>
#include "ops_json_parse.h"
#include "mmpa/mmpa_api.h"
#include "opdev/op_log.h"
#include "opdev/aicpu/aicpu_uitls.h"
#include "opdev/op_errno.h"
#include "file_utils.h"

namespace op {
namespace internal {
namespace {
const std::string kAicpuOpsFileEnvPath =
    "/built-in/op_impl/aicpu/aicpu_kernel/config/aicpu_kernel.json";
const std::string kTfOpsFileEnvPath =
    "/built-in/op_impl/aicpu/tf_kernel/config/tf_kernel.json";
const std::string kAicpuCustJsonFilePath =
    "/op_impl/cpu/config/cust_aicpu_kernel.json";
const std::string kAicpuCustOpsFilePath =
    "/op_impl/cpu/aicpu_kernel/impl/";
constexpr size_t SOC_VERSION_LEN = 128U;
constexpr int kMaxFileSizeLimit = INT_MAX;
const std::string kSplitSeparator = ":";
const std::set<std::string> kCustomerWhiteList = {"cv", "math", "nn", "transformer"};
}

bool JsonLoadManger::hasAicpuLoadBin_[kMaxDeviceNum] = {false};
bool JsonLoadManger::hasTfLoadBin_[kMaxDeviceNum] = {false};
aclrtBinHandle JsonLoadManger::aicpuBinHandle_[kMaxDeviceNum] = {nullptr};
aclrtBinHandle JsonLoadManger::tfBinHandle_[kMaxDeviceNum] = {nullptr};
std::mutex JsonLoadManger::aicpuBinLoadMutex_[kMaxDeviceNum] = {std::mutex()};
std::mutex JsonLoadManger::tfBinLoadMutex_[kMaxDeviceNum] = {std::mutex()};
bool JsonLoadManger::isSupportNewLaunch_ = true;
std::string JsonLoadManger::socVersion_ = "";
std::mutex JsonLoadManger::getSocVersionMutex_ = std::mutex();
std::mutex JsonLoadManger::custMutex_ = std::mutex();
bool JsonLoadManger::hasAicpuCustLoadJson_ = false;
std::mutex JsonLoadManger::aicpuCustBinLoadMutex_[kMaxDeviceNum] = {std::mutex()};
std::mutex JsonLoadManger::bufferCacheMutex_ = std::mutex();
std::vector<std::pair<std::string, nlohmann::json>> JsonLoadManger::custOpJsonInfo_ = {};
std::map<std::string, OpFullInfo> JsonLoadManger::customOpsInfos_ = {};
std::map<std::string, std::string> JsonLoadManger::custRegisterInfos_ = {};
std::map<std::string, std::map<int32_t, JsonLoadManger::CustomBinManager>> JsonLoadManger::customBinhandleInfos_ = {};
std::map<std::string, std::shared_ptr<std::vector<char>>> JsonLoadManger::bufferCache_ = {};

JsonLoadManger::~JsonLoadManger() {
  for (int32_t deviceId = 0; deviceId < kMaxDeviceNum; deviceId++) {
    hasAicpuLoadBin_[deviceId] = false;
    aicpuBinHandle_[deviceId] = nullptr;
    hasTfLoadBin_[deviceId] = false;
    tfBinHandle_[deviceId] = nullptr;
  }
  isSupportNewLaunch_ = true;
  socVersion_ = "";
  hasAicpuCustLoadJson_ = false;
  customOpsInfos_.clear();
  custOpJsonInfo_.clear();
  custRegisterInfos_.clear();
  customBinhandleInfos_.clear();
  bufferCache_.clear();
  OP_LOGI("JsonLoadManager destroyed.");
}

aclnnStatus JsonLoadManger::LoadBinaryFromJson(const std::string &opsPath, aclrtBinHandle &binHandle, const bool isCust)
{
  std::string filePath = "";
  if (!isCust) {
    // 1. load binary
    const char* pathEnv = nullptr;
    MM_SYS_GET_ENV(MM_ENV_ASCEND_OPP_PATH, pathEnv);
    AICPU_ASSERT_NOTNULL_RETVAL(pathEnv);
    const std::string oppEnvPath = std::string(pathEnv);
    filePath = oppEnvPath + opsPath;
  } else {
    filePath = opsPath;
  }
  OP_LOGI("Get ops json or so path [%s] successfully.", filePath.c_str());
  auto loadBinOption = std::make_unique<aclrtBinaryLoadOption>();
  AICPU_ASSERT_NOTNULL_RETVAL(loadBinOption);
  loadBinOption->type = ACL_RT_BINARY_LOAD_OPT_CPU_KERNEL_MODE;
  loadBinOption->value.cpuKernelMode = isCust ? 2 : 0; // 0: only load json, 1: load json and so, 2: load data
  aclrtBinaryLoadOptions optionalCfg = {loadBinOption.get(), 1U};
  if (!isCust) {
    AICPU_ASSERT_RTOK_RETVAL(aclrtBinaryLoadFromFile(filePath.c_str(), &optionalCfg, &binHandle));
  } else {
    auto buffer = GetOrCreateBuffer(filePath);
    AICPU_ASSERT_NOTNULL_RETVAL(buffer);
    AICPU_ASSERT_RTOK_RETVAL(aclrtBinaryLoadFromData(buffer->data(), buffer->size(), &optionalCfg, &binHandle));
  }
  AICPU_ASSERT_NOTNULL_RETVAL(binHandle);
  return ACLNN_SUCCESS;
}

aclnnStatus JsonLoadManger::LoadAicpuBinaryFromJson(const int32_t deviceId)
{
  std::unique_lock<std::mutex> lk(aicpuBinLoadMutex_[deviceId]);
  if (hasAicpuLoadBin_[deviceId]) {
    OP_LOGI("Bin loaded from aicpu json successfully, no need to reload.");
    return ACLNN_SUCCESS;
  }

  AICPU_ASSERT_OK_RETVAL(LoadBinaryFromJson(kAicpuOpsFileEnvPath, aicpuBinHandle_[deviceId]));
  hasAicpuLoadBin_[deviceId] = true;
  OP_LOGI("Aicpu bin loaded from json successfully.");
  return ACLNN_SUCCESS;
}

aclnnStatus JsonLoadManger::LoadTfBinaryFromJson(const int32_t deviceId)
{
  std::unique_lock<std::mutex> lk(tfBinLoadMutex_[deviceId]);
  if (hasTfLoadBin_[deviceId]) {
    OP_LOGI("Bin loaded from tf json successfully, no need to reload.");
    return ACLNN_SUCCESS;
  }

  AICPU_ASSERT_OK_RETVAL(LoadBinaryFromJson(kTfOpsFileEnvPath, tfBinHandle_[deviceId]));
  hasTfLoadBin_[deviceId] = true;
  OP_LOGI("Tf bin loaded from json successfully.");
  return ACLNN_SUCCESS;
}

aclnnStatus JsonLoadManger::SetSupportedNewLaunchFlag()
{
  std::unique_lock<std::mutex> lk(getSocVersionMutex_);
  if (socVersion_ != "") {
    OP_LOGI("Get soc version %s successfully, no need to reload.", socVersion_.c_str());
    return ACLNN_SUCCESS;
  }

  const char* const socVersion = aclrtGetSocName();
  if (socVersion == nullptr) {
    OP_LOGE(ACLNN_ERR_RUNTIME_ERROR, "Get SoC version failed.");
    return ACLNN_ERR_RUNTIME_ERROR;
  }
  if ((strncmp(socVersion, "Ascend910_95", (sizeof("Ascend910_95") - 1UL)) == 0)
      || (strncmp(socVersion, "Ascend910_96", (sizeof("Ascend910_96") - 1UL)) == 0)) {
    isSupportNewLaunch_ = false;
  }
  socVersion_ = std::string(socVersion);
  OP_LOGI("Get soc version %s successfully.", socVersion_.c_str());
  return ACLNN_SUCCESS;
}

aclnnStatus JsonLoadManger::LoadAicpuCustBinaryFromJson(const std::string &opType, std::string &kernelSoPath,
                                                        const int32_t deviceId)
{
  std::unique_lock<std::mutex> lk(aicpuCustBinLoadMutex_[deviceId]);
  const std::string custRegisterPath = custRegisterInfos_[opType];
  size_t lastUnderscore = custRegisterPath.find_last_of('_');
  if (lastUnderscore != std::string::npos) {
    std::string suffix = custRegisterPath.substr(lastUnderscore + 1);
    kernelSoPath = custRegisterPath + kAicpuCustOpsFilePath + "lib" + suffix + "_aicpu_kernels.so";
    OP_LOGI("Successfully extracted the sub-repository so suffix %s, custom so path constructed as %s.", suffix.c_str(), kernelSoPath.c_str());
  } else {
    OP_LOGE(ACLNN_ERR_PARAM_INVALID, "Failed to extract the sub-repository so suffix, unable to construct the custom so path.");
    return ACLNN_ERR_PARAM_INVALID;
  }
  if (customBinhandleInfos_[kernelSoPath][deviceId].hasLoad) {
    OP_LOGI("The custom kernel so %s has loaded, no need to reload.", kernelSoPath.c_str());
    return ACLNN_SUCCESS;
  }
  AICPU_ASSERT_OK_RETVAL(LoadBinaryFromJson(kernelSoPath, customBinhandleInfos_[kernelSoPath][deviceId].binHandle, true));
  customBinhandleInfos_[kernelSoPath][deviceId].hasLoad = true;
  OP_LOGI("The custom kernel so %s load successfully.", kernelSoPath.c_str());
  return ACLNN_SUCCESS;
}

bool JsonLoadManger::ReadCustJsonFile(const std::string &opsRegisterName, const std::string &customJsonPath) {
  std::ifstream ifs(customJsonPath);
  if (!ifs.is_open()) {
    OP_LOGW("Open custom op impl %s failed, do next operator repository.", customJsonPath.c_str());
    return false;
  }
  nlohmann::json custOpInfoFile;
  if (OpsJsonFile::Instance().ParseUnderPath(customJsonPath, custOpInfoFile) != ACLNN_SUCCESS) {
    OP_LOGW("Parse custom json file[%s] failed.", customJsonPath.c_str());
    return false;
  }
  OP_LOGI("Custom operator repository name is %s, custom operator info file = %s", opsRegisterName.c_str(), custOpInfoFile.dump().c_str());
  custOpJsonInfo_.emplace_back(std::pair<std::string, nlohmann::json>(opsRegisterName, custOpInfoFile));
  return true;
}

static void SplitLine(const std::string &str, const std::string &pattern, std::vector<std::string> &result) {
  // Easy to intercept the last piece of data
  std::string strs = str + pattern;

  size_t pos = strs.find(pattern);
  size_t size = strs.size();

  while (pos != std::string::npos) {
    std::string x = strs.substr(0, pos);
    if (!x.empty()) {
      result.push_back(x);
    }
    strs = strs.substr(pos + pattern.length(), size);
    pos = strs.find(pattern);
  }
}

bool JsonLoadManger::ReadCustOpInfoFromJsonFile(const std::string &path) {
  std::vector<std::string> customOppPath;
  SplitLine(path, kSplitSeparator, customOppPath);
  size_t customPathSize = customOppPath.size();
  OP_LOGI("Get custom opp path size = %zu.", customPathSize);
  if (customPathSize < 1) {
    return false;
  }

  std::string customJsonPath = "";
  for (size_t i = 0; i < customPathSize; i++) {
    customJsonPath = customOppPath[i] + kAicpuCustJsonFilePath;
    OP_LOGI("Custom operator repository json path is %s.", customJsonPath.c_str());
    if (!ReadCustJsonFile(customOppPath[i], customJsonPath)) {
      continue;
    }
  }
  OP_LOGI("Custom operator repository file size is %zu.", custOpJsonInfo_.size());
  return true;
}

// Read custom operator json file and store it
aclnnStatus JsonLoadManger::CustJsonLoadAndParse()
{
  std::unique_lock<std::mutex> lk(custMutex_);
  if (hasAicpuCustLoadJson_) {
    OP_LOGI("The custom operator repository has already been loaded.");
    return ACLNN_SUCCESS;
  }
  const char* customPathEnv = nullptr;
  MM_SYS_GET_ENV(MM_ENV_ASCEND_CUSTOM_OPP_PATH, customPathEnv);
  // If ASCEND_CUSTOM_OPP_PATH is not set, it indicates there are no custom operators, return directly.
  if (customPathEnv == nullptr) {
    OP_LOGI("Custom operator environment variable ASCEND_CUSTOM_OPP_PATH is not set.");
    return ACLNN_SUCCESS;
  }
  std::string pathEnv = std::string(customPathEnv);
  // Failed to read custom operator json 
  if (!ReadCustOpInfoFromJsonFile(pathEnv)) {
    OP_LOGW("Failed to read custom operator info from json file.");
    return ACLNN_SUCCESS;
  }
  // Parse custom operator information
  return ParseCustOpInfo();
}

aclnnStatus JsonLoadManger::ParseCustOpInfo() {
  for (auto iter = custOpJsonInfo_.cbegin(); iter != custOpJsonInfo_.cend(); ++iter) {
    if (iter->second.find(kConfigOpInfos) == iter->second.end()) {
      OP_LOGW("The custom operator json file does not contain 'op_infos'."); 
      return ACLNN_SUCCESS;
    }
    try {
      OpInfoDescs infoDesc = iter->second;
      FillCustOpInfos(iter->first, infoDesc);
    } catch (const nlohmann::json::exception &e) {
      OP_LOGW("Failed to parse custom operator json file %s : %s.", iter->second.dump().c_str(), e.what());
      return ACLNN_SUCCESS;
    }
  }
  return ACLNN_SUCCESS;
}

void JsonLoadManger::FillCustOpInfos(const std::string opsRegisterName, const OpInfoDescs &infoDesc) {
  const size_t lastUnderscore = opsRegisterName.find_last_of('_');
  if (lastUnderscore != std::string::npos) {
    const std::string suffix = opsRegisterName.substr(lastUnderscore + 1);
    if (kCustomerWhiteList.count(suffix) == 0U) {
      OP_LOGI("suffix[%s] is not in customer white list, skip to insert customer ops info. opsRegisterName is %s",
              suffix.c_str(), opsRegisterName.c_str());
      return;
    }
  } else {
    OP_LOGW("Failed to extract the sub-repository so suffix, unable to construct the custom so path.");
    return;
  }

  for (const auto &opDesc : infoDesc.opInfos) {
    if (opDesc.opType.empty()) {
      continue;
    }

    if (customOpsInfos_.find(opDesc.opType) != customOpsInfos_.end()) {
      OP_LOGW(
          "[%s] of operator [%s] is duplicated; discarding in favor of existing entry.",
          opDesc.opType.c_str(), opsRegisterName.c_str());
    } else {
      auto ret = customOpsInfos_.emplace(std::pair<std::string, OpFullInfo>(opDesc.opType, opDesc.opInfo));
      if (!ret.second) {
        OP_LOGW("Failed to insert operator [%s] and its information.", opDesc.opType.c_str());
      }
      custRegisterInfos_.emplace(std::pair<std::string, std::string>(opDesc.opType, opsRegisterName));
      OP_LOGI("Reading custom operator json file: operator type is %s, operator register name is %s.", opDesc.opType.c_str(), opsRegisterName.c_str());
    }
  }
  OP_LOGI("The number of elements in the custom operator registry container is %zu.", custRegisterInfos_.size());
  hasAicpuCustLoadJson_ = true;
  return;
}

bool JsonLoadManger::FindAndGetInCustomRegistry(const std::string &opType, std::string &kernelSo, std::string &functionName) {
  auto iter = customOpsInfos_.find(opType);
  if (iter == customOpsInfos_.end()) {
    OP_LOGI("The operator %s not found in custom registry.", opType.c_str());
    return false;
  }
  kernelSo = iter->second.kernelSo;
  functionName = iter->second.functionName;
  OP_LOGI("Found custom operator %s from the custom operator information library %s with function name %s.", 
          opType.c_str(), kernelSo.c_str(), functionName.c_str());
  return true;
}

bool JsonLoadManger::ReadBytesFromBinaryFile(const std::string &fileName, std::vector<char> &buffer) {
  if (fileName.empty()) {
    OP_LOGE(false, "The file %s name is empty.", fileName.c_str());
    return false;
  }

  std::string realPath = RealPath(fileName);
  if (realPath.empty()) {
    OP_LOGE(false, "Invalid path %s.", fileName.c_str());
    return false;
  }

  std::ifstream file(realPath.c_str(), std::ios::binary | std::ios::ate);
  if (!file.is_open()) {
    OP_LOGE(false, "Open file %s failed.", fileName.c_str());
    return false;
  }

  std::streamsize size = file.tellg();
  if (size <= 0) {
    file.close();
    OP_LOGE(false, "Empty file %s.", fileName.c_str());
    return false;
  }
  if (size > kMaxFileSizeLimit) {
    file.close();
    OP_LOGE(false, "File %s size %ld is out of limit %d.", fileName.c_str(), size, kMaxFileSizeLimit);
    return false;
  }

  file.seekg(0, std::ios::beg);

  buffer.resize(size);
  file.read(&buffer[0], size);
  file.close();
  OP_LOGI("Binary file size is %ld", size);
  return true;
}

std::shared_ptr<std::vector<char>> JsonLoadManger::GetOrCreateBuffer(const std::string& filePath) {
  std::unique_lock<std::mutex> lk(bufferCacheMutex_);
  auto it = bufferCache_.find(filePath);
  if (it != bufferCache_.end()) {
      OP_LOGI("Using cached buffer for: %s", filePath.c_str());
      return it->second;
  }

  // Create a new buffer
  auto buffer = std::make_shared<std::vector<char>>();
  if (!ReadBytesFromBinaryFile(filePath, *buffer)) {
      OP_LOGW("Failed to read file: %s", filePath.c_str());
      return nullptr;
  }

  bufferCache_[filePath] = buffer;
  OP_LOGI("Cached buffer for: %s, size: %zu", filePath.c_str(), buffer->size());
  return buffer;
}
} // namespace internal
} // namespace op