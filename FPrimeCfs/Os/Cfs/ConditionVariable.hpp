// ======================================================================
// \title FPrimeCfs/Os/Cfs/ConditionVariable.hpp
// \brief OSAL condition variable implementation of Os::ConditionVariable
// ======================================================================
#ifndef FPRIMECFS_OS_CFS_CONDITIONVARIABLE_HPP
#define FPRIMECFS_OS_CFS_CONDITIONVARIABLE_HPP

#include <Os/Interfaces/ConditionVariableInterface.hpp>

namespace Os {
namespace Cfs {
namespace Mutex {

//! \brief handle of an OSAL condition variable
struct CfsConditionVariableHandle : public ConditionVariableHandle {
    U32 m_id = 0;  //!< OSAL object id of the condition variable, as an integer
};

//! \brief Os::ConditionVariable implemented as an OSAL condition variable (OS_CondVar*)
//!
//! An OSAL condition variable carries its own internal lock and cannot wait on a caller's mutex.
//! `pend` therefore takes the internal lock before it releases the caller's mutex, and `notify`
//! and `notifyAll` signal under the internal lock. A task that changes the awaited state under
//! the caller's mutex and then notifies cannot signal before the pending task is waiting.
//!
//! The OSAL condition variable is created in the constructor, so OSAL must be initialized before
//! any object of this class is constructed.
class CfsConditionVariable : public ConditionVariableInterface {
  public:
    //! \brief constructor: creates the OSAL condition variable; asserts when OSAL cannot create it
    CfsConditionVariable();

    //! \brief destructor: deletes the OSAL condition variable
    ~CfsConditionVariable() override;

    CfsConditionVariable(const CfsConditionVariable& other) = delete;
    ConditionVariableInterface& operator=(const ConditionVariableInterface& other) override = delete;

    //! \brief release the mutex, wait for a notification, then take the mutex again
    //!
    //! The caller must hold `mutex` exactly once. On every return the internal OSAL lock is
    //! released. When this returns ERROR_OTHER the caller may not hold `mutex`.
    //!
    //! \param mutex: mutex held by the caller
    //! \return OP_OK, or ERROR_OTHER when an OSAL call or a mutex call fails
    Status pend(Os::Mutex& mutex) override;

    //! \brief wake one pending task; asserts when an OSAL call fails
    void notify() override;

    //! \brief wake every pending task; asserts when an OSAL call fails
    void notifyAll() override;

    //! \brief return the underlying condition variable handle (implementation specific)
    //! \return internal handle representation
    ConditionVariableHandle* getHandle() override;

  private:
    CfsConditionVariableHandle m_handle;  //!< OSAL condition variable handle
};

}  // namespace Mutex
}  // namespace Cfs
}  // namespace Os
#endif
