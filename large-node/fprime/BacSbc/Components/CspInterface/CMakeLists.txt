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
# libcsp (CSP v2) — always enabled for the aarch64 CM5 target and optionally
# enabled for native Linux system simulation. Native builds otherwise stay in
# stub mode (BAC_HAS_LIBCSP undefined).
#
# Built from source with our toolchain via add_subdirectory (F Prime "integrate
# external libraries", Approach 1). The source is a West module, not vendored;
# populate it once with scripts/setup-workspace.sh. add_subdirectory must run
# before register_fprime_library so the 'csp' target exists for linking.
# See large-node/fprime/README.md, "Building for the CM5".
# ----------------------------------------------------------------------
set(CSPINTERFACE_DEPENDS "")
option(BAC_ENABLE_NATIVE_LIBCSP
    "Enable libcsp/SocketCAN in native Linux BacSbc builds"
    OFF
)
set(BAC_CSP_TRANSPORT_ENABLED OFF)
if(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
    set(BAC_CSP_TRANSPORT_ENABLED ON)
elseif(BAC_ENABLE_NATIVE_LIBCSP AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(BAC_CSP_TRANSPORT_ENABLED ON)
endif()

if(BAC_CSP_TRANSPORT_ENABLED)
    set(BAC_LIBCSP_SRC "${FPRIME_PROJECT_ROOT}/../../modules/lib/libcsp")
    if(NOT EXISTS "${BAC_LIBCSP_SRC}/CMakeLists.txt")
        message(FATAL_ERROR
            "libcsp source not found at ${BAC_LIBCSP_SRC}.\n"
            "Run scripts/setup-workspace.sh first (West populates modules/lib/libcsp).\n"
            "See large-node/fprime/README.md, section 'Building for the CM5 (aarch64)'.")
    endif()
    # libcsp's CMakeLists calls option(BUILD_SHARED_LIBS ...). Left at its
    # default it builds libcsp as a shared object AND leaks BUILD_SHARED_LIBS
    # into this directory, which makes this module link as a .so against
    # the non-PIC static fprime archives and fails the aarch64 link
    # (R_AARCH64_ADR_PREL_PG_HI21 / "recompile with -fPIC"). Force a static
    # libcsp; CMP0077 (NEW) makes libcsp's option() honor this normal variable,
    # and it keeps CspInterface itself static too.
    set(BUILD_SHARED_LIBS OFF)
    add_subdirectory("${BAC_LIBCSP_SRC}" "${CMAKE_BINARY_DIR}/libcsp")
    # libcsp builds with -Werror; it is third-party and we do not control its
    # warnings across toolchains, so do not let them fail our build.
    if(TARGET csp)
        target_compile_options(csp PRIVATE -Wno-error)
    endif()

    # Linked into CspInterface via register_fprime_library DEPENDS below.
    list(APPEND CSPINTERFACE_DEPENDS csp)
endif()

# Emit DEPENDS only when it has content: on native (x86) builds a trailing
# bare DEPENDS keyword is parsed as a zero-argument flag and leaks a literal
# "TRUE" dependency into the module (see the history of the CspBridge module).
set(CSPINTERFACE_REGISTER_ARGS
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/CspInterface.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/CspInterface.cpp"
)
if(CSPINTERFACE_DEPENDS)
    list(APPEND CSPINTERFACE_REGISTER_ARGS DEPENDS ${CSPINTERFACE_DEPENDS})
endif()
register_fprime_library(${CSPINTERFACE_REGISTER_ARGS})

# Shared BAC headers (CSP ports, node IDs, msg defs)
target_include_directories(${FPRIME_CURRENT_MODULE} PUBLIC "${FPRIME_PROJECT_ROOT}/../../shared/include")

# ----------------------------------------------------------------------
# Wire libcsp and the SocketCAN driver into CspInterface.
# ----------------------------------------------------------------------
if(BAC_CSP_TRANSPORT_ENABLED)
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
