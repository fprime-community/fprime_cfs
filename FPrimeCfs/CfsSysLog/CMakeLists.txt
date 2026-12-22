####
# F Prime CMakeLists.txt:
#
# Registers the cFE ES system log writer and its assert hook. See docs/sdd.md.
####

register_fprime_module(
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/CfsSysLog.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/CfsSysLogAssertHook.cpp"
    HEADERS
        "${CMAKE_CURRENT_LIST_DIR}/CfsSysLog.hpp"
        "${CMAKE_CURRENT_LIST_DIR}/CfsSysLogAssertHook.hpp"
    DEPENDS
        Fw_Types
        config_FPrimeCfsConfig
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
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/stubs/CfeStubs.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfsSysLogTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfsSysLogTester.cpp"
    DEPENDS
        Fw_Types
        FPrimeCfs_CfsSysLog
)
