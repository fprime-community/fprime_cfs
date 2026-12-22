// ======================================================================
// \title FPrimeCfs/Os/Cfs/FileSystem.cpp
// \brief OSAL file system implementation of Os::FileSystem
// ======================================================================
#include "FPrimeCfs/Os/Cfs/FileSystem.hpp"
#include <cstring>
#include <limits>
#include "FPrimeCfs/Os/Cfs/Osal.hpp"
#include "Fw/Types/Assert.hpp"

namespace Os {
namespace Cfs {
namespace FileSystem {

//! \brief map a failed OSAL file system call to an Os::FileSystem status (SDD Table 2, rows without a probe)
static CfsFileSystem::Status map_status(int32 status) {
    CfsFileSystem::Status mapped = CfsFileSystem::Status::OTHER_ERROR;
    switch (status) {
        case OS_SUCCESS:
            mapped = CfsFileSystem::Status::OP_OK;
            break;
        case OS_FS_ERR_PATH_TOO_LONG:
        case OS_FS_ERR_NAME_TOO_LONG:
        case OS_FS_ERR_PATH_INVALID:
        case OS_INVALID_POINTER:
            mapped = CfsFileSystem::Status::INVALID_PATH;
            break;
        case OS_ERR_OPERATION_NOT_SUPPORTED:
        case OS_ERR_NOT_IMPLEMENTED:
            mapped = CfsFileSystem::Status::NOT_SUPPORTED;
            break;
        default:
            break;
    }
    return mapped;
}

//! \brief true when both paths are under OSAL virtual mount points mapped to different host mount points
static bool on_different_volumes(const char* path1, const char* path2) {
    char volume1[OS_FS_PHYS_NAME_LEN];
    char volume2[OS_FS_PHYS_NAME_LEN];
    // OS_FS_GetPhysDriveName matches the virtual mount point that prefixes the path
    const bool known = (OS_FS_GetPhysDriveName(volume1, path1) == OS_SUCCESS) &&
                       (OS_FS_GetPhysDriveName(volume2, path2) == OS_SUCCESS);
    return known && (strncmp(volume1, volume2, sizeof(volume1)) != 0);
}

CfsFileSystem::Status CfsFileSystem::_removeDirectory(const char* path) {
    FW_ASSERT(path != nullptr);
    const int32 status = OS_rmdir(path);
    if (status != OS_ERROR) {
        return map_status(status);
    }
    const PathProbe probe = probePath(path);
    Status mapped = Status::OTHER_ERROR;
    if (probe == PathProbe::MISSING) {
        mapped = Status::DOESNT_EXIST;
    } else if (probe == PathProbe::FILE) {
        mapped = Status::NOT_DIR;
    }
    return mapped;
}

CfsFileSystem::Status CfsFileSystem::_removeFile(const char* path) {
    FW_ASSERT(path != nullptr);
    // OS_remove may remove an empty directory, which Os::FileSystem::removeFile must refuse
    if (probePath(path) == PathProbe::DIRECTORY) {
        return Status::IS_DIR;
    }
    const int32 status = OS_remove(path);
    if (status != OS_ERROR) {
        return map_status(status);
    }
    const PathProbe probe = probePath(path);
    Status mapped = Status::OTHER_ERROR;
    if (probe == PathProbe::MISSING) {
        mapped = Status::DOESNT_EXIST;
    } else if (probe == PathProbe::DIRECTORY) {
        mapped = Status::IS_DIR;
    }
    return mapped;
}

CfsFileSystem::Status CfsFileSystem::_rename(const char* sourcePath, const char* destPath) {
    FW_ASSERT(sourcePath != nullptr);
    FW_ASSERT(destPath != nullptr);
    const int32 status = OS_rename(sourcePath, destPath);
    if (status != OS_ERROR) {
        return map_status(status);
    }
    Status mapped = Status::OTHER_ERROR;
    const PathProbe probe = probePath(sourcePath);
    if (probe == PathProbe::MISSING) {
        mapped = Status::DOESNT_EXIST;
    } else if ((probe != PathProbe::UNKNOWN) && on_different_volumes(sourcePath, destPath)) {
        mapped = Status::EXDEV_ERROR;
    }
    return mapped;
}

CfsFileSystem::Status CfsFileSystem::_getFreeSpace(const char* path, FwSizeType& totalBytes, FwSizeType& freeBytes) {
    FW_ASSERT(path != nullptr);
    OS_statvfs_t volume;
    const int32 status = OS_FileSysStatVolume(path, &volume);
    if (status == OS_ERR_NAME_NOT_FOUND) {
        // The path is under no OSAL virtual mount point
        return Status::INVALID_PATH;
    }
    if (status != OS_SUCCESS) {
        return map_status(status);
    }
    const FwSizeType block_size = static_cast<FwSizeType>(volume.block_size);
    const FwSizeType total_blocks = static_cast<FwSizeType>(volume.total_blocks);
    const FwSizeType free_blocks = static_cast<FwSizeType>(volume.blocks_free);
    if (block_size == 0) {
        return Status::OTHER_ERROR;
    }
    const FwSizeType max_blocks = std::numeric_limits<FwSizeType>::max() / block_size;
    if ((total_blocks > max_blocks) || (free_blocks > max_blocks)) {
        return Status::OVERFLOW_ERROR;
    }
    totalBytes = total_blocks * block_size;
    freeBytes = free_blocks * block_size;
    return Status::OP_OK;
}

CfsFileSystem::Status CfsFileSystem::_getPathType(const char* path, PathType& pathType) {
    FW_ASSERT(path != nullptr);
    os_fstat_t stats;
    const int32 status = OS_stat(path, &stats);
    if (status == OS_ERROR) {
        pathType = PathType::NOT_EXIST;
        return Status::DOESNT_EXIST;
    }
    if (status != OS_SUCCESS) {
        pathType = PathType::NOT_EXIST;
        return map_status(status);
    }
    pathType = (OS_FILESTAT_ISDIR(stats) != 0) ? PathType::DIRECTORY : PathType::FILE;
    return Status::OP_OK;
}

CfsFileSystem::Status CfsFileSystem::_getWorkingDirectory(char* path, FwSizeType bufferSize) {
    (void)path;
    (void)bufferSize;
    return Status::NOT_SUPPORTED;
}

CfsFileSystem::Status CfsFileSystem::_changeWorkingDirectory(const char* path) {
    (void)path;
    return Status::NOT_SUPPORTED;
}

FileSystemHandle* CfsFileSystem::getHandle() {
    return &this->m_handle;
}

}  // namespace FileSystem
}  // namespace Cfs
}  // namespace Os
