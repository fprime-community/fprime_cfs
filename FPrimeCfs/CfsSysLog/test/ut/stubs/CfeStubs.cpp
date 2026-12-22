// ======================================================================
// \title  CfeStubs.cpp
// \brief  Recording cFE ES/OSAL stubs used by the CfsSysLog unit tests
// ======================================================================
#include "CfeStubs.hpp"

#include <pthread.h>
#include <cstdarg>
#include <cstdio>
#include <mutex>

namespace CfeStub {

namespace {
std::mutex s_mutex;
State s_state;
thread_local osal_id_t t_taskId = 1;
}  // namespace

void reset() {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_state = State();
    s_state.writeStatus = CFE_SUCCESS;
    s_state.getAppIdStatus = CFE_SUCCESS;
    s_state.getAppInfoStatus = CFE_SUCCESS;
    s_state.appType = CFE_ES_AppType_EXTERNAL;
    s_state.indexStatus = OS_SUCCESS;
    s_state.delaysBeforeThreadExit = 1;
    t_taskId = 1;
}

State get() {
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_state;
}

void set(const State& state) {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_state = state;
}

void setTaskId(osal_id_t id) {
    t_taskId = id;
}

}  // namespace CfeStub

extern "C" CFE_Status_t CFE_ES_WriteToSysLog(const char* SpecStringPtr, ...) {
    // Twice the real entry size, so that an oversized entry is seen by the tests,
    // not cut here
    char text[2 * (CFE_MISSION_EVS_MAX_MESSAGE_LENGTH + 1)];
    va_list args;
    va_start(args, SpecStringPtr);
    (void)vsnprintf(text, sizeof text, SpecStringPtr, args);
    va_end(args);
    CFE_Status_t status = CFE_SUCCESS;
    {
        std::lock_guard<std::mutex> lock(CfeStub::s_mutex);
        CfeStub::Entry entry;
        entry.task = CfeStub::t_taskId;
        entry.spec = SpecStringPtr;
        entry.text = text;
        CfeStub::s_state.entries.push_back(entry);
        status = CfeStub::s_state.writeStatus;
    }
    return status;
}

extern "C" void CFE_ES_ExitApp(uint32 ExitStatus) {
    std::lock_guard<std::mutex> lock(CfeStub::s_mutex);
    CfeStub::s_state.exitStatuses.push_back(ExitStatus);
    CfeStub::s_state.entriesAtExit.push_back(CfeStub::s_state.entries.size());
}

extern "C" CFE_Status_t CFE_ES_GetAppID(CFE_ES_AppId_t* AppIdPtr) {
    std::lock_guard<std::mutex> lock(CfeStub::s_mutex);
    if (CfeStub::s_state.getAppIdStatus == CFE_SUCCESS) {
        *AppIdPtr = 7;
    }
    return CfeStub::s_state.getAppIdStatus;
}

extern "C" CFE_Status_t CFE_ES_GetAppInfo(CFE_ES_AppInfo_t* AppInfo, CFE_ES_AppId_t AppId) {
    std::lock_guard<std::mutex> lock(CfeStub::s_mutex);
    if ((CfeStub::s_state.getAppInfoStatus == CFE_SUCCESS) && (AppId == 7)) {
        AppInfo->Type = CfeStub::s_state.appType;
        return CFE_SUCCESS;
    }
    return (AppId == 7) ? CfeStub::s_state.getAppInfoStatus : CFE_ES_ERR_RESOURCEID_NOT_VALID;
}

extern "C" osal_id_t OS_TaskGetId(void) {
    return CfeStub::t_taskId;
}

extern "C" int32 OS_ObjectIdToArrayIndex(osal_objtype_t idtype, osal_id_t object_id, osal_index_t* ArrayIndex) {
    std::lock_guard<std::mutex> lock(CfeStub::s_mutex);
    if ((CfeStub::s_state.indexStatus != OS_SUCCESS) || (idtype != OS_OBJECT_TYPE_OS_TASK) || (object_id < 1) ||
        (object_id > OS_MAX_TASKS)) {
        return OS_ERROR;
    }
    *ArrayIndex = object_id - 1;
    return OS_SUCCESS;
}

extern "C" int32 OS_TaskDelay(uint32 millisecond) {
    bool exitThread = false;
    {
        std::lock_guard<std::mutex> lock(CfeStub::s_mutex);
        CfeStub::s_state.delays.push_back(millisecond);
        exitThread = CfeStub::s_state.delays.size() >= CfeStub::s_state.delaysBeforeThreadExit;
    }
    if (exitThread) {
        // The hold loop never returns; end the test thread that runs it
        pthread_exit(nullptr);
    }
    return OS_SUCCESS;
}
