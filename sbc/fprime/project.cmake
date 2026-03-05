# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — F Prime Project Configuration
#
# Project-level CMake configuration.  This file is included before the
# F Prime build system and is the place to add external libraries and
# project-wide settings.

# Path to the F Prime framework (submodule)
set(FPRIME_FRAMEWORK_PATH "${CMAKE_CURRENT_LIST_DIR}/lib/fprime" CACHE PATH "F Prime framework")

# Shared BAC header directory (CSP ports, node IDs, message structs)
# Both MCU firmware and SBC software include these headers.
set(BAC_SHARED_INCLUDE "${CMAKE_CURRENT_LIST_DIR}/../../shared/include")
include_directories("${BAC_SHARED_INCLUDE}")

# libcsp — linked by CspBridge component at build time.
# On the Yocto target, libcsp is installed system-wide by the libcsp recipe.
# For native development, install libcsp manually or use the CMake find module.
find_library(LIBCSP_LIB csp HINTS /usr/local/lib)
find_path(LIBCSP_INCLUDE csp/csp.h HINTS /usr/local/include)

if(LIBCSP_LIB AND LIBCSP_INCLUDE)
    message(STATUS "libcsp found: ${LIBCSP_LIB}")
    include_directories("${LIBCSP_INCLUDE}")
else()
    message(WARNING "libcsp not found — CspBridge will not link. "
                    "Install libcsp or set LIBCSP_LIB/LIBCSP_INCLUDE.")
endif()
