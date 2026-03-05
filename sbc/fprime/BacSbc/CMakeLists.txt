# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — BacSbc Deployment Build
#
# Registers all BAC custom components and the deployment topology.

# BAC custom components
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/Components/CspBridge/")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/Components/HkCollector/")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/Components/CamCapture/")

# Deployment topology
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/Top/")
