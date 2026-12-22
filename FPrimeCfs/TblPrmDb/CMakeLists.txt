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

add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/config/TblPrmDbConfig")
if (BUILD_TESTING AND NOT TARGET core_api)
    # Standalone (unit test) build: a small table
    add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/test/ut/config")
endif()

register_fprime_module(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/TblPrmDb.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/TblPrmDb.cpp"
    HEADERS
        "${CMAKE_CURRENT_LIST_DIR}/TblPrmDb.hpp"
        "${CMAKE_CURRENT_LIST_DIR}/TblPrmDbTable.hpp"
    DEPENDS
        FPrimeCfs_TblPrmDb_config_TblPrmDbConfig
)

if (TARGET core_api)
    # Building within a cFS mission build: link against the real cFE core API
    target_link_libraries(${FPRIME_CURRENT_MODULE} PUBLIC core_api)
else()
    # Standalone (unit test) build: use the cFE stub layer in test/ut/stubs
    target_include_directories(${FPRIME_CURRENT_MODULE} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/test/ut/stubs")
endif()

### Unit Tests ###
register_fprime_ut(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/TblPrmDb.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/stubs/CfeTblStubs.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/TblPrmDbTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/TblPrmDbTester.cpp"
    UT_AUTO_HELPERS
)
