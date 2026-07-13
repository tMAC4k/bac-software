####
# F Prime CMakeLists.txt:
#
# SOURCES: list of source files (to be compiled)
# AUTOCODER_INPUTS: list of files to be passed to the autocoders
# DEPENDS: list of libraries that this module depends on
#
# More information in the F´ CMake API documentation:
# https://fprime.jpl.nasa.gov/latest/docs/reference/api/cmake/API/
#
####

# ----------------------------------------------------------------------
# libcsp (CSP v2) — aarch64 (CM5) target build only. Native (x86) builds stay
# in stub mode (BAC_HAS_LIBCSP undefined). Gated on the target processor (set
# by the aarch64-linux toolchain), not on the compiler path.
#
# Built from source with our toolchain via add_subdirectory (F Prime "integrate
# external libraries", Approach 1). The source is a West module, not vendored;
# populate it once with scripts/setup-workspace.sh. add_subdirectory must run
# before register_fprime_library so the 'csp' target exists for linking.
# See large-node/fprime/README.md, "Building for the CM5".
# ----------------------------------------------------------------------
set(CSPBRIDGE_DEPENDS "")
if(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
    set(BAC_LIBCSP_SRC "${FPRIME_PROJECT_ROOT}/../../modules/lib/libcsp")
    if(NOT EXISTS "${BAC_LIBCSP_SRC}/CMakeLists.txt")
        message(FATAL_ERROR
            "libcsp source not found at ${BAC_LIBCSP_SRC}.\n"
            "Run scripts/setup-workspace.sh first (West populates modules/lib/libcsp).\n"
            "See large-node/fprime/README.md, section 'Building for the CM5 (aarch64)'.")
    endif()
    # libcsp's CMakeLists calls option(BUILD_SHARED_LIBS ...). Left at its
    # default it builds libcsp as a shared object AND leaks BUILD_SHARED_LIBS
    # into this directory, which makes the CspBridge module link as a .so against
    # the non-PIC static fprime archives and fails the aarch64 link
    # (R_AARCH64_ADR_PREL_PG_HI21 / "recompile with -fPIC"). Force a static
    # libcsp; CMP0077 (NEW) makes libcsp's option() honor this normal variable,
    # and it keeps CspBridge itself static too.
    set(BUILD_SHARED_LIBS OFF)
    add_subdirectory("${BAC_LIBCSP_SRC}" "${CMAKE_BINARY_DIR}/libcsp")
    # libcsp builds with -Werror; it is third-party and we do not control its
    # warnings across toolchains, so do not let them fail our build.
    if(TARGET csp)
        target_compile_options(csp PRIVATE -Wno-error)
    endif()

    # Linked into CspBridge via register_fprime_library DEPENDS below.
    list(APPEND CSPBRIDGE_DEPENDS csp)
endif()

# Emit DEPENDS only when it has content. On native (x86) builds CSPBRIDGE_DEPENDS
# is empty, and a trailing bare DEPENDS keyword is parsed by register_fprime_library
# as a zero-argument flag: it sets LIST_DEPENDS to the literal "TRUE", which then
# leaks into the module's FPRIME_DEPENDENCIES and fails the deployment's
# check_unknown_links ("target 'TRUE' not available"). aarch64 was unaffected
# because CSPBRIDGE_DEPENDS=csp there.
set(CSPBRIDGE_REGISTER_ARGS
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/CspBridge.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/CspBridge.cpp"
)
if(CSPBRIDGE_DEPENDS)
    list(APPEND CSPBRIDGE_REGISTER_ARGS DEPENDS ${CSPBRIDGE_DEPENDS})
endif()
register_fprime_library(${CSPBRIDGE_REGISTER_ARGS})

# Shared BAC headers (CSP ports, node IDs, msg defs, I2C addrs)
target_include_directories(${FPRIME_CURRENT_MODULE} PUBLIC "${FPRIME_PROJECT_ROOT}/../../shared/include")

# ----------------------------------------------------------------------
# Wire libcsp and the SocketCAN driver into CspBridge (aarch64 only).
# ----------------------------------------------------------------------
if(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
    target_compile_definitions(${FPRIME_CURRENT_MODULE} PRIVATE BAC_HAS_LIBCSP)

    # libcsp only compiles its SocketCAN driver when pkg-config finds
    # libsocketcan: src/drivers/CMakeLists.txt gates can_socketcan.c on
    # LIBSOCKETCAN_FOUND and links the real libsocketcan, whose can_do_start /
    # can_set_bitrate bring the interface up. can0 is brought up by
    # systemd-networkd and we do not want libsocketcan as a runtime dependency,
    # so compile that one driver file here against a no-op libsocketcan shim.
    target_include_directories(${FPRIME_CURRENT_MODULE} PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}/socketcan-shim"
    )
    target_sources(${FPRIME_CURRENT_MODULE} PRIVATE
        "${BAC_LIBCSP_SRC}/src/drivers/can/can_socketcan.c"
        "${CMAKE_CURRENT_LIST_DIR}/socketcan-shim/libsocketcan_stub.c"
    )
    # can_socketcan.c uses POSIX/BSD symbols (fd_set, struct ifreq, IFNAMSIZ,
    # usleep, select) hidden under strict -std=c99; expose via _GNU_SOURCE.
    set_source_files_properties(
        "${BAC_LIBCSP_SRC}/src/drivers/can/can_socketcan.c"
        PROPERTIES COMPILE_DEFINITIONS "_GNU_SOURCE"
    )
    # The 'csp' target is linked via register_fprime_library DEPENDS above; its
    # PUBLIC include dirs (incl. the generated csp/autoconfig.h) propagate to
    # these sources, so can_socketcan.c finds the libcsp headers.
endif()

### Unit Tests ###
# register_fprime_ut(
#     AUTOCODER_INPUTS
#         "${CMAKE_CURRENT_LIST_DIR}/CspBridge.fpp"
#     SOURCES
#         "${CMAKE_CURRENT_LIST_DIR}/test/ut/CspBridgeTestMain.cpp"
#         "${CMAKE_CURRENT_LIST_DIR}/test/ut/CspBridgeTester.cpp"
#     DEPENDS
#         STest # For rules-based testing
#     UT_AUTO_HELPERS
# )
