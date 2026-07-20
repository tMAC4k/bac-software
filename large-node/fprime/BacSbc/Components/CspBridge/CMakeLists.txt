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

# Shared BAC headers (CSP ports, node IDs, msg defs)
target_include_directories(${FPRIME_CURRENT_MODULE} PUBLIC "${FPRIME_PROJECT_ROOT}/../../shared/include")

### Unit Tests ###
register_fprime_ut(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/CspBridge.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/CspBridgeTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/CspBridgeTester.cpp"
    UT_AUTO_HELPERS
)
if(TEST BacSbc_Components_CspBridge_ut_exe)
    # Framework message queues are never freed; see test/ut/lsan.supp.
    set_tests_properties(BacSbc_Components_CspBridge_ut_exe PROPERTIES
        ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_LIST_DIR}/test/ut/lsan.supp:print_suppressions=0")
endif()
