// ======================================================================
// \title FPrimeCfs/Os/Cfs/Directory.hpp
// \brief OSAL directory implementation of Os::Directory
// ======================================================================
#ifndef FPRIMECFS_OS_CFS_DIRECTORY_HPP
#define FPRIMECFS_OS_CFS_DIRECTORY_HPP

#include <Os/Interfaces/DirectoryInterface.hpp>

namespace Os {
namespace Cfs {
namespace Directory {

//! \brief handle of an OSAL directory
struct CfsDirectoryHandle : public DirectoryHandle {
    U32 m_id = 0;         //!< OSAL object id of the open directory, as an integer
    bool m_open = false;  //!< true while m_id names an open OSAL directory
};

//! \brief Os::Directory implemented on OSAL directories (OS_DirectoryOpen, ...)
//!
//! Paths are OSAL virtual paths (for example `/cf/dir`).
class CfsDirectory : public DirectoryInterface {
  public:
    //! \brief constructor
    CfsDirectory() = default;

    //! \brief destructor
    ~CfsDirectory() override = default;

    //! \brief return the underlying directory handle (implementation specific)
    //! \return internal handle representation
    DirectoryHandle* getHandle() override;

    //! \brief open a directory, creating it first when the mode requests
    //!
    //! CREATE_EXCLUSIVE checks for the path before creating it; the check and the creation
    //! are separate OSAL calls.
    //!
    //! \param path: OSAL virtual path
    //! \param mode: READ, CREATE_IF_MISSING or CREATE_EXCLUSIVE
    //! \return status of the open
    Status open(const char* path, OpenMode mode) override;

    //! \brief restart reading at the first entry
    //! \return status of the operation
    Status rewind() override;

    //! \brief read the next entry name, skipping `.` and `..`
    //! \param fileNameBuffer: (output) entry name, truncated to the buffer
    //! \param buffSize: size of the buffer
    //! \return OP_OK, or NO_MORE_FILES when no entry remains
    Status read(char* fileNameBuffer, FwSizeType buffSize) override;

    //! \brief close the OSAL directory; does nothing when no directory is open
    void close() override;

  private:
    CfsDirectoryHandle m_handle;  //!< OSAL directory handle
};

}  // namespace Directory
}  // namespace Cfs
}  // namespace Os
#endif
