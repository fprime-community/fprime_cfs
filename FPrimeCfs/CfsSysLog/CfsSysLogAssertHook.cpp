// ======================================================================
// \title  CfsSysLogAssertHook.cpp
// \brief  Assert hook writing F Prime assert text to the cFE ES system log
// ======================================================================
#include "FPrimeCfs/CfsSysLog/CfsSysLogAssertHook.hpp"

namespace FPrimeCfs {

CfsSysLogAssertHook CfsSysLogAssertHook::s_hook;

CfsSysLogAssertHook::CfsSysLogAssertHook() : Fw::AssertHook(), m_earlier(nullptr), m_registered(false), m_handling{} {}

void CfsSysLogAssertHook::install() {
    for (FwSizeType index = 0; index < static_cast<FwSizeType>(OS_MAX_TASKS); index++) {
        s_hook.m_handling[index] = false;
    }
    if (!s_hook.m_registered) {
        s_hook.m_earlier = Fw::AssertHook::getRegisteredHook();
        s_hook.registerHook();
        s_hook.m_registered = true;
    }
}

void CfsSysLogAssertHook::reportAssert(FILE_NAME_ARG file,
                                       FwSizeType lineNo,
                                       FwSizeType numArgs,
                                       FwAssertArgType arg1,
                                       FwAssertArgType arg2,
                                       FwAssertArgType arg3,
                                       FwAssertArgType arg4,
                                       FwAssertArgType arg5,
                                       FwAssertArgType arg6) {
    FwSizeType index = 0;
    const bool indexed = CfsSysLogAssertHook::getTaskIndex(index);
    // Nested: raised by this task while its earlier assertion is still inside
    // reportAssert
    const bool nested = indexed && this->m_handling[index];
    // Outermost on a task OSAL knows: this call sets the task's flag and must
    // clear it, so no return may sit between the two
    const bool flagged = indexed && !nested;
    if (flagged) {
        this->m_handling[index] = true;
    }
    if (!nested) {
        // Formats the text and passes it to printAssert, releasing its buffer
        // before the forward
        Fw::AssertHook::reportAssert(file, lineNo, numArgs, arg1, arg2, arg3, arg4, arg5, arg6);
    }
    if (this->m_earlier != nullptr) {
        this->m_earlier->reportAssert(file, lineNo, numArgs, arg1, arg2, arg3, arg4, arg5, arg6);
    }
    if (flagged) {
        this->m_handling[index] = false;
    }
}

void CfsSysLogAssertHook::doAssert() {
    if (this->m_earlier != nullptr) {
        this->m_earlier->doAssert();
        return;
    }
    // Stops only the hosting application. ES does not return on an external
    // application's task.
    CFE_ES_ExitApp(CFE_ES_RunStatus_APP_ERROR);
    CfsSysLog::write(ASSERT_EXIT_RETURNED_TEXT, static_cast<FwSizeType>(sizeof(ASSERT_EXIT_RETURNED_TEXT)));
    if (CfsSysLogAssertHook::isCoreTask()) {
        return;
    }
    // Hold the task for good: F Prime code must not run past a failed assertion
    for (;;) {
        // Status discarded: nothing else can be done on a failed delay, and the
        // task must not run on
        (void)OS_TaskDelay(ASSERT_HOLD_DELAY_MS);
    }
}

void CfsSysLogAssertHook::printAssert(const CHAR* msg) {
    CfsSysLog::write(msg, static_cast<FwSizeType>(FW_ASSERT_TEXT_SIZE));
}

bool CfsSysLogAssertHook::getTaskIndex(FwSizeType& index) {
    osal_index_t osalIndex = 0;
    const int32 status = OS_ObjectIdToArrayIndex(OS_OBJECT_TYPE_OS_TASK, OS_TaskGetId(), &osalIndex);
    const bool known =
        (status == OS_SUCCESS) && (static_cast<FwSizeType>(osalIndex) < static_cast<FwSizeType>(OS_MAX_TASKS));
    if (known) {
        index = static_cast<FwSizeType>(osalIndex);
    }
    return known;
}

bool CfsSysLogAssertHook::isCoreTask() {
    CFE_ES_AppId_t appId = CFE_ES_APPID_UNDEFINED;
    bool core = false;
    if (CFE_ES_GetAppID(&appId) == CFE_SUCCESS) {
        CFE_ES_AppInfo_t appInfo = {};
        if (CFE_ES_GetAppInfo(&appInfo, appId) == CFE_SUCCESS) {
            core = (appInfo.Type == CFE_ES_AppType_CORE);
        }
    }
    return core;
}

}  // namespace FPrimeCfs
