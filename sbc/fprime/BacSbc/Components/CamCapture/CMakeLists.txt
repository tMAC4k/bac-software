# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — CamCapture component build

set(SOURCE_FILES
    "${CMAKE_CURRENT_LIST_DIR}/CamCapture.fpp"
    "${CMAKE_CURRENT_LIST_DIR}/CamCapture.cpp"
)

register_fprime_module()

# Link libcamera when available on Yocto image
if(LIBCAMERA_LIB)
    get_module_name(${CMAKE_CURRENT_LIST_DIR})
    target_link_libraries(${MODULE_NAME} PUBLIC ${LIBCAMERA_LIB})
endif()
