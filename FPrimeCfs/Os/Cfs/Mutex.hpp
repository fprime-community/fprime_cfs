// ======================================================================
// \title FPrimeCfs/Os/Cfs/Mutex.hpp
// \brief OSAL mutex implementation of Os::Mutex
// ======================================================================
#ifndef FPRIMECFS_OS_CFS_MUTEX_HPP
#define FPRIMECFS_OS_CFS_MUTEX_HPP

#include <Os/Interfaces/MutexInterface.hpp>

namespace Os {
namespace Cfs {
namespace Mutex {

//! \brief handle of an OSAL mutex
struct CfsMutexHandle : public MutexHandle {
    U32 m_id = 0;  //!< OSAL object id of the mutex, as an integer
};

//! \brief Os::Mutex implemented as an OSAL mutex (OS_MutSem*)
//!
//! The OSAL mutex is created in the constructor, so OSAL must be initialized before
//! any object of this class is constructed.
class CfsMutex : public MutexInterface {
  public:
    //! \brief constructor: creates the OSAL mutex; asserts when OSAL cannot create it
    CfsMutex();

    //! \brief destructor: deletes the OSAL mutex
    ~CfsMutex() override;

    CfsMutex(const CfsMutex& other) = delete;
    CfsMutex& operator=(const CfsMutex& other) = delete;

    //! \brief return the underlying mutex handle (implementation specific)
    //! \return internal mutex handle representation
    MutexHandle* getHandle() override;

    //! \brief lock the OSAL mutex
    //! \return OP_OK, or ERROR_OTHER when OS_MutSemTake fails
    Status take() override;

    //! \brief unlock the OSAL mutex
    //! \return OP_OK, or ERROR_OTHER when OS_MutSemGive fails
    Status release() override;

  private:
    CfsMutexHandle m_handle;  //!< OSAL mutex handle
};

}  // namespace Mutex
}  // namespace Cfs
}  // namespace Os
#endif
