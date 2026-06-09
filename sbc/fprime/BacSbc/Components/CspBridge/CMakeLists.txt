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

register_fprime_library(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/CspBridge.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/CspBridge.cpp"
)

# Shared BAC headers (CSP ports, node IDs, msg defs, I2C addrs)
target_include_directories(${FPRIME_CURRENT_MODULE} PUBLIC "${FPRIME_PROJECT_ROOT}/../../shared/include")

# ----------------------------------------------------------------------
# Real libcsp + SocketCAN — aarch64 (CM5) cross-build only.
# Native (x86) builds stay in stub mode (BAC_HAS_LIBCSP undefined).
# Gated on the cross compiler so the native build is unaffected.
#
# libcsp is not vendored. Both trees below are gitignored and must be
# populated first (see sbc/fprime/README.md, "Building for the CM5"):
#   BAC_LIBCSP_SRC : libcsp source, a West module, via scripts/setup-workspace.sh
#   BAC_LIBCSP_DIR : cross-built static lib, via scripts/build-libcsp-aarch64.sh
# ----------------------------------------------------------------------
if(CMAKE_CXX_COMPILER MATCHES "aarch64")
    set(BAC_LIBCSP_DIR "${FPRIME_PROJECT_ROOT}/lib/libcsp-aarch64")
    set(BAC_LIBCSP_SRC "${FPRIME_PROJECT_ROOT}/../../modules/lib/libcsp")

    if(NOT EXISTS "${BAC_LIBCSP_DIR}/lib/libcsp.a" OR NOT EXISTS "${BAC_LIBCSP_SRC}/meson.build")
        message(FATAL_ERROR
            "libcsp not found for the aarch64 build.\n"
            "  source: ${BAC_LIBCSP_SRC} (run scripts/setup-workspace.sh)\n"
            "  lib:    ${BAC_LIBCSP_DIR} (run sbc/fprime/scripts/build-libcsp-aarch64.sh)\n"
            "See sbc/fprime/README.md, section 'Building for the CM5 (aarch64)'.")
    endif()

    target_compile_definitions(${FPRIME_CURRENT_MODULE} PRIVATE BAC_HAS_LIBCSP)
    target_include_directories(${FPRIME_CURRENT_MODULE} PRIVATE
        "${BAC_LIBCSP_DIR}/include"
        "${CMAKE_CURRENT_LIST_DIR}/socketcan-shim"
    )
    # can_socketcan.c is excluded from libcsp.a (libsocketcan absent at libcsp
    # build time). Compile it here with a no-op libsocketcan shim; can0 is
    # configured by the OS (systemd-networkd).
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
    target_link_libraries(${FPRIME_CURRENT_MODULE} PUBLIC "${BAC_LIBCSP_DIR}/lib/libcsp.a")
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
