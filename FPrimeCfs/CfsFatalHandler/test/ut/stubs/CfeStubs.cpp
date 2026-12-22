// ======================================================================
// \title  CfeStubs.cpp
// \brief  cFE/OSAL stubs for the CfsFatalHandler unit tests
// ======================================================================

#include "CfeStubs.hpp"
#include <cstdarg>
#include <cstdio>

namespace CfeStub {

static State s_state;

State& state() {
    return s_state;
}

void reset() {
    s_state.calls.clear();
    s_state.exitAppMode = ExitAppMode::DOES_NOT_RETURN;
    s_state.writeStatus = CFE_SUCCESS;
    s_state.taskDelayStatus = OS_SUCCESS;
    s_state.getAppIdStatus = CFE_SUCCESS;
    s_state.getAppInfoStatus = CFE_SUCCESS;
    s_state.appId = 7;
    s_state.appType = CFE_ES_AppType_EXTERNAL;
    s_state.holdDelaysToEscape = 0;
    s_state.delaysAfterExit = 0;
}

static bool exitAppCalled() {
    for (const Call& call : s_state.calls) {
        if (call.kind == Call::EXIT_APP) {
            return true;
        }
    }
    return false;
}

}  // namespace CfeStub

extern "C" CFE_Status_t CFE_ES_WriteToSysLog(const char* SpecStringPtr, ...) {
    char text[256] = {};
    va_list args;
    va_start(args, SpecStringPtr);
    (void)vsnprintf(text, sizeof(text), SpecStringPtr, args);
    va_end(args);
    CfeStub::state().calls.push_back({CfeStub::Call::WRITE_TO_SYS_LOG, 0, text});
    return CfeStub::state().writeStatus;
}

extern "C" void CFE_ES_ExitApp(uint32 ExitStatus) {
    CfeStub::State& s = CfeStub::state();
    s.calls.push_back({CfeStub::Call::EXIT_APP, ExitStatus, ""});
    if (s.exitAppMode == CfeStub::ExitAppMode::DOES_NOT_RETURN) {
        std::longjmp(s.escape, 1);
    }
}

extern "C" CFE_Status_t CFE_ES_GetAppID(CFE_ES_AppId_t* AppIdPtr) {
    CfeStub::State& s = CfeStub::state();
    s.calls.push_back({CfeStub::Call::GET_APP_ID, 0, ""});
    if (s.getAppIdStatus == CFE_SUCCESS) {
        *AppIdPtr = s.appId;
    }
    return s.getAppIdStatus;
}

extern "C" CFE_Status_t CFE_ES_GetAppInfo(CFE_ES_AppInfo_t* AppInfo, CFE_ES_AppId_t AppId) {
    CfeStub::State& s = CfeStub::state();
    s.calls.push_back({CfeStub::Call::GET_APP_INFO, AppId, ""});
    // Written on failure too, so that only the status check of the caller
    // keeps a failed lookup from classifying the task
    AppInfo->Type = s.appType;
    return s.getAppInfoStatus;
}

extern "C" int32 OS_TaskDelay(uint32 millisecond) {
    CfeStub::State& s = CfeStub::state();
    const bool afterExit = CfeStub::exitAppCalled();
    s.calls.push_back({CfeStub::Call::TASK_DELAY, millisecond, ""});
    if (afterExit) {
        s.delaysAfterExit++;
        if (s.delaysAfterExit >= s.holdDelaysToEscape) {
            std::longjmp(s.escape, 2);
        }
    }
    return s.taskDelayStatus;
}
