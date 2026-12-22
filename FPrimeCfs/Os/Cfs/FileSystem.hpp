// ======================================================================
// \title FPrimeCfs/Os/Cfs/FileSystem.hpp
// \brief OSAL file system implementation of Os::FileSystem
// ======================================================================
#ifndef FPRIMECFS_OS_CFS_FILESYSTEM_HPP
#define FPRIMECFS_OS_CFS_FILESYSTEM_HPP

#include <Os/Interfaces/FileSystemInterface.hpp>

namespace Os {
namespace Cfs {
namespace FileSystem {

//! \brief handle of the OSAL file system; OSAL needs no per-object state
struct CfsFileSystemHandle : public FileSystemHandle {};

//! \brief Os::FileSystem implemented on the OSAL file system calls
//!
//! Paths are OSAL virtual paths (for example `/cf/file.txt`).
class CfsFileSystem : public FileSystemInterface {
  public:
    //! \brief constructor
    CfsFileSystem() = default;

    //! \brief destructor
    ~CfsFileSystem() override = default;

    //! \brief remove an empty directory
    //! \param path: OSAL virtual path
    //! \return status of the operation
    Status _removeDirectory(const char* path) override;

    //! \brief remove a file; a directory is refused with IS_DIR
    //! \param path: OSAL virtual path
    //! \return status of the operation
    Status _removeFile(const char* path) override;

    //! \brief rename a path
    //! \param sourcePath: OSAL virtual path to rename
    //! \param destPath: new OSAL virtual path
    //! \return status of the operation; EXDEV_ERROR when the rename fails and the paths
    //!         are on different OSAL volumes
    Status _rename(const char* sourcePath, const char* destPath) override;

    //! \brief total and free bytes of the OSAL volume holding the path
    //! \param path: OSAL virtual path
    //! \param totalBytes: (output) size of the volume
    //! \param freeBytes: (output) free bytes of the volume
    //! \return status of the operation
    Status _getFreeSpace(const char* path, FwSizeType& totalBytes, FwSizeType& freeBytes) override;

    //! \brief type of a path; OSAL reports directories only, so any other existing path is FILE
    //! \param path: OSAL virtual path
    //! \param pathType: (output) FILE, DIRECTORY or NOT_EXIST
    //! \return status of the operation
    Status _getPathType(const char* path, PathType& pathType) override;

    //! \brief not supported: OSAL has no working directory
    //! \param path: not used
    //! \param bufferSize: not used
    //! \return NOT_SUPPORTED
    Status _getWorkingDirectory(char* path, FwSizeType bufferSize) override;

    //! \brief not supported: OSAL has no working directory
    //! \param path: not used
    //! \return NOT_SUPPORTED
    Status _changeWorkingDirectory(const char* path) override;

    //! \brief return the underlying handle (implementation specific)
    //! \return internal handle representation
    FileSystemHandle* getHandle() override;

  private:
    CfsFileSystemHandle m_handle;  //!< file system handle
};

}  // namespace FileSystem
}  // namespace Cfs
}  // namespace Os
#endif
