// ======================================================================
// \title  CfsFatalHandlerTestMain.cpp
// \brief  cpp file for CfsFatalHandler component test main function
// ======================================================================

#include "CfsFatalHandlerTester.hpp"
#include "Fw/Test/UnitTest.hpp"

TEST(Nominal, ExitRequested) {
    COMMENT(
        "Each FATAL announcement requests ES exit with "
        "CFE_ES_RunStatus_APP_ERROR");
    REQUIREMENT("REQ-CfsFatalHandler-001");
    FPrimeCfs::CfsFatalHandlerTester tester;
    tester.testExitRequested();
}

TEST(Nominal, TraceBeforeExit) {
    COMMENT("The FATAL ID is in the ES system log before the exit request");
    REQUIREMENT("REQ-CfsFatalHandler-002");
    FPrimeCfs::CfsFatalHandlerTester tester;
    tester.testTraceBeforeExit();
}

TEST(Nominal, ExitDelay) {
    COMMENT("The calling task is delayed the exit delay before the exit request");
    REQUIREMENT("REQ-CfsFatalHandler-008");
    FPrimeCfs::CfsFatalHandlerTester tester;
    tester.testExitDelay();
}

TEST(OffNominal, SysLogWriteFails) {
    COMMENT("A failed system-log write does not prevent the exit request");
    REQUIREMENT("REQ-CfsFatalHandler-001");
    REQUIREMENT("REQ-CfsFatalHandler-008");
    FPrimeCfs::CfsFatalHandlerTester tester;
    tester.testSysLogWriteFails();
}

TEST(OffNominal, ExitDelayFails) {
    COMMENT("A failed delay does not prevent the exit request");
    REQUIREMENT("REQ-CfsFatalHandler-001");
    FPrimeCfs::CfsFatalHandlerTester tester;
    tester.testExitDelayFails();
}

TEST(OffNominal, ReturnedExitLogged) {
    COMMENT("A returned ES exit writes the failure to the ES system log");
    REQUIREMENT("REQ-CfsFatalHandler-005");
    FPrimeCfs::CfsFatalHandlerTester tester;
    tester.testReturnedExitLogged();
}

TEST(OffNominal, ReturnedExitHostingTask) {
    COMMENT(
        "A returned exit on a hosting-application task repeats the hold "
        "delay without returning");
    REQUIREMENT("REQ-CfsFatalHandler-006");
    FPrimeCfs::CfsFatalHandlerTester tester;
    tester.testReturnedExitHostingTask();
}

TEST(OffNominal, ReturnedExitCoreTask) {
    COMMENT("A returned exit on a cFE core task returns to the caller");
    REQUIREMENT("REQ-CfsFatalHandler-009");
    FPrimeCfs::CfsFatalHandlerTester tester;
    tester.testReturnedExitCoreTask();
}

TEST(OffNominal, ReturnedExitUnknownTask) {
    COMMENT("A returned exit on a task ES cannot resolve returns to the caller");
    REQUIREMENT("REQ-CfsFatalHandler-009");
    FPrimeCfs::CfsFatalHandlerTester tester;
    tester.testReturnedExitUnknownTask();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
