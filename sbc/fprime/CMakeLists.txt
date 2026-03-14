# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — F Prime BacSbc Deployment
#
# Top-level CMake file for the BacSbc F Prime deployment.
# Follows the v4 pattern: find_package(FPrime) + register_fprime_deployment().

cmake_minimum_required(VERSION 3.16)
project(BacSbc VERSION 0.1.0 LANGUAGES C CXX)

# Shared BAC headers (CSP ports, node IDs, msg defs, I2C addrs)
include_directories("${CMAKE_CURRENT_LIST_DIR}/../../shared/include")

# Find the F Prime package and include the core codebase
set(FPRIME_INCLUDE_FRAMEWORK_CODE ON)
find_package(FPrime REQUIRED PATHS "${CMAKE_CURRENT_LIST_DIR}/lib/fprime/cmake")

# libcsp (optional — for CspBridge on Linux targets)
find_library(LIBCSP_LIB csp HINTS /usr/local/lib)
find_path(LIBCSP_INCLUDE csp/csp.h HINTS /usr/local/include)
if(LIBCSP_LIB AND LIBCSP_INCLUDE)
    message(STATUS "libcsp found: ${LIBCSP_LIB}")
    include_directories("${LIBCSP_INCLUDE}")
    add_definitions(-DBAC_HAS_LIBCSP)
else()
    message(WARNING "libcsp not found — CspBridge will compile in stub mode.")
endif()

# libcamera (optional — for CamCapture on CM5)
find_library(LIBCAMERA_LIB camera)
if(LIBCAMERA_LIB)
    add_definitions(-DBAC_HAS_LIBCAMERA)
endif()

# Register BAC custom components
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/BacSbc/Components/CspBridge")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/BacSbc/Components/HkCollector")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/BacSbc/Components/CamCapture")

# Register topology
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/BacSbc/Top")

# Register deployment executable (Main.cpp at root level, depends on topology)
register_fprime_deployment(
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/Main.cpp"
    DEPENDS
        ${PROJECT_NAME}_Top
)
