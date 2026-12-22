// ======================================================================
// \title  CfeStubs.hpp
// \brief  Recording cFE ES/OSAL stubs used by the CfsSysLog unit tests
// ======================================================================
#ifndef FPRIME_CFS_CFSSYSLOG_UT_CFE_STUBS_HPP
#define FPRIME_CFS_CFSSYSLOG_UT_CFE_STUBS_HPP

#include <string>
#include <vector>

extern "C" {
#include "cfe.h"
}

namespace CfeStub {

//! One CFE_ES_WriteToSysLog call
struct Entry {
    osal_id_t task;    //!< Stub task ID of the calling thread
    std::string spec;  //!< Format specification passed
    std::string text;  //!< Text cFE would store: the specification formatted with
                       //!< its arguments
};

//! Calls recorded and values returned; guarded by an internal mutex
struct State {
    std::vector<Entry> entries;         //!< CFE_ES_WriteToSysLog calls, in order
    CFE_Status_t writeStatus;           //!< Returned by CFE_ES_WriteToSysLog
    std::vector<uint32> exitStatuses;   //!< CFE_ES_ExitApp arguments, in order
    std::vector<size_t> entriesAtExit;  //!< Entries recorded when each CFE_ES_ExitApp call arrived
    CFE_Status_t getAppIdStatus;        //!< Returned by CFE_ES_GetAppID
    CFE_Status_t getAppInfoStatus;      //!< Returned by CFE_ES_GetAppInfo
    uint32 appType;                     //!< Application type reported by CFE_ES_GetAppInfo
    int32 indexStatus;                  //!< Returned by OS_ObjectIdToArrayIndex
    std::vector<uint32> delays;         //!< OS_TaskDelay arguments, in order
    uint32 delaysBeforeThreadExit;      //!< OS_TaskDelay ends the calling thread at
                                        //!< this many calls
};

//! Reset the recorded calls and return values
void reset();
//! Copy of the state
State get();
//! Set the values under the lock
void set(const State& state);
//! Set the stub task ID of the calling thread; the array index is the ID minus
//! 1
void setTaskId(osal_id_t id);

}  // namespace CfeStub

#endif
