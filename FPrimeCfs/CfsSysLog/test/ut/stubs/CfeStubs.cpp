// ======================================================================
// \title  CfeStubs.cpp
// \brief  Recording cFE ES stub used by the CfsSysLog unit tests
// ======================================================================
#include "CfeStubs.hpp"

#include <cstdarg>
#include <cstdio>
#include <mutex>

namespace CfeStub {

namespace {
std::mutex s_mutex;
State s_state;
thread_local osal_id_t t_taskId = 1;
} // namespace

void reset() {
  std::lock_guard<std::mutex> lock(s_mutex);
  s_state = State();
  s_state.writeStatus = CFE_SUCCESS;
  t_taskId = 1;
}

State get() {
  std::lock_guard<std::mutex> lock(s_mutex);
  return s_state;
}

void set(const State &state) {
  std::lock_guard<std::mutex> lock(s_mutex);
  s_state = state;
}

void setTaskId(osal_id_t id) { t_taskId = id; }

} // namespace CfeStub

extern "C" CFE_Status_t CFE_ES_WriteToSysLog(const char *SpecStringPtr, ...) {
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
