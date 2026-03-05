# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — BacSbc Deployment Top-Level Build

set(SOURCE_FILES
    "${CMAKE_CURRENT_LIST_DIR}/instances.fpp"
    "${CMAKE_CURRENT_LIST_DIR}/topology.fpp"
    "${CMAKE_CURRENT_LIST_DIR}/BacSbcTopology.cpp"
)

set(MOD_DEPS
    BacSbc_CspBridge
    BacSbc_HkCollector
    BacSbc_CamCapture
)

register_fprime_module()
