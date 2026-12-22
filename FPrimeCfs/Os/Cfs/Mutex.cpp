// ======================================================================
// \title FPrimeCfs/Os/Cfs/Mutex.cpp
// \brief OSAL mutex implementation of Os::Mutex
// ======================================================================
#include "FPrimeCfs/Os/Cfs/Mutex.hpp"
#include "FPrimeCfs/Os/Cfs/Osal.hpp"
#include "Fw/Types/Assert.hpp"

namespace Os {
namespace Cfs {
namespace Mutex {

CfsMutex::CfsMutex() {
    osal_id_t id = OS_ObjectIdFromInteger(0);
    int32 status = OS_ERR_NAME_TAKEN;
    for (U32 attempt = 0; (attempt < createNameAttempts(OS_MAX_MUTEXES)) && (status == OS_ERR_NAME_TAKEN); attempt++) {
        char name[OS_MAX_API_NAME];
        makeObjectName("FpMut_", name);
        status = OS_MutSemCreate(&id, name, 0);
    }
    // Fails when OSAL is not initialized or OSAL_CONFIG_MAX_MUTEXES is too small
    FW_ASSERT(status == OS_SUCCESS, static_cast<FwAssertArgType>(status));
    this->m_handle.m_id = static_cast<U32>(OS_ObjectIdToInteger(id));
}

CfsMutex::~CfsMutex() {
    // Not asserted: at process exit OSAL may already be shut down and refuses the call
    (void)OS_MutSemDelete(OS_ObjectIdFromInteger(this->m_handle.m_id));
}

MutexHandle* CfsMutex::getHandle() {
    return &this->m_handle;
}

CfsMutex::Status CfsMutex::take() {
    const int32 status = OS_MutSemTake(OS_ObjectIdFromInteger(this->m_handle.m_id));
    return (status == OS_SUCCESS) ? Status::OP_OK : Status::ERROR_OTHER;
}

CfsMutex::Status CfsMutex::release() {
    const int32 status = OS_MutSemGive(OS_ObjectIdFromInteger(this->m_handle.m_id));
    return (status == OS_SUCCESS) ? Status::OP_OK : Status::ERROR_OTHER;
}

}  // namespace Mutex
}  // namespace Cfs
}  // namespace Os
