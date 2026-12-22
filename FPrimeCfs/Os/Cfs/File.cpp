// ======================================================================
// \title FPrimeCfs/Os/Cfs/File.cpp
// \brief OSAL file implementation of Os::File
// ======================================================================
#include "FPrimeCfs/Os/Cfs/File.hpp"
#include <limits>
#include "FPrimeCfs/Os/Cfs/Osal.hpp"
#include "Fw/Types/Assert.hpp"

namespace Os {
namespace Cfs {
namespace File {

//! Largest offset OS_lseek can report
static constexpr FwSizeType MAX_OFFSET = static_cast<FwSizeType>(std::numeric_limits<int32>::max());
//! Largest size one OS_read or OS_write accepts: OSAL requires a size below UINT32_MAX / 2
static constexpr FwSizeType MAX_TRANSFER = static_cast<FwSizeType>(std::numeric_limits<int32>::max()) - 1;

//! \brief map a failed OSAL file call to an Os::File status (SDD Table 1, rows without a probe)
static CfsFile::Status map_status(int32 status) {
    CfsFile::Status mapped = CfsFile::Status::OTHER_ERROR;
    switch (status) {
        case OS_SUCCESS:
            mapped = CfsFile::Status::OP_OK;
            break;
        case OS_ERR_NO_FREE_IDS:
            mapped = CfsFile::Status::NO_MORE_RESOURCES;
            break;
        case OS_ERR_INVALID_ID:
            mapped = CfsFile::Status::NOT_OPENED;
            break;
        case OS_FS_ERR_PATH_TOO_LONG:
        case OS_FS_ERR_NAME_TOO_LONG:
        case OS_FS_ERR_PATH_INVALID:
        case OS_INVALID_POINTER:
        case OS_ERR_INVALID_SIZE:
        case OS_ERR_INVALID_ARGUMENT:
            mapped = CfsFile::Status::INVALID_ARGUMENT;
            break;
        case OS_ERR_OPERATION_NOT_SUPPORTED:
        case OS_ERR_NOT_IMPLEMENTED:
            mapped = CfsFile::Status::NOT_SUPPORTED;
            break;
        case OS_ERR_OUTPUT_TOO_LARGE:
            mapped = CfsFile::Status::NO_SPACE;
            break;
        default:
            break;
    }
    return mapped;
}

//! \brief true while the handle names the OSAL file it opened: no copy of it was closed
static bool is_current(const CfsFileHandle& handle) {
    U32 use = 0;
    return handle.m_open && fileSlotUse(handle.m_id, use) && (use == handle.m_use);
}

CfsFile::Status CfsFile::open(const char* path, Mode mode, OverwriteType overwrite) {
    FW_ASSERT(path != nullptr);
    int32 flags = OS_FILE_FLAG_NONE;
    int32 access = OS_READ_ONLY;
    switch (mode) {
        case OPEN_READ:
            break;
        case OPEN_WRITE:
        case OPEN_APPEND:
            flags = OS_FILE_FLAG_CREATE;
            access = OS_WRITE_ONLY;
            break;
        case OPEN_CREATE:
            flags = OS_FILE_FLAG_CREATE | OS_FILE_FLAG_TRUNCATE;
            access = OS_WRITE_ONLY;
            break;
        case OPEN_SYNC_WRITE:
            // OSAL has no synchronous-write flag
            return Status::NOT_SUPPORTED;
        default:
            FW_ASSERT(0, static_cast<FwAssertArgType>(mode));
            break;
    }
    // OSAL has no exclusive-create flag: look for the path first
    if ((mode == OPEN_CREATE) && (overwrite == OverwriteType::NO_OVERWRITE)) {
        const PathProbe probe = probePath(path);
        if ((probe == PathProbe::FILE) || (probe == PathProbe::DIRECTORY)) {
            return Status::FILE_EXISTS;
        }
    }
    osal_id_t id = OS_ObjectIdFromInteger(0);
    const int32 open_status = OS_OpenCreate(&id, path, flags, access);
    if (open_status == OS_ERROR) {
        // OSAL does not report the cause: only a missing path opened for reading is explained
        const bool missing = (mode == OPEN_READ) && (probePath(path) == PathProbe::MISSING);
        return missing ? Status::DOESNT_EXIST : Status::OTHER_ERROR;
    }
    if (open_status != OS_SUCCESS) {
        return map_status(open_status);
    }
    this->m_handle.m_id = static_cast<U32>(OS_ObjectIdToInteger(id));
    const bool has_slot = openFileSlot(this->m_handle.m_id, this->m_handle.m_use);
    FW_ASSERT(has_slot, static_cast<FwAssertArgType>(this->m_handle.m_id));
    this->m_handle.m_open = true;
    if (mode == OPEN_APPEND) {
        const int32 seek_status = OS_lseek(id, 0, OS_SEEK_END);
        if (seek_status < 0) {
            this->close();
            return map_status(seek_status);
        }
    }
    return Status::OP_OK;
}

void CfsFile::close() {
    if (this->m_handle.m_open) {
        // A copy of this handle, or OSAL itself, may have closed the file already
        if (retireFileSlot(this->m_handle.m_id, this->m_handle.m_use)) {
            (void)OS_close(OS_ObjectIdFromInteger(this->m_handle.m_id));
        }
        this->m_handle.m_open = false;
        this->m_handle.m_id = 0;
    }
}

CfsFile::Status CfsFile::size(FwSizeType& size_result) {
    size_result = 0;
    FwSizeType current_position = 0;
    Status status = this->position(current_position);
    if (status != Status::OP_OK) {
        return status;
    }
    const osal_id_t id = OS_ObjectIdFromInteger(this->m_handle.m_id);
    const int32 end = OS_lseek(id, 0, OS_SEEK_END);
    if (end < 0) {
        status = map_status(end);
    }
    // current_position came from OS_lseek, so it fits in osal_offset_t
    const int32 restored = OS_lseek(id, static_cast<osal_offset_t>(current_position), OS_SEEK_SET);
    if ((status == Status::OP_OK) && (restored < 0)) {
        status = map_status(restored);
    }
    if (status == Status::OP_OK) {
        size_result = static_cast<FwSizeType>(end);
    }
    return status;
}

CfsFile::Status CfsFile::position(FwSizeType& position_result) {
    position_result = 0;
    if (not is_current(this->m_handle)) {
        return Status::NOT_OPENED;
    }
    const int32 actual = OS_lseek(OS_ObjectIdFromInteger(this->m_handle.m_id), 0, OS_SEEK_CUR);
    if (actual < 0) {
        return map_status(actual);
    }
    position_result = static_cast<FwSizeType>(actual);
    return Status::OP_OK;
}

CfsFile::Status CfsFile::preallocate(FwSizeType offset, FwSizeType length) {
    if (not is_current(this->m_handle)) {
        return Status::NOT_OPENED;
    }
    // The range must end within the offsets OS_lseek can report
    if ((offset > MAX_OFFSET) || (length > MAX_OFFSET) || ((MAX_OFFSET - length) < offset)) {
        return Status::BAD_SIZE;
    }
    const int32 status = OS_FileAllocate(OS_ObjectIdFromInteger(this->m_handle.m_id),
                                         static_cast<osal_offset_t>(offset), static_cast<osal_offset_t>(length));
    return map_status(status);
}

CfsFile::Status CfsFile::seek(FwSignedSizeType offset, SeekType seekType) {
    if (not is_current(this->m_handle)) {
        return Status::NOT_OPENED;
    }
    // OS_lseek reports the new position as an int32, so larger positions cannot be confirmed
    if ((offset > static_cast<FwSignedSizeType>(MAX_OFFSET)) ||
        (offset < static_cast<FwSignedSizeType>(std::numeric_limits<int32>::min()))) {
        return Status::BAD_SIZE;
    }
    const int32 actual = OS_lseek(OS_ObjectIdFromInteger(this->m_handle.m_id), static_cast<osal_offset_t>(offset),
                                  (seekType == SeekType::ABSOLUTE) ? OS_SEEK_SET : OS_SEEK_CUR);
    if (actual < 0) {
        return map_status(actual);
    }
    if ((seekType == SeekType::ABSOLUTE) && (static_cast<FwSignedSizeType>(actual) != offset)) {
        return Status::OTHER_ERROR;
    }
    return Status::OP_OK;
}

CfsFile::Status CfsFile::flush() {
    return Status::OP_OK;
}

CfsFile::Status CfsFile::read(U8* buffer, FwSizeType& size, WaitType wait) {
    FW_ASSERT(buffer != nullptr);
    if (not is_current(this->m_handle)) {
        return Status::NOT_OPENED;
    }
    if (size > MAX_TRANSFER) {
        return Status::BAD_SIZE;
    }
    const osal_id_t id = OS_ObjectIdFromInteger(this->m_handle.m_id);
    Status status = Status::OP_OK;
    FwSizeType accumulated = 0;
    // Each iteration reads at least one byte or stops, so `size` iterations suffice
    for (FwSizeType i = 0; (i < size) && (accumulated < size); i++) {
        const int32 read_size = OS_read(id, &buffer[accumulated], static_cast<size_t>(size - accumulated));
        if (read_size < 0) {
            status = map_status(read_size);
            break;
        }
        if (read_size == 0) {
            break;  // end of file
        }
        accumulated += static_cast<FwSizeType>(read_size);
        if (wait == WaitType::NO_WAIT) {
            break;
        }
    }
    size = accumulated;
    return status;
}

CfsFile::Status CfsFile::write(const U8* buffer, FwSizeType& size, WaitType wait) {
    FW_ASSERT(buffer != nullptr);
    (void)wait;
    if (not is_current(this->m_handle)) {
        return Status::NOT_OPENED;
    }
    if (size > MAX_TRANSFER) {
        return Status::BAD_SIZE;
    }
    const osal_id_t id = OS_ObjectIdFromInteger(this->m_handle.m_id);
    Status status = Status::OP_OK;
    FwSizeType accumulated = 0;
    // Each iteration writes at least one byte or stops, so `size` iterations suffice
    for (FwSizeType i = 0; (i < size) && (accumulated < size); i++) {
        const int32 write_size = OS_write(id, &buffer[accumulated], static_cast<size_t>(size - accumulated));
        if (write_size < 0) {
            status = map_status(write_size);
            break;
        }
        if (write_size == 0) {
            // OSAL accepted nothing and reported no error
            status = Status::NO_SPACE;
            break;
        }
        accumulated += static_cast<FwSizeType>(write_size);
    }
    size = accumulated;
    return status;
}

FileHandle* CfsFile::getHandle() {
    return &this->m_handle;
}

}  // namespace File
}  // namespace Cfs
}  // namespace Os
