# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — BacSbc Topology Module
#
# Registers the topology as a module (library).
# The deployment executable is registered in the root CMakeLists.txt.

set(SOURCE_FILES
    "${CMAKE_CURRENT_LIST_DIR}/instances.fpp"
    "${CMAKE_CURRENT_LIST_DIR}/topology.fpp"
    "${CMAKE_CURRENT_LIST_DIR}/BacSbcTopology.cpp"
)

set(MOD_DEPS
    Fw/Logger
    Svc/PosixTime
)

register_fprime_module()
