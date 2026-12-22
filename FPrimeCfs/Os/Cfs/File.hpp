// ======================================================================
// \title FPrimeCfs/Os/Cfs/File.hpp
// \brief OSAL file implementation of Os::File
// ======================================================================
#ifndef FPRIMECFS_OS_CFS_FILE_HPP
#define FPRIMECFS_OS_CFS_FILE_HPP

#include <Os/Interfaces/FileInterface.hpp>

namespace Os {
namespace Cfs {
namespace File {

//! \brief handle of an OSAL file
struct CfsFileHandle : public FileHandle {
    U32 m_id = 0;         //!< OSAL object id of the open file, as an integer
    U32 m_use = 0;        //!< use count of the OSAL table slot from the open
    bool m_open = false;  //!< true until this handle is closed
};

//! \brief Os::File implemented on OSAL files (OS_OpenCreate, OS_read, ...)
//!
//! Paths are OSAL virtual paths (for example `/cf/file.txt`). File offsets are limited to
//! the range of a signed 32 bit integer, the range OS_lseek reports.
class CfsFile : public FileInterface {
  public:
    //! \brief constructor
    CfsFile() = default;

    //! \brief copy constructor: the copy refers to the same OSAL file until either is closed
    CfsFile(const CfsFile& other) = default;

    //! \brief assignment operator: the copy refers to the same OSAL file until either is closed
    CfsFile& operator=(const CfsFile& other) = default;

    //! \brief destructor
    ~CfsFile() override = default;

    //! \brief open or create a file at an OSAL virtual path
    //!
    //! OPEN_SYNC_WRITE returns NOT_SUPPORTED without opening or creating a file. OPEN_CREATE
    //! without overwrite checks for the path before creating it; the check and the creation
    //! are separate OSAL calls. OPEN_APPEND positions the file at its end when it is opened.
    //!
    //! \param path: OSAL virtual path
    //! \param mode: open mode
    //! \param overwrite: whether OPEN_CREATE may replace an existing file
    //! \return status of the open
    Status open(const char* path, Mode mode, OverwriteType overwrite) override;

    //! \brief close the OSAL file; does nothing when no file is open
    void close() override;

    //! \brief size of the open file in bytes; the position is unchanged
    //! \param size_result: (output) size
    //! \return status of the operation
    Status size(FwSizeType& size_result) override;

    //! \brief position of the open file
    //! \param position_result: (output) position
    //! \return status of the operation
    Status position(FwSizeType& position_result) override;

    //! \brief reserve `length` bytes at `offset` through OS_FileAllocate
    //! \param offset: start of the range
    //! \param length: length of the range
    //! \return status of the operation; BAD_SIZE when the range exceeds 32 bits
    Status preallocate(FwSizeType offset, FwSizeType length) override;

    //! \brief move the position
    //! \param offset: absolute position, or signed distance from the current position
    //! \param seekType: ABSOLUTE or RELATIVE
    //! \return status of the operation; BAD_SIZE when the offset exceeds 32 bits
    Status seek(FwSignedSizeType offset, SeekType seekType) override;

    //! \brief returns OP_OK without forcing data to the device: OSAL has no file sync call
    //! \return OP_OK
    Status flush() override;

    //! \brief read up to `size` bytes
    //! \param buffer: destination
    //! \param size: (input) bytes requested, (output) bytes read
    //! \param wait: WAIT repeats the read until `size` bytes are read or the file ends
    //! \return status of the operation
    Status read(U8* buffer, FwSizeType& size, WaitType wait) override;

    //! \brief write `size` bytes
    //! \param buffer: source
    //! \param size: (input) bytes to write, (output) bytes written
    //! \param wait: not used: OSAL has no file sync call
    //! \return status of the operation; NO_SPACE when OSAL accepts no more bytes
    Status write(const U8* buffer, FwSizeType& size, WaitType wait) override;

    //! \brief return the underlying file handle (implementation specific)
    //! \return internal handle representation
    FileHandle* getHandle() override;

  private:
    CfsFileHandle m_handle;  //!< OSAL file handle
};

}  // namespace File
}  // namespace Cfs
}  // namespace Os
#endif
