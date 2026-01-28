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

if (false) #IS_DIRECTORY "${CANN_3RD_LIB_PATH}/eigen"
  message("eigen found in ${CANN_3RD_LIB_PATH}/eigen, no need download")
  set(REQ_URL "${CANN_3RD_LIB_PATH}/eigen")
  include(ExternalProject)
  ExternalProject_Add(external_eigen
    URL                 ${REQ_URL}
    URL_MD5             27cabe8e2f67230a5da6504775725ed7
    DOWNLOAD_DIR        download/eigen
    SOURCE_DIR          third_party
    CONFIGURE_COMMAND   ""
    BUILD_COMMAND       ""
    INSTALL_COMMAND     ""
  )
else ()
  message("opensource git")
  if(EXISTS "${EIGEN_DOWNLOAD_PATH}/Eigen/Eigen")
    message("eigen found in ${EIGEN_DOWNLOAD_PATH}, no need download")
    set(REQ_URL "${EIGEN_DOWNLOAD_PATH}/eigen-5.0.0.tar.gz")
  else ()
    message("eigen need download jlm")
    set(REQ_URL "https://gitcode.com/cann-src-third-party/eigen/releases/download/5.0.0/eigen-5.0.0.tar.gz")
  endif ()
  include(ExternalProject)
  ExternalProject_Add(external_eigen
    URL                 ${REQ_URL}
    URL_MD5             27cabe8e2f67230a5da6504775725ed7
    DOWNLOAD_DIR        ${EIGEN_DOWNLOAD_PATH}
    SOURCE_DIR          ${EIGEN_INSTALL_PATH}
    CONFIGURE_COMMAND   ""
    BUILD_COMMAND       ""
    INSTALL_COMMAND     ""
  )
endif()

ExternalProject_Get_Property(external_eigen SOURCE_DIR)

add_library(Eigen INTERFACE)
target_compile_options(Eigen INTERFACE -w)

set_target_properties(Eigen PROPERTIES
  INTERFACE_INCLUDE_DIRECTORIES "${SOURCE_DIR}"
)
add_dependencies(Eigen external_eigen)

add_library(Eigen3::Eigen ALIAS Eigen)