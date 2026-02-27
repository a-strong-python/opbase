# ----------------------------------------------------------------------------
# Copyright (c) 2025 Huawei Technologies Co., Ltd.
# This program is free software, you can redistribute it and/or modify it under the terms and conditions of
# CANN Open Software License Agreement Version 2.0 (the "License").
# Please refer to the License for details. You may not use this file except in compliance with the License.
# THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
# INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
# See LICENSE in the root of the software repository for the full text of the License.
# ----------------------------------------------------------------------------

if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

set(EIGEN_DOWNLOAD_PATH ${CANN_3RD_PKG_PATH}/eigen)
set(EIGEN_INSTALL_PATH ${CANN_3RD_LIB_PATH}/eigen)
message("111111111111111test: CANN_3RD_LIB_PATH: ${CANN_3RD_LIB_PATH}")

if (IS_DIRECTORY "${CANN_3RD_LIB_PATH}/eigen-5.0.0")
  message(STATUS "Eigen path found in cache: ${CANN_3RD_LIB_PATH}/eigen-5.0.0")
  message("11111111111111122222222222222222222222")
  set(REQ_URL "${CANN_3RD_LIB_PATH}/eigen-5.0.0")
elseif (IS_DIRECTORY "${CANN_3RD_LIB_PATH}/eigen")
message("111111111111111333333333333333333")
  message(STATUS "Eigen path found in cache: ${CANN_3RD_LIB_PATH}/eigen")
  set(REQ_URL "${CANN_3RD_LIB_PATH}/eigen")
else()
message("111111111111111444444444444444444444")
  message("The eigen package needs to be downloaded.")
  set(REQ_URL "https://gitcode.com/cann-src-third-party/eigen/releases/download/5.0.0-h0.trunk/eigen-5.0.0.tar.gz")
endif()

include(ExternalProject)
ExternalProject_Add(external_eigen
  URL               ${REQ_URL}
  DOWNLOAD_DIR      ${EIGEN_DOWNLOAD_PATH}
  SOURCE_DIR        third_party
  CONFIGURE_COMMAND ""
  BUILD_COMMAND     ""
  INSTALL_COMMAND   ""
)

ExternalProject_Get_Property(external_eigen SOURCE_DIR)

add_library(Eigen INTERFACE)
target_compile_options(Eigen INTERFACE -w)

set_target_properties(Eigen PROPERTIES
  INTERFACE_INCLUDE_DIRECTORIES "${SOURCE_DIR}"
)
add_dependencies(Eigen external_eigen)

add_library(Eigen3::Eigen ALIAS Eigen)