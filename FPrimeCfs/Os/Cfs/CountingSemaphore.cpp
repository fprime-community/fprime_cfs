// ======================================================================
// \title FPrimeCfs/Os/Cfs/CountingSemaphore.cpp
// \brief OSAL counting semaphore implementation of Os::CountingSemaphore
// ======================================================================
#include "FPrimeCfs/Os/Cfs/CountingSemaphore.hpp"
#include <limits>
#include "FPrimeCfs/Os/Cfs/Osal.hpp"
#include "Fw/Types/Assert.hpp"

namespace Os {
namespace Cfs {
namespace CountingSemaphore {

//! \brief map an OSAL counting semaphore status to an Os::CountingSemaphore status
static CfsCountingSemaphore::Status map_status(int32 status) {
    CfsCountingSemaphore::Status mapped = CfsCountingSemaphore::Status::ERROR_OTHER;
    if (status == OS_SUCCESS) {
        mapped = CfsCountingSemaphore::Status::OP_OK;
    } else if (status == OS_SEM_TIMEOUT) {
        mapped = CfsCountingSemaphore::Status::ERROR_TIMEOUT;
    }
    return mapped;
}

CfsCountingSemaphore::CfsCountingSemaphore(U32 initial_count) {
    osal_id_t id = OS_ObjectIdFromInteger(0);
    int32 status = OS_ERR_NAME_TAKEN;
    for (U32 attempt = 0; (attempt < createNameAttempts(OS_MAX_COUNT_SEMAPHORES)) && (status == OS_ERR_NAME_TAKEN);
         attempt++) {
        char name[OS_MAX_API_NAME];
        makeObjectName("FpSem_", name);
        status = OS_CountSemCreate(&id, name, initial_count, 0);
    }
    // Fails when OSAL is not initialized or OSAL_CONFIG_MAX_COUNT_SEMAPHORES is too small
    FW_ASSERT(status == OS_SUCCESS, static_cast<FwAssertArgType>(status));
    this->m_handle.m_id = static_cast<U32>(OS_ObjectIdToInteger(id));
}

CfsCountingSemaphore::~CfsCountingSemaphore() {
    // Not asserted: at process exit OSAL may already be shut down and refuses the call
    (void)OS_CountSemDelete(OS_ObjectIdFromInteger(this->m_handle.m_id));
}

CfsCountingSemaphore::Status CfsCountingSemaphore::wait() {
    return map_status(OS_CountSemTake(OS_ObjectIdFromInteger(this->m_handle.m_id)));
}

CfsCountingSemaphore::Status CfsCountingSemaphore::waitTimeout(const Fw::TimeInterval& interval) {
    // Round up to whole milliseconds so the wait is never shorter than requested
    const U64 milliseconds =
        (static_cast<U64>(interval.getSeconds()) * 1000U) + ((static_cast<U64>(interval.getUSeconds()) + 999U) / 1000U);
    if (milliseconds > std::numeric_limits<uint32>::max()) {
        return Status::ERROR_INVALID;
    }
    return map_status(
        OS_CountSemTimedWait(OS_ObjectIdFromInteger(this->m_handle.m_id), static_cast<uint32>(milliseconds)));
}

CfsCountingSemaphore::Status CfsCountingSemaphore::tryWait() {
    return map_status(OS_CountSemTimedWait(OS_ObjectIdFromInteger(this->m_handle.m_id), 0));
}

CfsCountingSemaphore::Status CfsCountingSemaphore::post() {
    return map_status(OS_CountSemGive(OS_ObjectIdFromInteger(this->m_handle.m_id)));
}

CountingSemaphoreHandle* CfsCountingSemaphore::getHandle() {
    return &this->m_handle;
}

}  // namespace CountingSemaphore
}  // namespace Cfs
}  // namespace Os
