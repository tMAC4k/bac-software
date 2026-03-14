# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — HkCollector component build

set(SOURCE_FILES
    "${CMAKE_CURRENT_LIST_DIR}/HkCollector.fpp"
    "${CMAKE_CURRENT_LIST_DIR}/HkCollector.cpp"
)

register_fprime_module()
