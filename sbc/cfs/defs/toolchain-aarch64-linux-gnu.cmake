# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — Cross-compile toolchain for CM5 (aarch64)
#
# Usage: set cpu1_SYSTEM to "aarch64-linux-gnu" in targets.cmake
#        for flight builds.
#
# Requires: sudo apt install gcc-aarch64-linux-gnu g++-aarch64-linux-gnu

set(CMAKE_SYSTEM_NAME           Linux)
set(CMAKE_SYSTEM_PROCESSOR      aarch64)

set(CMAKE_C_COMPILER   aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
