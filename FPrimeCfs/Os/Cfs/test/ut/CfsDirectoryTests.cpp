// ======================================================================
// \title FPrimeCfs/Os/Cfs/test/ut/CfsDirectoryTests.cpp
// \brief unit tests for the OSAL implementation of Os::Directory
// ======================================================================
#include <set>
#include <string>

#include "CfsOsalTest.hpp"
#include "FPrimeCfs/Os/Cfs/Directory.hpp"

using Os::Cfs::Directory::CfsDirectory;
using Status = Os::DirectoryInterface::Status;
using OpenMode = Os::DirectoryInterface::OpenMode;

namespace {

class CfsDirectoryTest : public CfsOsalTest {
  protected:
    void SetUp() override {
        CfsOsalTest::SetUp();
        OsalStub::addDirectory("/cf/dir");
        OsalStub::addFile("/cf/dir/a.txt", "x");
        OsalStub::addFile("/cf/dir/b.txt", "x");
        OsalStub::addDirectory("/cf/dir/sub");
        OsalStub::addFile("/cf/file.txt", "x");
    }
    std::set<std::string> readAll() {
        std::set<std::string> names;
        char name[32];
        for (unsigned int i = 0; i < 10 && this->m_dir.read(name, sizeof(name)) == Status::OP_OK; i++) {
            names.insert(name);
        }
        return names;
    }
    CfsDirectory m_dir;
};

// REQ-OSCFS-013, 014, 044: open and read every entry but `.` and `..`
TEST_F(CfsDirectoryTest, OpenAndRead) {
    ASSERT_EQ(m_dir.open("/cf/dir", OpenMode::READ), Status::OP_OK);
    EXPECT_EQ(OsalStub::calls(OsalStub::MKDIR), 0u);
    const std::set<std::string> expected = {"a.txt", "b.txt", "sub"};
    EXPECT_EQ(readAll(), expected);
    char name[32] = "unchanged";
    EXPECT_EQ(m_dir.read(name, sizeof(name)), Status::NO_MORE_FILES);
    EXPECT_STREQ(name, "unchanged");
}

// REQ-OSCFS-014: only `.` and `..` are skipped, not other names that start with a dot
TEST_F(CfsDirectoryTest, ReadDotNames) {
    OsalStub::addFile("/cf/dir/.hidden", "x");
    OsalStub::addFile("/cf/dir/..x", "x");
    OsalStub::addFile("/cf/dir/...", "x");
    ASSERT_EQ(m_dir.open("/cf/dir", OpenMode::READ), Status::OP_OK);
    const std::set<std::string> expected = {".hidden", "..x", "...", "a.txt", "b.txt", "sub"};
    EXPECT_EQ(readAll(), expected);
}

// REQ-OSCFS-014, 044: an empty directory has no entries
TEST_F(CfsDirectoryTest, ReadEmpty) {
    ASSERT_EQ(m_dir.open("/cf/dir/sub", OpenMode::READ), Status::OP_OK);
    char name[32];
    EXPECT_EQ(m_dir.read(name, sizeof(name)), Status::NO_MORE_FILES);
}

// REQ-OSCFS-063: a name longer than the buffer is truncated and terminated
TEST_F(CfsDirectoryTest, ReadTruncates) {
    ASSERT_EQ(m_dir.open("/cf/dir", OpenMode::READ), Status::OP_OK);
    char name[4] = {'#', '#', '#', '#'};
    ASSERT_EQ(m_dir.read(name, sizeof(name)), Status::OP_OK);
    EXPECT_STREQ(name, "a.t");
}

// REQ-OSCFS-015: rewind restarts at the first entry
TEST_F(CfsDirectoryTest, Rewind) {
    ASSERT_EQ(m_dir.open("/cf/dir", OpenMode::READ), Status::OP_OK);
    char first[32];
    char again[32];
    ASSERT_EQ(m_dir.read(first, sizeof(first)), Status::OP_OK);
    EXPECT_EQ(readAll().size(), 2u);
    EXPECT_EQ(m_dir.rewind(), Status::OP_OK);
    ASSERT_EQ(m_dir.read(again, sizeof(again)), Status::OP_OK);
    EXPECT_STREQ(first, again);
}

// REQ-OSCFS-016: close releases the OSAL handle and may be repeated
TEST_F(CfsDirectoryTest, Close) {
    ASSERT_EQ(m_dir.open("/cf/dir", OpenMode::READ), Status::OP_OK);
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::DIR_OBJECT), 1u);
    m_dir.close();
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::DIR_OBJECT), 0u);
    m_dir.close();
    EXPECT_EQ(OsalStub::calls(OsalStub::DIR_CLOSE), 1u);
    EXPECT_NE(m_dir.getHandle(), nullptr);
    // a close OSAL refuses still leaves the object closed
    ASSERT_EQ(m_dir.open("/cf/dir", OpenMode::READ), Status::OP_OK);
    OsalStub::inject(OsalStub::DIR_CLOSE, OS_ERROR);
    m_dir.close();
    m_dir.close();
    EXPECT_EQ(OsalStub::calls(OsalStub::DIR_CLOSE), 2u);
    EXPECT_EQ(m_hook.m_asserts, 0u);
}

// REQ-OSCFS-013: CREATE_IF_MISSING creates a missing directory and accepts an existing one
TEST_F(CfsDirectoryTest, CreateIfMissing) {
    ASSERT_EQ(m_dir.open("/cf/new", OpenMode::CREATE_IF_MISSING), Status::OP_OK);
    EXPECT_TRUE(OsalStub::isDirectory("/cf/new"));
    m_dir.close();
    ASSERT_EQ(m_dir.open("/cf/dir", OpenMode::CREATE_IF_MISSING), Status::OP_OK);
    EXPECT_EQ(readAll().size(), 3u);
    m_dir.close();
    // an OSAL port whose OS_mkdir fails on an existing directory
    OsalStub::inject(OsalStub::MKDIR, OS_ERROR);
    EXPECT_EQ(m_dir.open("/cf/dir", OpenMode::CREATE_IF_MISSING), Status::OP_OK);
}

// REQ-OSCFS-013, 045: CREATE_EXCLUSIVE creates a missing directory and refuses an existing path
TEST_F(CfsDirectoryTest, CreateExclusive) {
    ASSERT_EQ(m_dir.open("/cf/new", OpenMode::CREATE_EXCLUSIVE), Status::OP_OK);
    EXPECT_TRUE(OsalStub::isDirectory("/cf/new"));
    m_dir.close();
    EXPECT_EQ(m_dir.open("/cf/dir", OpenMode::CREATE_EXCLUSIVE), Status::ALREADY_EXISTS);
    EXPECT_EQ(m_dir.open("/cf/file.txt", OpenMode::CREATE_EXCLUSIVE), Status::ALREADY_EXISTS);
    EXPECT_EQ(OsalStub::calls(OsalStub::MKDIR), 1u);
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::DIR_OBJECT), 0u);
    // the directory appeared between the check and the creation
    OsalStub::inject(OsalStub::STAT, OS_ERROR);
    OsalStub::inject(OsalStub::MKDIR, OS_ERROR);
    EXPECT_EQ(m_dir.open("/cf/dir", OpenMode::CREATE_EXCLUSIVE), Status::ALREADY_EXISTS);
}

// REQ-OSCFS-017 (Table 3), 046: open failures
TEST_F(CfsDirectoryTest, OpenFails) {
    EXPECT_EQ(m_dir.open("/cf/none", OpenMode::READ), Status::DOESNT_EXIST);
    EXPECT_EQ(m_dir.open("/cf/file.txt", OpenMode::READ), Status::NOT_DIR);
    EXPECT_EQ(m_dir.open("/cf/file.txt", OpenMode::CREATE_IF_MISSING), Status::NOT_DIR);
    // creation fails and the path does not exist (parent missing): generic error
    EXPECT_EQ(m_dir.open("/cf/none/new", OpenMode::CREATE_IF_MISSING), Status::OTHER_ERROR);
    EXPECT_EQ(m_dir.open("/cf/none/new", OpenMode::CREATE_EXCLUSIVE), Status::OTHER_ERROR);
    // the directory exists: the probe does not explain the failed open
    OsalStub::inject(OsalStub::DIR_OPEN, OS_ERROR);
    EXPECT_EQ(m_dir.open("/cf/dir", OpenMode::READ), Status::OTHER_ERROR);
    OsalStub::inject(OsalStub::DIR_OPEN, OS_ERR_NO_FREE_IDS);
    EXPECT_EQ(m_dir.open("/cf/dir", OpenMode::READ), Status::FILE_LIMIT);
    OsalStub::inject(OsalStub::DIR_OPEN, OS_FS_ERR_PATH_TOO_LONG);
    EXPECT_EQ(m_dir.open("/cf/dir", OpenMode::READ), Status::OTHER_ERROR);
    OsalStub::inject(OsalStub::DIR_OPEN, OS_ERR_NOT_IMPLEMENTED);
    EXPECT_EQ(m_dir.open("/cf/dir", OpenMode::READ), Status::NOT_SUPPORTED);
    OsalStub::inject(OsalStub::MKDIR, OS_FS_ERR_PATH_INVALID);
    EXPECT_EQ(m_dir.open("/cf/new", OpenMode::CREATE_IF_MISSING), Status::OTHER_ERROR);
    OsalStub::inject(OsalStub::MKDIR, OS_ERR_OPERATION_NOT_SUPPORTED);
    EXPECT_EQ(m_dir.open("/cf/new", OpenMode::CREATE_EXCLUSIVE), Status::NOT_SUPPORTED);
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::DIR_OBJECT), 0u);
}

// REQ-OSCFS-017: the OSAL open-directory limit is reported
TEST_F(CfsDirectoryTest, OpenFileLimit) {
    OsalStub::setObjectLimit(OsalStub::DIR_OBJECT, 0);
    EXPECT_EQ(m_dir.open("/cf/dir", OpenMode::READ), Status::FILE_LIMIT);
}

// REQ-OSCFS-017: read and rewind failures
TEST_F(CfsDirectoryTest, ReadRewindFail) {
    char name[32];
    EXPECT_EQ(m_dir.read(name, sizeof(name)), Status::BAD_DESCRIPTOR);
    EXPECT_EQ(m_dir.rewind(), Status::BAD_DESCRIPTOR);
    ASSERT_EQ(m_dir.open("/cf/dir", OpenMode::READ), Status::OP_OK);
    OsalStub::inject(OsalStub::DIR_READ, OS_ERR_NOT_IMPLEMENTED);
    EXPECT_EQ(m_dir.read(name, sizeof(name)), Status::NOT_SUPPORTED);
    OsalStub::inject(OsalStub::DIR_REWIND, OS_ERROR);
    EXPECT_EQ(m_dir.rewind(), Status::OTHER_ERROR);
}

}  // namespace
