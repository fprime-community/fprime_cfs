// ======================================================================
// \title FPrimeCfs/Os/Cfs/CountingSemaphore.hpp
// \brief OSAL counting semaphore implementation of Os::CountingSemaphore
// ======================================================================
#ifndef FPRIMECFS_OS_CFS_COUNTINGSEMAPHORE_HPP
#define FPRIMECFS_OS_CFS_COUNTINGSEMAPHORE_HPP

#include <Os/Interfaces/CountingSemaphoreInterface.hpp>

namespace Os {
namespace Cfs {
namespace CountingSemaphore {

//! \brief handle of an OSAL counting semaphore
struct CfsCountingSemaphoreHandle : public CountingSemaphoreHandle {
    U32 m_id = 0;  //!< OSAL object id of the semaphore, as an integer
};

//! \brief Os::CountingSemaphore implemented as an OSAL counting semaphore (OS_CountSem*)
//!
//! The OSAL semaphore is created in the constructor, so OSAL must be initialized before
//! any object of this class is constructed.
class CfsCountingSemaphore : public CountingSemaphoreInterface {
  public:
    //! \brief constructor: creates the OSAL semaphore; asserts when OSAL cannot create it
    //! \param initial_count: initial count of the semaphore
    explicit CfsCountingSemaphore(U32 initial_count);

    //! \brief destructor: deletes the OSAL semaphore
    ~CfsCountingSemaphore() override;

    CfsCountingSemaphore(const CfsCountingSemaphore& other) = delete;
    CfsCountingSemaphore& operator=(const CfsCountingSemaphore& other) = delete;

    //! \brief block until the count is above zero, then decrement it
    //! \return OP_OK, or ERROR_OTHER when OS_CountSemTake fails
    Status wait() override;

    //! \brief wait as `wait` does, for at most the interval rounded up to whole milliseconds
    //! \param interval: relative timeout
    //! \return OP_OK, ERROR_TIMEOUT when the interval expires, ERROR_INVALID when the interval
    //!         exceeds the OSAL millisecond range, or ERROR_OTHER when OS_CountSemTimedWait fails
    Status waitTimeout(const Fw::TimeInterval& interval) override;

    //! \brief decrement the count when it is above zero, without blocking
    //! \return OP_OK, ERROR_TIMEOUT when the count is zero, or ERROR_OTHER when OSAL fails
    Status tryWait() override;

    //! \brief increment the count
    //! \return OP_OK, or ERROR_OTHER when OS_CountSemGive fails
    Status post() override;

    //! \brief return the underlying semaphore handle (implementation specific)
    //! \return internal handle representation
    CountingSemaphoreHandle* getHandle() override;

  private:
    CfsCountingSemaphoreHandle m_handle;  //!< OSAL semaphore handle
};

}  // namespace CountingSemaphore
}  // namespace Cfs
}  // namespace Os
#endif
