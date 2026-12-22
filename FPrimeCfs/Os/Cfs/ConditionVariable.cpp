// ======================================================================
// \title FPrimeCfs/Os/Cfs/ConditionVariable.cpp
// \brief OSAL condition variable implementation of Os::ConditionVariable
// ======================================================================
#include "FPrimeCfs/Os/Cfs/ConditionVariable.hpp"
#include "FPrimeCfs/Os/Cfs/Osal.hpp"
#include "Fw/Types/Assert.hpp"
#include "Os/Mutex.hpp"

namespace Os {
namespace Cfs {
namespace Mutex {

CfsConditionVariable::CfsConditionVariable() {
    osal_id_t id = OS_ObjectIdFromInteger(0);
    int32 status = OS_ERR_NAME_TAKEN;
    for (U32 attempt = 0; (attempt < createNameAttempts(OS_MAX_CONDVARS)) && (status == OS_ERR_NAME_TAKEN); attempt++) {
        char name[OS_MAX_API_NAME];
        makeObjectName("FpCnd_", name);
        status = OS_CondVarCreate(&id, name, 0);
    }
    // Fails when OSAL is not initialized or OSAL_CONFIG_MAX_CONDVARS is too small
    FW_ASSERT(status == OS_SUCCESS, static_cast<FwAssertArgType>(status));
    this->m_handle.m_id = static_cast<U32>(OS_ObjectIdToInteger(id));
}

CfsConditionVariable::~CfsConditionVariable() {
    // Not asserted: at process exit OSAL may already be shut down and refuses the call
    (void)OS_CondVarDelete(OS_ObjectIdFromInteger(this->m_handle.m_id));
}

CfsConditionVariable::Status CfsConditionVariable::pend(Os::Mutex& mutex) {
    const osal_id_t id = OS_ObjectIdFromInteger(this->m_handle.m_id);
    // Take the internal lock while still holding the caller's mutex: a notifier that changes the
    // awaited state under that mutex then blocks in notify() until this task is waiting
    if (OS_CondVarLock(id) != OS_SUCCESS) {
        return Status::ERROR_OTHER;
    }
    if (mutex.release() != Os::Mutex::Status::OP_OK) {
        (void)OS_CondVarUnlock(id);
        return Status::ERROR_OTHER;
    }
    const int32 wait_status = OS_CondVarWait(id);
    const int32 unlock_status = OS_CondVarUnlock(id);
    // The internal lock is released before the mutex is taken, so the lock order is always
    // mutex then internal lock
    const Os::Mutex::Status take_status = mutex.take();
    const bool ok =
        (wait_status == OS_SUCCESS) && (unlock_status == OS_SUCCESS) && (take_status == Os::Mutex::Status::OP_OK);
    return ok ? Status::OP_OK : Status::ERROR_OTHER;
}

void CfsConditionVariable::notify() {
    const osal_id_t id = OS_ObjectIdFromInteger(this->m_handle.m_id);
    int32 status = OS_CondVarLock(id);
    FW_ASSERT(status == OS_SUCCESS, static_cast<FwAssertArgType>(status));
    const int32 signal_status = OS_CondVarSignal(id);
    status = OS_CondVarUnlock(id);
    FW_ASSERT(signal_status == OS_SUCCESS, static_cast<FwAssertArgType>(signal_status));
    FW_ASSERT(status == OS_SUCCESS, static_cast<FwAssertArgType>(status));
}

void CfsConditionVariable::notifyAll() {
    const osal_id_t id = OS_ObjectIdFromInteger(this->m_handle.m_id);
    int32 status = OS_CondVarLock(id);
    FW_ASSERT(status == OS_SUCCESS, static_cast<FwAssertArgType>(status));
    const int32 signal_status = OS_CondVarBroadcast(id);
    status = OS_CondVarUnlock(id);
    FW_ASSERT(signal_status == OS_SUCCESS, static_cast<FwAssertArgType>(signal_status));
    FW_ASSERT(status == OS_SUCCESS, static_cast<FwAssertArgType>(status));
}

ConditionVariableHandle* CfsConditionVariable::getHandle() {
    return &this->m_handle;
}

}  // namespace Mutex
}  // namespace Cfs
}  // namespace Os
