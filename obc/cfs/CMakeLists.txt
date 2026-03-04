# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — cFS Mission Top-Level Build
#
# This is the mission-level CMakeLists.txt that wraps NASA cFE's build
# system.  It simply sets MISSION_DEFS to our custom defs/ directory
# and delegates everything to cfe/CMakeLists.txt.
#
# Usage:
#   make prep    — configure the build (runs CMake)
#   make all     — build cFS for the target
#   make install — install binaries to build/<arch>/exe
#
# For native (x86_64) development/test:
#   make prep
#   make all
#   cd build/exe/cpu1 && ./core-cpu1
#
# For CM5 (aarch64) cross-compile:
#   make BUILDTYPE=release prep
#   make all

cmake_minimum_required(VERSION 3.10)

# Point cFE to our mission definitions instead of the samples
set(MISSION_DEFS "${CMAKE_CURRENT_SOURCE_DIR}/defs" CACHE PATH "BAC mission defs")

# Additional search paths for BAC custom apps and shared headers
list(APPEND MISSION_MODULE_SEARCH_PATH "${CMAKE_CURRENT_SOURCE_DIR}/apps")
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cfe/cmake/Modules")

# Shared definitions (CSP ports, node IDs, message structs)
include_directories("${CMAKE_CURRENT_SOURCE_DIR}/../../shared/include")

# Delegate to cFE's CMakeLists.txt — it handles everything else
include("${CMAKE_CURRENT_SOURCE_DIR}/cfe/CMakeLists.txt")
