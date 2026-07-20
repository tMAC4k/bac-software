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
        "${CMAKE_CURRENT_LIST_DIR}/HkCollector.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/HkCollector.cpp"
)

# Shared BAC headers (CSP ports, node IDs, msg defs, I2C addrs)
target_include_directories(${FPRIME_CURRENT_MODULE} PUBLIC "${FPRIME_PROJECT_ROOT}/../../shared/include")

### Unit Tests ###
# The Tester's I2C port handlers simulate the INA260 register banks and the
# BNO086 SHTP traffic, so the sensor paths run without hardware.
register_fprime_ut(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/HkCollector.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/HkCollectorTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/HkCollectorTester.cpp"
    UT_AUTO_HELPERS
)
if(TEST BacSbc_Components_HkCollector_ut_exe)
    # Framework message queues are never freed; see test/ut/lsan.supp.
    set_tests_properties(BacSbc_Components_HkCollector_ut_exe PROPERTIES
        ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_LIST_DIR}/test/ut/lsan.supp:print_suppressions=0")
endif()
