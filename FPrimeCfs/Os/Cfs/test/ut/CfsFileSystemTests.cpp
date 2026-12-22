// ======================================================================
// \title FPrimeCfs/Os/Cfs/test/ut/CfsFileSystemTests.cpp
// \brief unit tests for the OSAL implementation of Os::FileSystem
// ======================================================================
#include <limits>

#include "CfsOsalTest.hpp"
#include "FPrimeCfs/Os/Cfs/FileSystem.hpp"

using Os::Cfs::FileSystem::CfsFileSystem;
using Status = Os::FileSystemInterface::Status;
using PathType = Os::FileSystemInterface::PathType;

namespace {

class CfsFileSystemTest : public CfsOsalTest {
  protected:
    CfsFileSystem m_fs;
};

// REQ-OSCFS-008: removeFile removes the file through OSAL
TEST_F(CfsFileSystemTest, RemoveFile) {
    OsalStub::addFile("/cf/a.txt", "x");
    EXPECT_EQ(m_fs._removeFile("/cf/a.txt"), Status::OP_OK);
    EXPECT_FALSE(OsalStub::exists("/cf/a.txt"));
    EXPECT_EQ(OsalStub::calls(OsalStub::REMOVE), 1u);
}

// REQ-OSCFS-012 (Table 2): removeFile failures
TEST_F(CfsFileSystemTest, RemoveFileFails) {
    EXPECT_EQ(m_fs._removeFile("/cf/none.txt"), Status::DOESNT_EXIST);
    // a directory is refused before OSAL is asked to remove it
    OsalStub::addDirectory("/cf/dir");
    EXPECT_EQ(m_fs._removeFile("/cf/dir"), Status::IS_DIR);
    EXPECT_TRUE(OsalStub::exists("/cf/dir"));
    EXPECT_EQ(OsalStub::calls(OsalStub::REMOVE), 1u);
    // the path exists as a file: the probe does not explain the failure
    OsalStub::addFile("/cf/a.txt", "x");
    OsalStub::inject(OsalStub::REMOVE, OS_ERROR);
    EXPECT_EQ(m_fs._removeFile("/cf/a.txt"), Status::OTHER_ERROR);
    // the path became a directory between the check and the removal
    OsalStub::inject(OsalStub::STAT, OS_ERROR);
    OsalStub::inject(OsalStub::REMOVE, OS_ERROR);
    EXPECT_EQ(m_fs._removeFile("/cf/dir"), Status::IS_DIR);
    OsalStub::inject(OsalStub::REMOVE, OS_FS_ERR_PATH_INVALID);
    EXPECT_EQ(m_fs._removeFile("/cf/a.txt"), Status::INVALID_PATH);
}

// REQ-OSCFS-040: removeDirectory removes the directory through OSAL
TEST_F(CfsFileSystemTest, RemoveDirectory) {
    OsalStub::addDirectory("/cf/dir");
    EXPECT_EQ(m_fs._removeDirectory("/cf/dir"), Status::OP_OK);
    EXPECT_FALSE(OsalStub::exists("/cf/dir"));
}

// REQ-OSCFS-012 (Table 2): removeDirectory failures
TEST_F(CfsFileSystemTest, RemoveDirectoryFails) {
    EXPECT_EQ(m_fs._removeDirectory("/cf/none"), Status::DOESNT_EXIST);
    OsalStub::addFile("/cf/a.txt", "x");
    EXPECT_EQ(m_fs._removeDirectory("/cf/a.txt"), Status::NOT_DIR);
    EXPECT_TRUE(OsalStub::exists("/cf/a.txt"));
    // a directory that is not empty: OSAL gives no cause, so the generic error
    OsalStub::addDirectory("/cf/dir");
    OsalStub::addFile("/cf/dir/a.txt", "x");
    EXPECT_EQ(m_fs._removeDirectory("/cf/dir"), Status::OTHER_ERROR);
    EXPECT_TRUE(OsalStub::exists("/cf/dir"));
    OsalStub::inject(OsalStub::RMDIR, OS_FS_ERR_PATH_TOO_LONG);
    EXPECT_EQ(m_fs._removeDirectory("/cf/dir"), Status::INVALID_PATH);
    OsalStub::inject(OsalStub::RMDIR, OS_ERR_NOT_IMPLEMENTED);
    EXPECT_EQ(m_fs._removeDirectory("/cf/dir"), Status::NOT_SUPPORTED);
    OsalStub::inject(OsalStub::RMDIR, OS_ERR_OPERATION_NOT_SUPPORTED);
    EXPECT_EQ(m_fs._removeDirectory("/cf/dir"), Status::NOT_SUPPORTED);
    OsalStub::inject(OsalStub::RMDIR, OS_INVALID_POINTER);
    EXPECT_EQ(m_fs._removeDirectory("/cf/dir"), Status::INVALID_PATH);
    OsalStub::inject(OsalStub::RMDIR, OS_ERR_INCORRECT_OBJ_STATE);
    EXPECT_EQ(m_fs._removeDirectory("/cf/dir"), Status::OTHER_ERROR);
    // a path under no OSAL volume is rejected by OSAL itself
    EXPECT_EQ(m_fs._removeDirectory("/nomount/dir"), Status::INVALID_PATH);
    EXPECT_EQ(m_fs._removeFile("/nomount/a.txt"), Status::INVALID_PATH);
    EXPECT_EQ(m_fs._rename("/nomount/a.txt", "/cf/a.txt"), Status::INVALID_PATH);
}

// REQ-OSCFS-041: rename renames the path through OSAL
TEST_F(CfsFileSystemTest, Rename) {
    OsalStub::addFile("/cf/a.txt", "data");
    EXPECT_EQ(m_fs._rename("/cf/a.txt", "/cf/b.txt"), Status::OP_OK);
    EXPECT_FALSE(OsalStub::exists("/cf/a.txt"));
    EXPECT_EQ(OsalStub::fileContent("/cf/b.txt"), "data");
    EXPECT_EQ(OsalStub::calls(OsalStub::GET_PHYS_DRIVE_NAME), 0u);
}

// REQ-OSCFS-042: a failed rename between OSAL volumes returns EXDEV_ERROR
TEST_F(CfsFileSystemTest, RenameAcrossVolumes) {
    OsalStub::addFile("/cf/a.txt", "data");
    EXPECT_EQ(m_fs._rename("/cf/a.txt", "/ram/a.txt"), Status::EXDEV_ERROR);
    EXPECT_EQ(OsalStub::fileContent("/cf/a.txt"), "data");
    EXPECT_FALSE(OsalStub::exists("/ram/a.txt"));
}

// REQ-OSCFS-012 (Table 2): rename failures
TEST_F(CfsFileSystemTest, RenameFails) {
    EXPECT_EQ(m_fs._rename("/cf/none.txt", "/ram/b.txt"), Status::DOESNT_EXIST);
    // same volume, source exists: the probe does not explain the failure
    OsalStub::addFile("/cf/a.txt", "data");
    EXPECT_EQ(m_fs._rename("/cf/a.txt", "/cf/nodir/b.txt"), Status::OTHER_ERROR);
    // a volume cannot be determined: not reported as a cross-volume rename
    OsalStub::inject(OsalStub::RENAME, OS_ERROR);
    EXPECT_EQ(m_fs._rename("/cf/a.txt", "/elsewhere/b.txt"), Status::OTHER_ERROR);
    // the source probe fails for another reason: nothing explains the failure
    OsalStub::inject(OsalStub::STAT, OS_ERR_INVALID_ID);
    EXPECT_EQ(m_fs._rename("/cf/a.txt", "/ram/b.txt"), Status::OTHER_ERROR);
    OsalStub::inject(OsalStub::GET_PHYS_DRIVE_NAME, OS_ERR_INCORRECT_OBJ_STATE);
    EXPECT_EQ(m_fs._rename("/cf/a.txt", "/ram/b.txt"), Status::OTHER_ERROR);
    OsalStub::inject(OsalStub::RENAME, OS_FS_ERR_NAME_TOO_LONG);
    EXPECT_EQ(m_fs._rename("/cf/a.txt", "/cf/b.txt"), Status::INVALID_PATH);
    OsalStub::inject(OsalStub::RENAME, OS_ERR_INVALID_ID);
    EXPECT_EQ(m_fs._rename("/cf/a.txt", "/cf/b.txt"), Status::OTHER_ERROR);
}

// REQ-OSCFS-009: getFreeSpace reports the bytes of the OSAL volume
TEST_F(CfsFileSystemTest, GetFreeSpace) {
    OsalStub::setVolumeStats(512, 1000, 400);
    FwSizeType total = 0;
    FwSizeType free = 0;
    EXPECT_EQ(m_fs._getFreeSpace("/ram/some/file", total, free), Status::OP_OK);
    EXPECT_EQ(total, 512000u);
    EXPECT_EQ(free, 204800u);
}

// REQ-OSCFS-012, 062: getFreeSpace failures leave the outputs unchanged
TEST_F(CfsFileSystemTest, GetFreeSpaceFails) {
    FwSizeType total = 7;
    FwSizeType free = 8;
    EXPECT_EQ(m_fs._getFreeSpace("/nowhere/file", total, free), Status::INVALID_PATH);
    OsalStub::inject(OsalStub::STAT_VOLUME, OS_ERROR);
    EXPECT_EQ(m_fs._getFreeSpace("/cf", total, free), Status::OTHER_ERROR);
    OsalStub::inject(OsalStub::STAT_VOLUME, OS_ERR_NOT_IMPLEMENTED);
    EXPECT_EQ(m_fs._getFreeSpace("/cf", total, free), Status::NOT_SUPPORTED);
    OsalStub::setVolumeStats(0, 1000, 400);
    EXPECT_EQ(m_fs._getFreeSpace("/cf", total, free), Status::OTHER_ERROR);
    const size_t max = std::numeric_limits<size_t>::max();
    OsalStub::setVolumeStats(4, (max / 4) + 1, 1);
    EXPECT_EQ(m_fs._getFreeSpace("/cf", total, free), Status::OVERFLOW_ERROR);
    OsalStub::setVolumeStats(4, 1, (max / 4) + 1);
    EXPECT_EQ(m_fs._getFreeSpace("/cf", total, free), Status::OVERFLOW_ERROR);
    EXPECT_EQ(total, 7u);
    EXPECT_EQ(free, 8u);
    // the largest volume that does not overflow
    OsalStub::setVolumeStats(4, max / 4, max / 4);
    EXPECT_EQ(m_fs._getFreeSpace("/cf", total, free), Status::OP_OK);
    EXPECT_EQ(total, (max / 4) * 4);
}

// REQ-OSCFS-010: getPathType reports file, directory or not existing
TEST_F(CfsFileSystemTest, GetPathType) {
    OsalStub::addFile("/cf/a.txt", "x");
    OsalStub::addDirectory("/cf/dir");
    PathType type = PathType::NOT_EXIST;
    EXPECT_EQ(m_fs._getPathType("/cf/a.txt", type), Status::OP_OK);
    EXPECT_EQ(type, PathType::FILE);
    EXPECT_EQ(m_fs._getPathType("/cf/dir", type), Status::OP_OK);
    EXPECT_EQ(type, PathType::DIRECTORY);
    EXPECT_EQ(m_fs._getPathType("/cf/none", type), Status::DOESNT_EXIST);
    EXPECT_EQ(type, PathType::NOT_EXIST);
    type = PathType::FILE;
    OsalStub::inject(OsalStub::STAT, OS_FS_ERR_PATH_TOO_LONG);
    EXPECT_EQ(m_fs._getPathType("/cf/a.txt", type), Status::INVALID_PATH);
    EXPECT_EQ(type, PathType::NOT_EXIST);
}

// REQ-OSCFS-011: working-directory calls are not supported
TEST_F(CfsFileSystemTest, WorkingDirectoryNotSupported) {
    char path[16] = "unchanged";
    EXPECT_EQ(m_fs._getWorkingDirectory(path, sizeof(path)), Status::NOT_SUPPORTED);
    EXPECT_STREQ(path, "unchanged");
    EXPECT_EQ(m_fs._changeWorkingDirectory("/cf"), Status::NOT_SUPPORTED);
    EXPECT_NE(m_fs.getHandle(), nullptr);
}

}  // namespace
