# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — cFS Target Configuration
#
# Defines the mission name, CPU targets, and application lists.
# This file is loaded by cFE's CMakeLists.txt via MISSION_DEFS.

SET(MISSION_NAME "BAC")
SET(SPACECRAFT_ID 0x4241)   # "BA" in ASCII — Build-a-CubeSat

# No sample_app/sample_lib — only BAC-specific apps
list(APPEND MISSION_GLOBAL_APPLIST)

# --------------------------------------------------------------------------
# cpu1: CM5 SBC (primary flight target)
# --------------------------------------------------------------------------
# For native development builds this runs on the host x86_64.
# For flight, cross-compile with toolchain-aarch64-linux-gnu.cmake.

SET(MISSION_CPUNAMES cpu1)

SET(cpu1_PROCESSORID  1)
SET(cpu1_APPLIST
    ci_lab
    to_lab
    sch_lab
    csp_bridge
    bac_hk
    bac_cam
)
SET(cpu1_FILELIST cfe_es_startup.scr)

# Native build (development/test on x86_64 host)
SET(cpu1_SYSTEM native/default_cpu1)
