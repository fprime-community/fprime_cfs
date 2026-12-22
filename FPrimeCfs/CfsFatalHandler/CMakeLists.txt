register_fprime_module(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/CfsFatalHandler.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/CfsFatalHandler.cpp"
    DEPENDS
        FPrimeCfs_CfsSysLog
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
        "${CMAKE_CURRENT_LIST_DIR}/CfsFatalHandler.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/stubs/CfeStubs.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfsFatalHandlerTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfsFatalHandlerTester.cpp"
    UT_AUTO_HELPERS
)
