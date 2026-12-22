// ======================================================================
// \title  CfsFatalHandler.cpp
// \brief  cpp file for CfsFatalHandler component implementation class
// ======================================================================

#include "FPrimeCfs/CfsFatalHandler/CfsFatalHandler.hpp"
#include <cinttypes>
#include "FPrimeCfs/CfsSysLog/CfsSysLog.hpp"
#include "Fw/Types/String.hpp"

// Some cFE versions (e.g. draco) use compound literals in inline functions,
// which is a GCC extension when compiled as C++
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
extern "C" {
#include "cfe.h"  // for CFE_ES_ExitApp, OS_TaskDelay
}
#pragma GCC diagnostic pop

namespace FPrimeCfs {

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

CfsFatalHandler ::CfsFatalHandler(const char* const compName) : CfsFatalHandlerComponentBase(compName) {}

CfsFatalHandler ::~CfsFatalHandler() {}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

void CfsFatalHandler ::FatalReceive_handler(FwIndexType portNum, FwEventIdType Id) {
    // No status below is acted on: the application is already being stopped
    // for a FATAL, and no assertion may be raised from the FATAL handler.
    Fw::String message;
    (void)message.format("CfsFatalHandler: FATAL 0x%" PRIx64 " handled; requesting ES exit\n", static_cast<U64>(Id));
    CfsFatalHandler::writeSysLog(message);
    (void)OS_TaskDelay(CFS_FATAL_HANDLER_EXIT_DELAY_MS);

    // Does not return for a task of an external application: ES holds the
    // calling task until it deletes the application.
    CFE_ES_ExitApp(CFE_ES_RunStatus_APP_ERROR);

    (void)message.format("CfsFatalHandler: FATAL 0x%" PRIx64 ": CFE_ES_ExitApp returned\n", static_cast<U64>(Id));
    CfsFatalHandler::writeSysLog(message);
    if (CfsFatalHandler::callerIsHostingApplicationTask()) {
        // Intentionally unbounded: this task must not run application code again
        while (true) {
            (void)OS_TaskDelay(CFS_FATAL_HANDLER_HOLD_DELAY_MS);
        }
    }
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

void CfsFatalHandler ::writeSysLog(const Fw::ConstStringBase& message) {
    FPrimeCfs::CfsSysLog::write(message);
}

bool CfsFatalHandler ::callerIsHostingApplicationTask() {
    bool isHostingApplicationTask = false;
    CFE_ES_AppId_t appId = {};
    if (CFE_ES_GetAppID(&appId) == CFE_SUCCESS) {
        CFE_ES_AppInfo_t appInfo = {};
        if (CFE_ES_GetAppInfo(&appInfo, appId) == CFE_SUCCESS) {
            // ES returns from CFE_ES_ExitApp for a core application task; the
            // hosting application is always an external one
            isHostingApplicationTask = (appInfo.Type == CFE_ES_AppType_EXTERNAL);
        }
    }
    return isHostingApplicationTask;
}

}  // namespace FPrimeCfs
