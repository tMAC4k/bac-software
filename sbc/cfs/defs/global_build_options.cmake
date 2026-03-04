# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — Global Build Options
#
# Applied to ALL targets in ALL scopes (cross-compile and native).

# Omit deprecated cFE/OSAL APIs — we target v7.0.0 only
set(OMIT_DEPRECATED TRUE CACHE BOOL "Omit deprecated cFE/OSAL elements")
add_definitions(-DCFE_OMIT_DEPRECATED_6_8 -DCFE_OMIT_DEPRECATED_6_7 -DCFE_OMIT_DEPRECATED_6_6 -DOSAL_OMIT_DEPRECATED)
set(MISSION_RESOURCEID_MODE "STRICT")

# Strict warnings for BAC custom code
if ("${CMAKE_C_COMPILER_ID}" STREQUAL "GNU")
    add_compile_options(-Wall -Wextra -Wshadow -Wconversion)
endif()
