// ======================================================================
// \title  CfeStubs.hpp
// \brief  Recording cFE ES stub used by the CfsSysLog unit tests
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
  osal_id_t task;   //!< Stub task ID of the calling thread
  std::string spec; //!< Format specification passed
  std::string text; //!< Text cFE would store: the specification formatted with
                    //!< its arguments
};

//! Calls recorded and values returned; guarded by an internal mutex
struct State {
  std::vector<Entry> entries; //!< CFE_ES_WriteToSysLog calls, in order
  CFE_Status_t writeStatus;   //!< Returned by CFE_ES_WriteToSysLog
};

//! Reset the recorded calls and return values
void reset();
//! Copy of the state
State get();
//! Set the values under the lock
void set(const State &state);
//! Set the stub task ID of the calling thread
void setTaskId(osal_id_t id);

} // namespace CfeStub

#endif
