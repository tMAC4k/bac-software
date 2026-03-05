# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — F Prime Project Root CMakeLists.txt
#
# Top-level CMake file for the BAC SBC F Prime project.
# This file is the entry point for fprime-util and direct CMake builds.

cmake_minimum_required(VERSION 3.16)
project(BacSbc VERSION 0.1.0 LANGUAGES C CXX)

# Include F Prime project configuration
include("${CMAKE_CURRENT_LIST_DIR}/project.cmake")

# Include the F Prime build system
include("${CMAKE_CURRENT_LIST_DIR}/lib/fprime/cmake/FPrime.cmake")

# Include F Prime project-wide autocoder setup
include("${FPRIME_FRAMEWORK_PATH}/cmake/FPrime-Code.cmake")

# Add the deployment
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/BacSbc/")
