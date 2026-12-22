// ======================================================================
// \title  CfsFatalHandlerTester.cpp
// \brief  cpp file for CfsFatalHandler component test harness implementation
// class
// ======================================================================

#include "CfsFatalHandlerTester.hpp"
#include <cinttypes>
#include <cstdio>
#include <limits>

namespace FPrimeCfs {

using CfeStub::Call;

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

CfsFatalHandlerTester ::CfsFatalHandlerTester()
    : CfsFatalHandlerGTestBase("CfsFatalHandlerTester", CfsFatalHandlerTester::MAX_HISTORY_SIZE),
      component("CfsFatalHandler") {
    this->initComponents();
    this->connectPorts();
    CfeStub::reset();
}

CfsFatalHandlerTester ::~CfsFatalHandlerTester() {}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

CfsFatalHandlerTester::Outcome CfsFatalHandlerTester ::announceFatal(FwEventIdType id) {
    // The stubs leave the handler by longjmp. This assumes that no object with
    // a non-trivial destructor that does work is alive in the handler at an ES
    // or OSAL call. The Fw::String of the handler is such an object by the C++
    // rule (its destructor is user-provided) but that destructor is empty.
    // volatile: read after longjmp returns control to setjmp
    volatile Outcome outcome = Outcome::RETURNED;
    // setjmp is the whole controlling expression of the switch, as ISO C requires
    switch (setjmp(CfeStub::state().escape)) {
        case 0:
            this->invoke_to_FatalReceive(0, id);
            break;
        case 1:
            outcome = Outcome::LEFT_IN_EXIT;
            break;
        default:
            outcome = Outcome::LEFT_IN_HOLD;
            break;
    }
    return outcome;
}

int CfsFatalHandlerTester ::firstIndexOf(Call::Kind kind) {
    const std::vector<Call>& calls = CfeStub::state().calls;
    for (std::size_t i = 0; i < calls.size(); i++) {
        if (calls[i].kind == kind) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

unsigned int CfsFatalHandlerTester ::countOf(Call::Kind kind) {
    unsigned int count = 0;
    for (const Call& call : CfeStub::state().calls) {
        if (call.kind == kind) {
            count++;
        }
    }
    return count;
}

std::string CfsFatalHandlerTester ::expectedLine(FwEventIdType id, const char* suffix) {
    char idText[32] = {};
    (void)snprintf(idText, sizeof(idText), "0x%" PRIx64, static_cast<std::uint64_t>(id));
    return std::string("CfsFatalHandler: FATAL ") + idText + suffix;
}

void CfsFatalHandlerTester ::checkExitSequence(FwEventIdType id) {
    const std::vector<Call>& calls = CfeStub::state().calls;
    ASSERT_GE(calls.size(), 3U);
    EXPECT_EQ(calls[0].kind, Call::WRITE_TO_SYS_LOG);
    EXPECT_EQ(calls[0].text, expectedLine(id, " handled; requesting ES exit\n"));
    EXPECT_EQ(calls[1].kind, Call::TASK_DELAY);
    EXPECT_EQ(calls[1].value, 1000U);
    EXPECT_EQ(calls[1].value, CFS_FATAL_HANDLER_EXIT_DELAY_MS);
    EXPECT_EQ(calls[2].kind, Call::EXIT_APP);
    EXPECT_EQ(calls[2].value, static_cast<uint32>(CFE_ES_RunStatus_APP_ERROR));
    EXPECT_EQ(countOf(Call::EXIT_APP), 1U);
}

void CfsFatalHandlerTester ::checkExitFailureLogged(FwEventIdType id) {
    const std::vector<Call>& calls = CfeStub::state().calls;
    ASSERT_GE(calls.size(), 4U);
    // Directly after the returned exit: before any lookup, hold delay or return
    EXPECT_EQ(calls[3].kind, Call::WRITE_TO_SYS_LOG);
    EXPECT_EQ(calls[3].text, expectedLine(id, ": CFE_ES_ExitApp returned\n"));
    EXPECT_EQ(countOf(Call::WRITE_TO_SYS_LOG), 2U);
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void CfsFatalHandlerTester ::testExitRequested() {
    const FwEventIdType ids[] = {0x1234, 0, std::numeric_limits<FwEventIdType>::max()};
    for (const FwEventIdType id : ids) {
        CfeStub::reset();
        ASSERT_EQ(this->announceFatal(id), Outcome::LEFT_IN_EXIT);
        ASSERT_EQ(countOf(Call::EXIT_APP), 1U);
        const Call& exitCall = CfeStub::state().calls[static_cast<std::size_t>(firstIndexOf(Call::EXIT_APP))];
        EXPECT_EQ(exitCall.value, static_cast<uint32>(CFE_ES_RunStatus_APP_ERROR));
        EXPECT_EQ(exitCall.value, 3U);
    }
}

void CfsFatalHandlerTester ::testTraceBeforeExit() {
    const FwEventIdType ids[] = {0x1234, 0, std::numeric_limits<FwEventIdType>::max()};
    for (const FwEventIdType id : ids) {
        CfeStub::reset();
        ASSERT_EQ(this->announceFatal(id), Outcome::LEFT_IN_EXIT);
        const int trace = firstIndexOf(Call::WRITE_TO_SYS_LOG);
        const int exitApp = firstIndexOf(Call::EXIT_APP);
        ASSERT_GE(trace, 0);
        ASSERT_GT(exitApp, trace);
        // Nothing follows the exit request when ES does not return
        ASSERT_EQ(CfeStub::state().calls.size(), static_cast<std::size_t>(exitApp) + 1);
        checkExitSequence(id);
    }
}

void CfsFatalHandlerTester ::testExitDelay() {
    ASSERT_EQ(this->announceFatal(0x1234), Outcome::LEFT_IN_EXIT);
    const std::vector<Call>& calls = CfeStub::state().calls;
    ASSERT_EQ(calls.size(), 3U);
    EXPECT_EQ(countOf(Call::TASK_DELAY), 1U);
    checkExitSequence(0x1234);
}

void CfsFatalHandlerTester ::testSysLogWriteFails() {
    CfeStub::state().writeStatus = CFE_ES_ERR_SYS_LOG_FULL;
    ASSERT_EQ(this->announceFatal(0x1234), Outcome::LEFT_IN_EXIT);
    ASSERT_EQ(CfeStub::state().calls.size(), 3U);
    checkExitSequence(0x1234);

    // A failed write of the exit failure does not change the returned-exit path
    CfeStub::reset();
    CfeStub::state().writeStatus = CFE_ES_ERR_SYS_LOG_FULL;
    CfeStub::state().exitAppMode = CfeStub::ExitAppMode::RETURNS;
    CfeStub::state().appType = CFE_ES_AppType_CORE;
    ASSERT_EQ(this->announceFatal(0x1234), Outcome::RETURNED);
    EXPECT_EQ(countOf(Call::WRITE_TO_SYS_LOG), 2U);
    EXPECT_EQ(countOf(Call::TASK_DELAY), 1U);
}

void CfsFatalHandlerTester ::testExitDelayFails() {
    CfeStub::state().taskDelayStatus = OS_ERROR;
    ASSERT_EQ(this->announceFatal(0x1234), Outcome::LEFT_IN_EXIT);
    ASSERT_EQ(CfeStub::state().calls.size(), 3U);
    checkExitSequence(0x1234);
}

void CfsFatalHandlerTester ::testReturnedExitLogged() {
    struct Case {
        uint32 appType;
        CFE_Status_t getAppIdStatus;
        CFE_Status_t getAppInfoStatus;
        Outcome outcome;
    };
    const Case cases[] = {
        {CFE_ES_AppType_EXTERNAL, CFE_SUCCESS, CFE_SUCCESS, Outcome::LEFT_IN_HOLD},
        {CFE_ES_AppType_CORE, CFE_SUCCESS, CFE_SUCCESS, Outcome::RETURNED},
        {CFE_ES_AppType_LIBRARY, CFE_SUCCESS, CFE_SUCCESS, Outcome::RETURNED},
        {0, CFE_SUCCESS, CFE_SUCCESS, Outcome::RETURNED},
        {CFE_ES_AppType_EXTERNAL, CFE_ES_ERR_RESOURCEID_NOT_VALID, CFE_SUCCESS, Outcome::RETURNED},
        {CFE_ES_AppType_EXTERNAL, CFE_SUCCESS, CFE_ES_ERR_RESOURCEID_NOT_VALID, Outcome::RETURNED},
    };
    const FwEventIdType id = 0xABCD0001;
    for (const Case& testCase : cases) {
        CfeStub::reset();
        CfeStub::state().exitAppMode = CfeStub::ExitAppMode::RETURNS;
        CfeStub::state().appType = testCase.appType;
        CfeStub::state().getAppIdStatus = testCase.getAppIdStatus;
        CfeStub::state().getAppInfoStatus = testCase.getAppInfoStatus;
        CfeStub::state().holdDelaysToEscape = 1;
        ASSERT_EQ(this->announceFatal(id), testCase.outcome);
        checkExitSequence(id);
        checkExitFailureLogged(id);
    }
}

void CfsFatalHandlerTester ::testReturnedExitHostingTask() {
    static const unsigned int HOLD_DELAYS = 3;
    CfeStub::state().exitAppMode = CfeStub::ExitAppMode::RETURNS;
    CfeStub::state().appType = CFE_ES_AppType_EXTERNAL;
    CfeStub::state().holdDelaysToEscape = HOLD_DELAYS;
    ASSERT_EQ(this->announceFatal(0x1234), Outcome::LEFT_IN_HOLD);
    const std::vector<Call>& calls = CfeStub::state().calls;
    checkExitSequence(0x1234);
    // The application looked up is the one ES reported for the calling task
    const int getAppInfo = firstIndexOf(Call::GET_APP_INFO);
    ASSERT_GE(getAppInfo, 0);
    EXPECT_EQ(calls[static_cast<std::size_t>(getAppInfo)].value, CfeStub::state().appId);
    // The call log ends with the hold delays and nothing else
    ASSERT_GE(calls.size(), static_cast<std::size_t>(HOLD_DELAYS));
    for (std::size_t i = calls.size() - HOLD_DELAYS; i < calls.size(); i++) {
        EXPECT_EQ(calls[i].kind, Call::TASK_DELAY);
        EXPECT_EQ(calls[i].value, 500U);
        EXPECT_EQ(calls[i].value, CFS_FATAL_HANDLER_HOLD_DELAY_MS);
    }
    EXPECT_EQ(countOf(Call::TASK_DELAY), 1U + HOLD_DELAYS);
    EXPECT_EQ(countOf(Call::EXIT_APP), 1U);

    // A failed hold delay does not release the task
    CfeStub::reset();
    CfeStub::state().exitAppMode = CfeStub::ExitAppMode::RETURNS;
    CfeStub::state().appType = CFE_ES_AppType_EXTERNAL;
    CfeStub::state().holdDelaysToEscape = HOLD_DELAYS;
    CfeStub::state().taskDelayStatus = OS_ERROR;
    ASSERT_EQ(this->announceFatal(0x1234), Outcome::LEFT_IN_HOLD);
    EXPECT_EQ(countOf(Call::TASK_DELAY), 1U + HOLD_DELAYS);
}

void CfsFatalHandlerTester ::testReturnedExitCoreTask() {
    CfeStub::state().exitAppMode = CfeStub::ExitAppMode::RETURNS;
    CfeStub::state().appType = CFE_ES_AppType_CORE;
    CfeStub::state().holdDelaysToEscape = 1;
    ASSERT_EQ(this->announceFatal(0x1234), Outcome::RETURNED);
    checkExitSequence(0x1234);
    EXPECT_EQ(countOf(Call::TASK_DELAY), 1U);
    EXPECT_EQ(CfeStub::state().delaysAfterExit, 0U);
}

void CfsFatalHandlerTester ::testReturnedExitUnknownTask() {
    // The calling task has no ES application
    CfeStub::state().exitAppMode = CfeStub::ExitAppMode::RETURNS;
    CfeStub::state().getAppIdStatus = CFE_ES_ERR_RESOURCEID_NOT_VALID;
    CfeStub::state().holdDelaysToEscape = 1;
    ASSERT_EQ(this->announceFatal(0x1234), Outcome::RETURNED);
    checkExitSequence(0x1234);
    EXPECT_EQ(CfeStub::state().delaysAfterExit, 0U);
    EXPECT_EQ(countOf(Call::GET_APP_INFO), 0U);

    // ES cannot report the application of the calling task
    CfeStub::reset();
    CfeStub::state().exitAppMode = CfeStub::ExitAppMode::RETURNS;
    CfeStub::state().getAppInfoStatus = CFE_ES_ERR_RESOURCEID_NOT_VALID;
    CfeStub::state().holdDelaysToEscape = 1;
    ASSERT_EQ(this->announceFatal(0x1234), Outcome::RETURNED);
    checkExitSequence(0x1234);
    EXPECT_EQ(CfeStub::state().delaysAfterExit, 0U);

    // ES reports a type that is neither core nor external
    const uint32 otherTypes[] = {0, CFE_ES_AppType_LIBRARY};
    for (const uint32 otherType : otherTypes) {
        CfeStub::reset();
        CfeStub::state().exitAppMode = CfeStub::ExitAppMode::RETURNS;
        CfeStub::state().appType = otherType;
        CfeStub::state().holdDelaysToEscape = 1;
        ASSERT_EQ(this->announceFatal(0x1234), Outcome::RETURNED);
        checkExitSequence(0x1234);
        EXPECT_EQ(CfeStub::state().delaysAfterExit, 0U);
    }
}

}  // namespace FPrimeCfs
