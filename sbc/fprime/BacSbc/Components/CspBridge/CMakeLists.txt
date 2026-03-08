# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — CspBridge component build

set(SOURCE_FILES
    "${CMAKE_CURRENT_LIST_DIR}/CspBridge.fpp"
    "${CMAKE_CURRENT_LIST_DIR}/CspBridge.cpp"
)

register_fprime_module()

# Link libcsp when available (installed by Yocto libcsp recipe)
if(LIBCSP_LIB)
    get_module_name(${CMAKE_CURRENT_LIST_DIR})
    target_link_libraries(${MODULE_NAME} PUBLIC ${LIBCSP_LIB})
endif()
