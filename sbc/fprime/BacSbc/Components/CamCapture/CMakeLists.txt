# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — CamCapture component build

set(SOURCE_FILES
    "${CMAKE_CURRENT_LIST_DIR}/CamCapture.fpp"
    "${CMAKE_CURRENT_LIST_DIR}/CamCapture.cpp"
)

register_fprime_module()

# TODO: Link libcamera when available on Yocto image
# find_package(PkgConfig REQUIRED)
# pkg_check_modules(LIBCAMERA libcamera IMPORTED_TARGET)
# if(LIBCAMERA_FOUND)
#     target_link_libraries(${MODULE_NAME} PUBLIC PkgConfig::LIBCAMERA)
# endif()
