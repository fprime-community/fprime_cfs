// ======================================================================
// \title FPrimeCfs/Os/Cfs/test/ut/CfsFileTests.cpp
// \brief unit tests for the OSAL implementation of Os::File
// ======================================================================
#include <cstring>
#include <limits>

#include "CfsOsalTest.hpp"
#include "FPrimeCfs/Os/Cfs/File.hpp"

using Os::Cfs::File::CfsFile;
using Os::Cfs::File::CfsFileHandle;
using Status = Os::FileInterface::Status;
using Mode = Os::FileInterface::Mode;
using Overwrite = Os::FileInterface::OverwriteType;
using Wait = Os::FileInterface::WaitType;
using Seek = Os::FileInterface::SeekType;

namespace {

class CfsFileTest : public CfsOsalTest {
  protected:
    FwSizeType position() {
        FwSizeType result = 999;
        EXPECT_EQ(this->m_file.position(result), Status::OP_OK);
        return result;
    }
    std::string readAll() {
        U8 buffer[256];
        FwSizeType size = sizeof(buffer);
        EXPECT_EQ(this->m_file.read(buffer, size, Wait::WAIT), Status::OP_OK);
        return std::string(reinterpret_cast<char*>(buffer), size);
    }
    Status writeText(const char* text) {
        FwSizeType size = std::strlen(text);
        return this->m_file.write(reinterpret_cast<const U8*>(text), size, Wait::WAIT);
    }
    // Every operation of a handle whose OSAL file a copy closed reports NOT_OPENED without an OSAL call
    static void expectStale(CfsFile& file) {
        const unsigned int calls = OsalStub::totalCalls();
        FwSizeType result = 999;
        EXPECT_EQ(file.position(result), Status::NOT_OPENED);
        EXPECT_EQ(result, 0u);
        EXPECT_EQ(file.size(result), Status::NOT_OPENED);
        EXPECT_EQ(file.seek(0, Seek::ABSOLUTE), Status::NOT_OPENED);
        EXPECT_EQ(file.preallocate(0, 1), Status::NOT_OPENED);
        U8 buffer[4] = {0, 0, 0, 0};
        FwSizeType size = sizeof(buffer);
        EXPECT_EQ(file.read(buffer, size, Wait::WAIT), Status::NOT_OPENED);
        size = sizeof(buffer);
        EXPECT_EQ(file.write(buffer, size, Wait::WAIT), Status::NOT_OPENED);
        EXPECT_EQ(OsalStub::totalCalls(), calls);
    }
    CfsFile m_file;
};

// REQ-OSCFS-001, 002 (Table 4): OPEN_READ of an existing file
TEST_F(CfsFileTest, OpenReadExisting) {
    OsalStub::addFile("/cf/a.txt", "hello");
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::NO_OVERWRITE), Status::OP_OK);
    EXPECT_EQ(OsalStub::lastOpenCreate().path, "/cf/a.txt");
    EXPECT_EQ(OsalStub::lastOpenCreate().access, OS_READ_ONLY);
    EXPECT_EQ(position(), 0u);
    EXPECT_EQ(readAll(), "hello");
    EXPECT_EQ(OsalStub::fileContent("/cf/a.txt"), "hello");
}

// REQ-OSCFS-002, 043: OPEN_READ of a missing file creates nothing
TEST_F(CfsFileTest, OpenReadMissing) {
    EXPECT_EQ(m_file.open("/cf/none.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::DOESNT_EXIST);
    EXPECT_FALSE(OsalStub::exists("/cf/none.txt"));
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::FILE_OBJECT), 0u);
}

// REQ-OSCFS-002: OPEN_CREATE truncates with OVERWRITE and refuses with NO_OVERWRITE
TEST_F(CfsFileTest, OpenCreate) {
    OsalStub::addFile("/cf/a.txt", "hello");
    EXPECT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_CREATE, Overwrite::NO_OVERWRITE), Status::FILE_EXISTS);
    EXPECT_EQ(OsalStub::fileContent("/cf/a.txt"), "hello");
    EXPECT_EQ(OsalStub::calls(OsalStub::OPEN_CREATE), 0u);

    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_CREATE, Overwrite::OVERWRITE), Status::OP_OK);
    EXPECT_EQ(OsalStub::fileContent("/cf/a.txt"), "");
    EXPECT_EQ(position(), 0u);
    m_file.close();

    ASSERT_EQ(m_file.open("/cf/new1.txt", Mode::OPEN_CREATE, Overwrite::NO_OVERWRITE), Status::OP_OK);
    EXPECT_TRUE(OsalStub::exists("/cf/new1.txt"));
    m_file.close();
    ASSERT_EQ(m_file.open("/cf/new2.txt", Mode::OPEN_CREATE, Overwrite::OVERWRITE), Status::OP_OK);
    EXPECT_TRUE(OsalStub::exists("/cf/new2.txt"));
    EXPECT_EQ(position(), 0u);
}

// REQ-OSCFS-002: OPEN_CREATE with NO_OVERWRITE refuses a directory as well
TEST_F(CfsFileTest, OpenCreateNoOverwriteOnDirectory) {
    OsalStub::addDirectory("/cf/dir");
    EXPECT_EQ(m_file.open("/cf/dir", Mode::OPEN_CREATE, Overwrite::NO_OVERWRITE), Status::FILE_EXISTS);
}

// REQ-OSCFS-002: OPEN_WRITE keeps content and creates a missing file
TEST_F(CfsFileTest, OpenWrite) {
    OsalStub::addFile("/cf/a.txt", "hello");
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_WRITE, Overwrite::OVERWRITE), Status::OP_OK);
    EXPECT_EQ(OsalStub::fileContent("/cf/a.txt"), "hello");
    EXPECT_EQ(position(), 0u);
    EXPECT_EQ(writeText("J"), Status::OP_OK);
    EXPECT_EQ(OsalStub::fileContent("/cf/a.txt"), "Jello");
    m_file.close();

    ASSERT_EQ(m_file.open("/ram/new.txt", Mode::OPEN_WRITE, Overwrite::NO_OVERWRITE), Status::OP_OK);
    EXPECT_TRUE(OsalStub::exists("/ram/new.txt"));
    EXPECT_EQ(position(), 0u);
}

// REQ-OSCFS-002: OPEN_APPEND starts at the end of the file
TEST_F(CfsFileTest, OpenAppend) {
    OsalStub::addFile("/cf/a.txt", "hello");
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_APPEND, Overwrite::NO_OVERWRITE), Status::OP_OK);
    EXPECT_EQ(position(), 5u);
    EXPECT_EQ(writeText(" you"), Status::OP_OK);
    EXPECT_EQ(OsalStub::fileContent("/cf/a.txt"), "hello you");
    m_file.close();

    ASSERT_EQ(m_file.open("/cf/new.txt", Mode::OPEN_APPEND, Overwrite::NO_OVERWRITE), Status::OP_OK);
    EXPECT_EQ(position(), 0u);
    EXPECT_EQ(OsalStub::fileContent("/cf/new.txt"), "");
}

// REQ-OSCFS-007: a failed seek to the end closes the file opened for append
TEST_F(CfsFileTest, OpenAppendSeekFails) {
    OsalStub::inject(OsalStub::LSEEK, OS_ERROR);
    EXPECT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_APPEND, Overwrite::NO_OVERWRITE), Status::OTHER_ERROR);
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::FILE_OBJECT), 0u);
}

// REQ-OSCFS-059: OPEN_SYNC_WRITE is refused without opening or creating a file
TEST_F(CfsFileTest, OpenSyncWriteNotSupported) {
    OsalStub::addFile("/cf/a.txt", "hello");
    EXPECT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_SYNC_WRITE, Overwrite::OVERWRITE), Status::NOT_SUPPORTED);
    EXPECT_EQ(OsalStub::fileContent("/cf/a.txt"), "hello");
    EXPECT_EQ(m_file.open("/cf/none.txt", Mode::OPEN_SYNC_WRITE, Overwrite::NO_OVERWRITE), Status::NOT_SUPPORTED);
    EXPECT_FALSE(OsalStub::exists("/cf/none.txt"));
    EXPECT_EQ(OsalStub::calls(OsalStub::OPEN_CREATE), 0u);
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::FILE_OBJECT), 0u);
}

// REQ-OSCFS-007 (Table 1): OS_ERROR from open
TEST_F(CfsFileTest, OpenErrorProbe) {
    // creating mode, path missing (parent directory missing): generic error
    EXPECT_EQ(m_file.open("/cf/nodir/a.txt", Mode::OPEN_WRITE, Overwrite::OVERWRITE), Status::OTHER_ERROR);
    // path exists (a directory opened for writing): the probe does not explain the failure
    OsalStub::addDirectory("/cf/dir");
    EXPECT_EQ(m_file.open("/cf/dir", Mode::OPEN_WRITE, Overwrite::OVERWRITE), Status::OTHER_ERROR);
    EXPECT_EQ(m_file.open("/cf/dir", Mode::OPEN_APPEND, Overwrite::OVERWRITE), Status::OTHER_ERROR);
    EXPECT_EQ(m_file.open("/cf/dir", Mode::OPEN_CREATE, Overwrite::OVERWRITE), Status::OTHER_ERROR);
    EXPECT_TRUE(OsalStub::isDirectory("/cf/dir"));
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::FILE_OBJECT), 0u);
    // a path under no OSAL volume is rejected by OSAL itself
    EXPECT_EQ(m_file.open("/nomount/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::INVALID_ARGUMENT);
    EXPECT_EQ(m_file.open("/nomount/a.txt", Mode::OPEN_CREATE, Overwrite::NO_OVERWRITE), Status::INVALID_ARGUMENT);
    OsalStub::addFile("/cf/a.txt", "x");
    OsalStub::inject(OsalStub::OPEN_CREATE, OS_ERROR);
    EXPECT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::OTHER_ERROR);
    // the probe itself fails for a reason other than a missing path
    OsalStub::inject(OsalStub::OPEN_CREATE, OS_ERROR);
    OsalStub::inject(OsalStub::STAT, OS_FS_ERR_PATH_INVALID);
    EXPECT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::OTHER_ERROR);
}

// Table 4: as on the POSIX OSAL, a directory opens for reading and its reads fail
TEST_F(CfsFileTest, OpenReadDirectory) {
    OsalStub::addDirectory("/cf/dir");
    ASSERT_EQ(m_file.open("/cf/dir", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::OP_OK);
    U8 buffer[4];
    FwSizeType size = sizeof(buffer);
    EXPECT_EQ(m_file.read(buffer, size, Wait::WAIT), Status::OTHER_ERROR);
    EXPECT_EQ(size, 0u);
}

// REQ-OSCFS-002: each mode asks OSAL for the access it needs, and no more
TEST_F(CfsFileTest, OpenAccessModes) {
    OsalStub::addFile("/cf/a.txt", "hello");
    U8 buffer[4];
    FwSizeType size = sizeof(buffer);
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::OP_OK);
    EXPECT_EQ(OsalStub::lastOpenCreate().access, OS_READ_ONLY);
    EXPECT_EQ(writeText("x"), Status::OTHER_ERROR);
    m_file.close();
    const Mode writing[] = {Mode::OPEN_WRITE, Mode::OPEN_APPEND, Mode::OPEN_CREATE};
    for (const Mode mode : writing) {
        ASSERT_EQ(m_file.open("/cf/a.txt", mode, Overwrite::OVERWRITE), Status::OP_OK) << mode;
        EXPECT_EQ(OsalStub::lastOpenCreate().access, OS_WRITE_ONLY) << mode;
        EXPECT_EQ(writeText("y"), Status::OP_OK) << mode;
        EXPECT_EQ(m_file.seek(0, Seek::ABSOLUTE), Status::OP_OK);
        size = sizeof(buffer);
        EXPECT_EQ(m_file.read(buffer, size, Wait::WAIT), Status::OTHER_ERROR) << mode;
        m_file.close();
    }
}

// REQ-OSCFS-007 (Table 1): statuses that need no probe, through open
TEST_F(CfsFileTest, OpenStatusMapping) {
    const struct {
        int32 osal;
        Status expected;
    } rows[] = {
        {OS_ERR_NO_FREE_IDS, Status::NO_MORE_RESOURCES},         {OS_FS_ERR_PATH_TOO_LONG, Status::INVALID_ARGUMENT},
        {OS_FS_ERR_NAME_TOO_LONG, Status::INVALID_ARGUMENT},     {OS_FS_ERR_PATH_INVALID, Status::INVALID_ARGUMENT},
        {OS_INVALID_POINTER, Status::INVALID_ARGUMENT},          {OS_ERR_INVALID_SIZE, Status::INVALID_ARGUMENT},
        {OS_ERR_INVALID_ARGUMENT, Status::INVALID_ARGUMENT},     {OS_ERR_INVALID_ID, Status::NOT_OPENED},
        {OS_ERR_OPERATION_NOT_SUPPORTED, Status::NOT_SUPPORTED}, {OS_ERR_NOT_IMPLEMENTED, Status::NOT_SUPPORTED},
        {OS_ERR_INCORRECT_OBJ_STATE, Status::OTHER_ERROR},
    };
    OsalStub::addFile("/cf/a.txt", "x");
    for (const auto& row : rows) {
        OsalStub::inject(OsalStub::OPEN_CREATE, row.osal);
        EXPECT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), row.expected) << row.osal;
    }
    EXPECT_EQ(OsalStub::calls(OsalStub::STAT), 0u);
}

// REQ-OSCFS-007: the OSAL open-file limit is reported
TEST_F(CfsFileTest, OpenNoFreeIds) {
    OsalStub::addFile("/cf/a.txt", "x");
    OsalStub::setObjectLimit(OsalStub::FILE_OBJECT, 0);
    EXPECT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::NO_MORE_RESOURCES);
    // nothing is created or truncated when no handle is available
    EXPECT_EQ(m_file.open("/cf/new.txt", Mode::OPEN_CREATE, Overwrite::OVERWRITE), Status::NO_MORE_RESOURCES);
    EXPECT_FALSE(OsalStub::exists("/cf/new.txt"));
    EXPECT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_CREATE, Overwrite::OVERWRITE), Status::NO_MORE_RESOURCES);
    EXPECT_EQ(OsalStub::fileContent("/cf/a.txt"), "x");
    U8 buffer[1];
    FwSizeType size = sizeof(buffer);
    EXPECT_EQ(m_file.read(buffer, size, Wait::WAIT), Status::NOT_OPENED);
}

// REQ-OSCFS-006: close releases the OSAL handle and may be repeated
TEST_F(CfsFileTest, Close) {
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_WRITE, Overwrite::OVERWRITE), Status::OP_OK);
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::FILE_OBJECT), 1u);
    m_file.close();
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::FILE_OBJECT), 0u);
    m_file.close();
    EXPECT_EQ(OsalStub::calls(OsalStub::CLOSE), 1u);
    // a close OSAL refuses still leaves the object closed
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_WRITE, Overwrite::OVERWRITE), Status::OP_OK);
    OsalStub::inject(OsalStub::CLOSE, OS_ERROR);
    m_file.close();
    FwSizeType result = 0;
    EXPECT_EQ(m_file.position(result), Status::NOT_OPENED);
    m_file.close();
    EXPECT_EQ(OsalStub::calls(OsalStub::CLOSE), 2u);
    EXPECT_EQ(m_hook.m_asserts, 0u);
}

// REQ-OSCFS-003: read returns the bytes at the position and stops at the end of the file
TEST_F(CfsFileTest, Read) {
    OsalStub::addFile("/cf/a.txt", "0123456789");
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::OP_OK);
    U8 buffer[16];
    FwSizeType size = 4;
    EXPECT_EQ(m_file.read(buffer, size, Wait::WAIT), Status::OP_OK);
    EXPECT_EQ(size, 4u);
    EXPECT_EQ(std::memcmp(buffer, "0123", 4), 0);
    size = sizeof(buffer);
    EXPECT_EQ(m_file.read(buffer, size, Wait::WAIT), Status::OP_OK);
    EXPECT_EQ(size, 6u);
    EXPECT_EQ(std::memcmp(buffer, "456789", 6), 0);
    size = sizeof(buffer);
    EXPECT_EQ(m_file.read(buffer, size, Wait::WAIT), Status::OP_OK);
    EXPECT_EQ(size, 0u);
    size = 0;
    EXPECT_EQ(m_file.read(buffer, size, Wait::WAIT), Status::OP_OK);
    EXPECT_EQ(size, 0u);
}

// REQ-OSCFS-003: WAIT repeats short reads; NO_WAIT returns the first
TEST_F(CfsFileTest, ReadShortTransfers) {
    OsalStub::addFile("/cf/a.txt", "0123456789");
    OsalStub::setMaxTransfer(3);
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::OP_OK);
    U8 buffer[16];
    FwSizeType size = 8;
    EXPECT_EQ(m_file.read(buffer, size, Wait::NO_WAIT), Status::OP_OK);
    EXPECT_EQ(size, 3u);
    size = 7;
    EXPECT_EQ(m_file.read(buffer, size, Wait::WAIT), Status::OP_OK);
    EXPECT_EQ(size, 7u);
    EXPECT_EQ(std::memcmp(buffer, "3456789", 7), 0);
    EXPECT_EQ(OsalStub::calls(OsalStub::READ), 4u);
}

// REQ-OSCFS-007: a failed read reports the bytes read before the failure
TEST_F(CfsFileTest, ReadFails) {
    OsalStub::addFile("/cf/a.txt", "0123456789");
    OsalStub::setMaxTransfer(3);
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::OP_OK);
    OsalStub::inject(OsalStub::READ, OS_ERROR, 1, 1);
    U8 buffer[16];
    FwSizeType size = 8;
    EXPECT_EQ(m_file.read(buffer, size, Wait::WAIT), Status::OTHER_ERROR);
    EXPECT_EQ(size, 3u);
    OsalStub::inject(OsalStub::READ, OS_ERR_INVALID_ID);
    size = 8;
    EXPECT_EQ(m_file.read(buffer, size, Wait::WAIT), Status::NOT_OPENED);
    EXPECT_EQ(size, 0u);
}

// REQ-OSCFS-060: sizes beyond one OSAL transfer are refused
TEST_F(CfsFileTest, TransferTooLarge) {
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_WRITE, Overwrite::OVERWRITE), Status::OP_OK);
    U8 buffer[1] = {0};
    // OSAL accepts sizes below UINT32_MAX / 2 only
    FwSizeType size = static_cast<FwSizeType>(std::numeric_limits<int32>::max());
    EXPECT_EQ(m_file.read(buffer, size, Wait::WAIT), Status::BAD_SIZE);
    size = static_cast<FwSizeType>(std::numeric_limits<int32>::max());
    EXPECT_EQ(m_file.write(buffer, size, Wait::WAIT), Status::BAD_SIZE);
    EXPECT_EQ(OsalStub::calls(OsalStub::READ), 0u);
    EXPECT_EQ(OsalStub::calls(OsalStub::WRITE), 0u);
    // the largest size is passed to OSAL, which accepts it
    size = static_cast<FwSizeType>(std::numeric_limits<int32>::max()) - 1;
    OsalStub::inject(OsalStub::WRITE, 1);
    OsalStub::inject(OsalStub::WRITE, OS_ERROR);
    EXPECT_EQ(m_file.write(buffer, size, Wait::WAIT), Status::OTHER_ERROR);
    EXPECT_EQ(size, 1u);
    EXPECT_EQ(OsalStub::calls(OsalStub::WRITE), 2u);
}

// REQ-OSCFS-003: write stores the bytes at the position, repeating short writes
TEST_F(CfsFileTest, Write) {
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_CREATE, Overwrite::OVERWRITE), Status::OP_OK);
    EXPECT_EQ(writeText("hello"), Status::OP_OK);
    EXPECT_EQ(position(), 5u);
    OsalStub::setMaxTransfer(2);
    FwSizeType size = 6;
    EXPECT_EQ(m_file.write(reinterpret_cast<const U8*>(" world"), size, Wait::NO_WAIT), Status::OP_OK);
    EXPECT_EQ(size, 6u);
    EXPECT_EQ(OsalStub::fileContent("/cf/a.txt"), "hello world");
    size = 0;
    EXPECT_EQ(m_file.write(reinterpret_cast<const U8*>(""), size, Wait::WAIT), Status::OP_OK);
    EXPECT_EQ(size, 0u);
}

// REQ-OSCFS-007 (Table 1): a full volume, as the POSIX OSAL reports it, and a write of zero bytes
TEST_F(CfsFileTest, WriteNoSpace) {
    OsalStub::setCapacity(3);
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_CREATE, Overwrite::OVERWRITE), Status::OP_OK);
    // POSIX OSAL: a short write, then OS_ERROR, which carries no cause
    FwSizeType size = 5;
    EXPECT_EQ(m_file.write(reinterpret_cast<const U8*>("hello"), size, Wait::WAIT), Status::OTHER_ERROR);
    EXPECT_EQ(size, 3u);
    EXPECT_EQ(OsalStub::fileContent("/cf/a.txt"), "hel");
    // an OSAL write that accepts nothing without an error is NO_SPACE
    OsalStub::setCapacity(100);
    OsalStub::inject(OsalStub::WRITE, 2);
    OsalStub::inject(OsalStub::WRITE, 0);
    size = 5;
    EXPECT_EQ(m_file.write(reinterpret_cast<const U8*>("hello"), size, Wait::WAIT), Status::NO_SPACE);
    EXPECT_EQ(size, 2u);
    OsalStub::inject(OsalStub::WRITE, OS_ERR_OUTPUT_TOO_LARGE);
    size = 5;
    EXPECT_EQ(m_file.write(reinterpret_cast<const U8*>("hello"), size, Wait::WAIT), Status::NO_SPACE);
    EXPECT_EQ(size, 0u);
}

// REQ-OSCFS-007: a failed write reports the bytes written before the failure
TEST_F(CfsFileTest, WriteFails) {
    OsalStub::setMaxTransfer(2);
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_CREATE, Overwrite::OVERWRITE), Status::OP_OK);
    OsalStub::inject(OsalStub::WRITE, OS_ERROR, 1, 1);
    FwSizeType size = 5;
    EXPECT_EQ(m_file.write(reinterpret_cast<const U8*>("hello"), size, Wait::WAIT), Status::OTHER_ERROR);
    EXPECT_EQ(size, 2u);
}

// REQ-OSCFS-003: seek, position and size
TEST_F(CfsFileTest, SeekPositionSize) {
    OsalStub::addFile("/cf/a.txt", "0123456789");
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::OP_OK);
    EXPECT_EQ(m_file.seek(4, Seek::ABSOLUTE), Status::OP_OK);
    EXPECT_EQ(position(), 4u);
    EXPECT_EQ(m_file.seek(3, Seek::RELATIVE), Status::OP_OK);
    EXPECT_EQ(position(), 7u);
    EXPECT_EQ(m_file.seek(-5, Seek::RELATIVE), Status::OP_OK);
    EXPECT_EQ(position(), 2u);
    FwSizeType size = 0;
    EXPECT_EQ(m_file.size(size), Status::OP_OK);
    EXPECT_EQ(size, 10u);
    EXPECT_EQ(position(), 2u) << "size must not move the position";
    EXPECT_EQ(readAll(), "23456789");
}

// REQ-OSCFS-007, 060: seek failures
TEST_F(CfsFileTest, SeekFails) {
    OsalStub::addFile("/cf/a.txt", "0123456789");
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::OP_OK);
    const FwSignedSizeType too_far = static_cast<FwSignedSizeType>(std::numeric_limits<int32>::max()) + 1;
    EXPECT_EQ(m_file.seek(too_far, Seek::ABSOLUTE), Status::BAD_SIZE);
    EXPECT_EQ(m_file.seek(-too_far - 1, Seek::RELATIVE), Status::BAD_SIZE);
    EXPECT_EQ(OsalStub::calls(OsalStub::LSEEK), 0u);
    // the limits themselves are passed to OSAL
    EXPECT_EQ(m_file.seek(too_far - 1, Seek::ABSOLUTE), Status::OP_OK);
    EXPECT_EQ(position(), static_cast<FwSizeType>(too_far - 1));
    EXPECT_EQ(m_file.seek(-too_far, Seek::RELATIVE), Status::OTHER_ERROR);
    EXPECT_EQ(OsalStub::calls(OsalStub::LSEEK), 3u);
    EXPECT_EQ(m_file.seek(0, Seek::ABSOLUTE), Status::OP_OK);
    // before the start of the file: OSAL fails
    EXPECT_EQ(m_file.seek(-1, Seek::RELATIVE), Status::OTHER_ERROR);
    OsalStub::inject(OsalStub::LSEEK, OS_ERR_INVALID_ID);
    EXPECT_EQ(m_file.seek(1, Seek::ABSOLUTE), Status::NOT_OPENED);
    // OSAL reports a position other than the one requested
    OsalStub::inject(OsalStub::LSEEK, 3);
    EXPECT_EQ(m_file.seek(5, Seek::ABSOLUTE), Status::OTHER_ERROR);
}

// REQ-OSCFS-007, 062: position and size failures leave the result zero
TEST_F(CfsFileTest, PositionSizeFail) {
    OsalStub::addFile("/cf/a.txt", "0123456789");
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::OP_OK);
    FwSizeType result = 77;
    OsalStub::inject(OsalStub::LSEEK, OS_ERROR);
    EXPECT_EQ(m_file.position(result), Status::OTHER_ERROR);
    EXPECT_EQ(result, 0u);
    // size: position query, seek to end, seek back
    for (unsigned int failing = 0; failing < 3; failing++) {
        result = 77;
        OsalStub::inject(OsalStub::LSEEK, OS_ERROR, 1, failing);
        EXPECT_EQ(m_file.size(result), Status::OTHER_ERROR) << failing;
        EXPECT_EQ(result, 0u) << failing;
    }
    ASSERT_EQ(m_file.seek(6, Seek::ABSOLUTE), Status::OP_OK);
    // the position is restored even when the seek to the end fails
    OsalStub::inject(OsalStub::LSEEK, OS_ERROR, 1, 1);
    EXPECT_EQ(m_file.size(result), Status::OTHER_ERROR);
    EXPECT_EQ(position(), 6u);
}

// REQ-OSCFS-004: preallocate reserves the range through OS_FileAllocate
TEST_F(CfsFileTest, Preallocate) {
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_CREATE, Overwrite::OVERWRITE), Status::OP_OK);
    EXPECT_EQ(m_file.preallocate(10, 90), Status::OP_OK);
    EXPECT_EQ(OsalStub::lastFileAllocate().offset, 10);
    EXPECT_EQ(OsalStub::lastFileAllocate().length, 90);
    EXPECT_EQ(OsalStub::fileContent("/cf/a.txt").size(), 100u);
}

// REQ-OSCFS-004, 007: preallocate failures
TEST_F(CfsFileTest, PreallocateFails) {
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_CREATE, Overwrite::OVERWRITE), Status::OP_OK);
    // the range must end within the int32 offsets OS_lseek reports
    const FwSizeType max_offset = static_cast<FwSizeType>(std::numeric_limits<int32>::max());
    EXPECT_EQ(m_file.preallocate(max_offset, 1), Status::BAD_SIZE);
    EXPECT_EQ(m_file.preallocate(1, max_offset), Status::BAD_SIZE);
    EXPECT_EQ(m_file.preallocate(max_offset + 1, 0), Status::BAD_SIZE);
    EXPECT_EQ(m_file.preallocate(0, max_offset + 1), Status::BAD_SIZE);
    EXPECT_EQ(m_file.preallocate(std::numeric_limits<FwSizeType>::max(), 1), Status::BAD_SIZE);
    EXPECT_EQ(OsalStub::calls(OsalStub::FILE_ALLOCATE), 0u);
    EXPECT_EQ(m_file.preallocate(max_offset - 1, 1), Status::OP_OK);
    EXPECT_EQ(m_file.preallocate(max_offset, 0), Status::OP_OK);
    EXPECT_EQ(OsalStub::calls(OsalStub::FILE_ALLOCATE), 2u);
    OsalStub::inject(OsalStub::FILE_ALLOCATE, OS_ERR_OPERATION_NOT_SUPPORTED);
    EXPECT_EQ(m_file.preallocate(0, 10), Status::NOT_SUPPORTED);
    OsalStub::inject(OsalStub::FILE_ALLOCATE, OS_ERR_NOT_IMPLEMENTED);
    EXPECT_EQ(m_file.preallocate(0, 10), Status::NOT_SUPPORTED);
    OsalStub::inject(OsalStub::FILE_ALLOCATE, OS_ERR_OUTPUT_TOO_LARGE);
    EXPECT_EQ(m_file.preallocate(0, 10), Status::NO_SPACE);
    OsalStub::inject(OsalStub::FILE_ALLOCATE, OS_ERROR);
    EXPECT_EQ(m_file.preallocate(0, 10), Status::OTHER_ERROR);
}

// REQ-OSCFS-005: flush returns OP_OK and makes no OSAL call
TEST_F(CfsFileTest, Flush) {
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_CREATE, Overwrite::OVERWRITE), Status::OP_OK);
    const unsigned int calls = OsalStub::totalCalls();
    EXPECT_EQ(m_file.flush(), Status::OP_OK);
    EXPECT_EQ(OsalStub::totalCalls(), calls);
}

// REQ-OSCFS-007: calls on a file that is not open report NOT_OPENED
TEST_F(CfsFileTest, NotOpened) {
    U8 buffer[4];
    FwSizeType size = sizeof(buffer);
    EXPECT_EQ(m_file.read(buffer, size, Wait::WAIT), Status::NOT_OPENED);
    size = sizeof(buffer);
    EXPECT_EQ(m_file.write(buffer, size, Wait::WAIT), Status::NOT_OPENED);
    EXPECT_EQ(m_file.seek(0, Seek::ABSOLUTE), Status::NOT_OPENED);
    EXPECT_EQ(m_file.position(size), Status::NOT_OPENED);
    EXPECT_EQ(m_file.size(size), Status::NOT_OPENED);
    EXPECT_EQ(m_file.preallocate(0, 1), Status::NOT_OPENED);
}

// REQ-OSCFS-066: NOT_OPENED takes precedence over BAD_SIZE on a closed copy
TEST_F(CfsFileTest, StaleCopyBeforeBadSize) {
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_CREATE, Overwrite::OVERWRITE), Status::OP_OK);
    CfsFile copy(m_file);
    m_file.close();
    const FwSizeType too_big = static_cast<FwSizeType>(std::numeric_limits<I32>::max()) + 1;
    const unsigned int calls = OsalStub::totalCalls();
    U8 buffer[4];
    FwSizeType size = too_big;
    EXPECT_EQ(copy.read(buffer, size, Wait::WAIT), Status::NOT_OPENED);
    size = too_big;
    EXPECT_EQ(copy.write(buffer, size, Wait::WAIT), Status::NOT_OPENED);
    EXPECT_EQ(copy.seek(static_cast<FwSignedSizeType>(too_big), Seek::ABSOLUTE), Status::NOT_OPENED);
    EXPECT_EQ(copy.preallocate(too_big, 1), Status::NOT_OPENED);
    EXPECT_EQ(OsalStub::totalCalls(), calls);
}

// SDD Idiosyncrasies: a copy shares the OSAL handle and position; closing one closes it for both
TEST_F(CfsFileTest, CopySharesHandle) {
    OsalStub::addFile("/cf/a.txt", "0123456789");
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::OP_OK);
    {
        CfsFile copy(m_file);
        EXPECT_EQ(copy.seek(4, Seek::ABSOLUTE), Status::OP_OK);
        EXPECT_EQ(position(), 4u);
        EXPECT_NE(m_file.getHandle(), nullptr);
        EXPECT_NE(m_file.getHandle(), copy.getHandle());
        EXPECT_EQ(OsalStub::liveObjects(OsalStub::FILE_OBJECT), 1u);
        copy.close();
    }
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::FILE_OBJECT), 0u);
    expectStale(m_file);
}

// REQ-OSCFS-066: a copy closed through another copy stays closed when OSAL issues its id again
TEST_F(CfsFileTest, StaleCopyAfterIdReuse) {
    OsalStub::addFile("/cf/a.txt", "0123456789");
    OsalStub::addFile("/cf/b.txt", "abcdefghij");
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_WRITE, Overwrite::OVERWRITE), Status::OP_OK);
    const U32 stale_id = static_cast<CfsFileHandle*>(m_file.getHandle())->m_id;
    CfsFile copy(m_file);
    copy.close();
    // OSAL issues an id again once the 16 bit serial of the object type wraps
    CfsFile other;
    bool reused = false;
    for (U32 i = 0; (i < 0x10000) && not reused; i++) {
        ASSERT_EQ(other.open("/cf/b.txt", Mode::OPEN_WRITE, Overwrite::OVERWRITE), Status::OP_OK);
        reused = static_cast<CfsFileHandle*>(other.getHandle())->m_id == stale_id;
        if (not reused) {
            other.close();
        }
    }
    ASSERT_TRUE(reused);
    expectStale(m_file);
    // closing the stale copy leaves the unrelated file open and untouched
    m_file.close();
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::FILE_OBJECT), 1u);
    FwSizeType size = 3;
    EXPECT_EQ(other.write(reinterpret_cast<const U8*>("xyz"), size, Wait::WAIT), Status::OP_OK);
    EXPECT_EQ(OsalStub::fileContent("/cf/b.txt"), "xyzdefghij");
    EXPECT_EQ(OsalStub::fileContent("/cf/a.txt"), "0123456789");
    other.close();
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::FILE_OBJECT), 0u);
}

// REQ-OSCFS-066: closing twice, or closing a copy after the original, closes the OSAL file once
TEST_F(CfsFileTest, CloseOncePerOpen) {
    OsalStub::addFile("/cf/a.txt", "0123456789");
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::OP_OK);
    CfsFile copy(m_file);
    m_file.close();
    copy.close();
    copy.close();
    EXPECT_EQ(OsalStub::calls(OsalStub::CLOSE), 1u);
    // a reopened handle is current again
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::OP_OK);
    EXPECT_EQ(readAll(), "0123456789");
}

// REQ-OSCFS-066: a handle whose OSAL file was closed outside Os::File does not disturb a later file in its slot
TEST_F(CfsFileTest, StaleAfterExternalClose) {
    OsalStub::addFile("/cf/a.txt", "0123456789");
    OsalStub::addFile("/cf/b.txt", "abcdefghij");
    ASSERT_EQ(m_file.open("/cf/a.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::OP_OK);
    const U32 old_id = static_cast<CfsFileHandle*>(m_file.getHandle())->m_id;
    ASSERT_EQ(OS_close(OS_ObjectIdFromInteger(old_id)), OS_SUCCESS);
    // open files until one lands in the slot of the closed file
    osal_index_t old_slot = 0;
    ASSERT_EQ(OS_ObjectIdToArrayIndex(OS_OBJECT_TYPE_OS_STREAM, OS_ObjectIdFromInteger(old_id), &old_slot), OS_SUCCESS);
    CfsFile other;
    bool same_slot = false;
    for (U32 i = 0; (i < OS_MAX_NUM_OPEN_FILES) && not same_slot; i++) {
        ASSERT_EQ(other.open("/cf/b.txt", Mode::OPEN_READ, Overwrite::OVERWRITE), Status::OP_OK);
        osal_index_t slot = 0;
        const U32 id = static_cast<CfsFileHandle*>(other.getHandle())->m_id;
        ASSERT_EQ(OS_ObjectIdToArrayIndex(OS_OBJECT_TYPE_OS_STREAM, OS_ObjectIdFromInteger(id), &slot), OS_SUCCESS);
        same_slot = (slot == old_slot);
        if (not same_slot) {
            other.close();
        }
    }
    ASSERT_TRUE(same_slot);
    expectStale(m_file);
    m_file.close();
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::FILE_OBJECT), 1u);
    FwSizeType size = 0;
    EXPECT_EQ(other.size(size), Status::OP_OK);
    EXPECT_EQ(size, 10u);
    other.close();
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::FILE_OBJECT), 0u);
}

}  // namespace
