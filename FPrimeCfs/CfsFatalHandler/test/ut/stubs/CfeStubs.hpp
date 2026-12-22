// ======================================================================
// \title  CfeStubs.hpp
// \brief  Test control interface for the cFE/OSAL stubs used by the
//         CfsFatalHandler unit tests
// ======================================================================

#ifndef FPrimeCfs_CfsFatalHandler_CfeStubs_HPP
#define FPrimeCfs_CfsFatalHandler_CfeStubs_HPP

#include <csetjmp>
#include <string>
#include <vector>

extern "C" {
#include "cfe.h"
}

namespace CfeStub {

//! One recorded cFE/OSAL call
struct Call {
    enum Kind { WRITE_TO_SYS_LOG, TASK_DELAY, EXIT_APP, GET_APP_ID, GET_APP_INFO };
    Kind kind;         //!< Which function was called
    uint32 value;      //!< Delay in ms, exit status or application ID; 0 otherwise
    std::string text;  //!< Formatted system-log text; empty otherwise
};

//! What the CFE_ES_ExitApp stub does after recording the call
enum class ExitAppMode {
    DOES_NOT_RETURN,  //!< As ES does for a task of an external application: leaves
                      //!< through escape
    RETURNS           //!< As ES does for a core application task or an unknown task
};

struct State {
    std::vector<Call> calls;          //!< Every stub call, in order
    ExitAppMode exitAppMode;          //!< Behavior of CFE_ES_ExitApp
    CFE_Status_t writeStatus;         //!< Return value of CFE_ES_WriteToSysLog
    int32 taskDelayStatus;            //!< Return value of OS_TaskDelay
    CFE_Status_t getAppIdStatus;      //!< Return value of CFE_ES_GetAppID
    CFE_Status_t getAppInfoStatus;    //!< Return value of CFE_ES_GetAppInfo
    CFE_ES_AppId_t appId;             //!< Application ID reported by CFE_ES_GetAppID
    uint32 appType;                   //!< Application type reported by CFE_ES_GetAppInfo
    unsigned int holdDelaysToEscape;  //!< OS_TaskDelay calls after CFE_ES_ExitApp
                                      //!< before leaving through escape
    unsigned int delaysAfterExit;     //!< OS_TaskDelay calls recorded after CFE_ES_ExitApp
    std::jmp_buf escape;              //!< Set by the test with setjmp before invoking the handler
};

//! Access the stub state
State& state();

//! Reset the stub state: empty call log, CFE_ES_ExitApp does not return,
//! every status is success, the calling task belongs to an external application
void reset();

}  // namespace CfeStub

#endif
