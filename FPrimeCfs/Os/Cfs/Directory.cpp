// ======================================================================
// \title FPrimeCfs/Os/Cfs/Directory.cpp
// \brief OSAL directory implementation of Os::Directory
// ======================================================================
#include "FPrimeCfs/Os/Cfs/Directory.hpp"
#include "FPrimeCfs/Os/Cfs/Osal.hpp"
#include "Fw/Types/Assert.hpp"
#include "Fw/Types/StringUtils.hpp"

namespace Os {
namespace Cfs {
namespace Directory {

//! Entries read at most per call: `.`, `..` and the entry returned
static constexpr U32 MAX_READS_PER_CALL = 3;

//! \brief map a failed OSAL directory call to an Os::Directory status (SDD Table 3, rows without a probe)
static CfsDirectory::Status map_status(int32 status) {
    CfsDirectory::Status mapped = CfsDirectory::Status::OTHER_ERROR;
    switch (status) {
        case OS_SUCCESS:
            mapped = CfsDirectory::Status::OP_OK;
            break;
        case OS_ERR_NO_FREE_IDS:
            mapped = CfsDirectory::Status::FILE_LIMIT;
            break;
        case OS_ERR_INVALID_ID:
            mapped = CfsDirectory::Status::BAD_DESCRIPTOR;
            break;
        case OS_ERR_OPERATION_NOT_SUPPORTED:
        case OS_ERR_NOT_IMPLEMENTED:
            mapped = CfsDirectory::Status::NOT_SUPPORTED;
            break;
        default:
            break;
    }
    return mapped;
}

//! \brief true when the name is `.` or `..`
static bool is_dot_entry(const char* name) {
    return (name[0] == '.') && ((name[1] == '\0') || ((name[1] == '.') && (name[2] == '\0')));
}

DirectoryHandle* CfsDirectory::getHandle() {
    return &this->m_handle;
}

CfsDirectory::Status CfsDirectory::open(const char* path, OpenMode mode) {
    FW_ASSERT(path != nullptr);
    if (mode == OpenMode::CREATE_EXCLUSIVE) {
        // OS_mkdir may succeed on an existing directory, so look for the path first
        const PathProbe probe = probePath(path);
        if ((probe == PathProbe::FILE) || (probe == PathProbe::DIRECTORY)) {
            return Status::ALREADY_EXISTS;
        }
    }
    if ((mode == OpenMode::CREATE_EXCLUSIVE) || (mode == OpenMode::CREATE_IF_MISSING)) {
        const int32 create_status = OS_mkdir(path, 0);
        if (create_status == OS_ERROR) {
            const PathProbe probe = probePath(path);
            if (probe == PathProbe::FILE) {
                return Status::NOT_DIR;
            }
            // CREATE_IF_MISSING on an existing directory is not a failure; any other cause is unknown
            if ((probe != PathProbe::DIRECTORY) || (mode == OpenMode::CREATE_EXCLUSIVE)) {
                return (probe == PathProbe::DIRECTORY) ? Status::ALREADY_EXISTS : Status::OTHER_ERROR;
            }
        } else if (create_status != OS_SUCCESS) {
            return map_status(create_status);
        }
    }
    osal_id_t id = OS_ObjectIdFromInteger(0);
    const int32 open_status = OS_DirectoryOpen(&id, path);
    if (open_status == OS_ERROR) {
        const PathProbe probe = probePath(path);
        Status status = Status::OTHER_ERROR;
        if (probe == PathProbe::MISSING) {
            status = Status::DOESNT_EXIST;
        } else if (probe == PathProbe::FILE) {
            status = Status::NOT_DIR;
        }
        return status;
    }
    if (open_status != OS_SUCCESS) {
        return map_status(open_status);
    }
    this->m_handle.m_id = static_cast<U32>(OS_ObjectIdToInteger(id));
    this->m_handle.m_open = true;
    return Status::OP_OK;
}

CfsDirectory::Status CfsDirectory::rewind() {
    return map_status(OS_DirectoryRewind(OS_ObjectIdFromInteger(this->m_handle.m_id)));
}

CfsDirectory::Status CfsDirectory::read(char* fileNameBuffer, FwSizeType buffSize) {
    FW_ASSERT(fileNameBuffer != nullptr);
    const osal_id_t id = OS_ObjectIdFromInteger(this->m_handle.m_id);
    Status status = Status::NO_MORE_FILES;
    for (U32 i = 0; i < MAX_READS_PER_CALL; i++) {
        os_dirent_t entry;
        const int32 read_status = OS_DirectoryRead(id, &entry);
        if (read_status == OS_ERROR) {
            // OSAL reports the end of the directory as OS_ERROR
            status = Status::NO_MORE_FILES;
            break;
        }
        if (read_status != OS_SUCCESS) {
            status = map_status(read_status);
            break;
        }
        // OSAL terminates the name; bound the read to the entry anyway
        entry.FileName[sizeof(entry.FileName) - 1] = '\0';
        if (not is_dot_entry(OS_DIRENTRY_NAME(entry))) {
            (void)Fw::StringUtils::string_copy(fileNameBuffer, OS_DIRENTRY_NAME(entry), buffSize);
            status = Status::OP_OK;
            break;
        }
    }
    return status;
}

void CfsDirectory::close() {
    if (this->m_handle.m_open) {
        (void)OS_DirectoryClose(OS_ObjectIdFromInteger(this->m_handle.m_id));
        this->m_handle.m_open = false;
        this->m_handle.m_id = 0;
    }
}

}  // namespace Directory
}  // namespace Cfs
}  // namespace Os
