// ======================================================================
// \title FPrimeCfs/Os/Cfs/test/ut/CfsRawTimeTests.cpp
// \brief unit tests for the OSAL implementation of Os::RawTime
// ======================================================================
#include "CfsOsalTest.hpp"
#include "FPrimeCfs/Os/Cfs/RawTime.hpp"
#include "Fw/Types/Serializable.hpp"

using Os::Cfs::RawTime::CfsRawTime;
using Os::Cfs::RawTime::CfsRawTimeHandle;
using Status = Os::RawTimeInterface::Status;

namespace {

class CfsRawTimeTest : public CfsOsalTest {
  protected:
    CfsRawTime at(int64 seconds, uint32 nanoseconds) {
        OsalStub::setMonotonicTime(seconds, nanoseconds);
        CfsRawTime time;
        EXPECT_EQ(time.now(), Status::OP_OK);
        return time;
    }
    void expectInterval(const CfsRawTime& a, const CfsRawTime& b, U32 seconds, U32 useconds) {
        Fw::TimeInterval interval(99, 99);
        EXPECT_EQ(a.getTimeInterval(b, interval), Status::OP_OK);
        EXPECT_EQ(interval.getSeconds(), seconds);
        EXPECT_EQ(interval.getUSeconds(), useconds);
    }
};

// REQ-OSCFS-032: now captures the OSAL monotonic clock, whatever the source
TEST_F(CfsRawTimeTest, Now) {
    OsalStub::setMonotonicTime(1234, 567000100);
    CfsRawTime time(Os::RawTimeSource::RAWTIME_DEFAULT);
    ASSERT_EQ(time.now(), Status::OP_OK);
    const CfsRawTimeHandle* handle = static_cast<CfsRawTimeHandle*>(time.getHandle());
    EXPECT_EQ(handle->m_seconds, 1234u);
    EXPECT_EQ(handle->m_nanoseconds, 567000100u);
    EXPECT_EQ(OsalStub::calls(OsalStub::GET_MONOTONIC_TIME), 1u);
}

// REQ-OSCFS-035: a failed clock read returns OTHER_ERROR and keeps the captured time
TEST_F(CfsRawTimeTest, NowFails) {
    CfsRawTime time = at(10, 500);
    OsalStub::setMonotonicTime(20, 0);
    OsalStub::inject(OsalStub::GET_MONOTONIC_TIME, OS_ERROR);
    EXPECT_EQ(time.now(), Status::OTHER_ERROR);
    expectInterval(time, at(10, 500), 0, 0);
}

// REQ-OSCFS-055: a clock value outside the stored range returns OP_OVERFLOW
TEST_F(CfsRawTimeTest, NowOverflow) {
    CfsRawTime time = at(0xFFFFFFFFLL, 0);
    OsalStub::setMonotonicTime(0x100000000LL, 0);
    EXPECT_EQ(time.now(), Status::OP_OVERFLOW);
    OsalStub::setMonotonicTime(-1, 0);
    EXPECT_EQ(time.now(), Status::OP_OVERFLOW);
    // between -1 s and 0: whole seconds are zero and only the nanosecond part is out of range
    OsalStub::setMonotonicTime(-1, 500000000);
    EXPECT_EQ(time.now(), Status::OP_OVERFLOW);
    expectInterval(time, at(0xFFFFFFFFLL, 0), 0, 0);
}

// REQ-OSCFS-033, 064: the interval is the absolute difference, in either order
TEST_F(CfsRawTimeTest, GetTimeInterval) {
    const CfsRawTime early = at(10, 900000000);
    const CfsRawTime late = at(12, 100000000);
    expectInterval(late, early, 1, 200000);
    expectInterval(early, late, 1, 200000);
    expectInterval(early, early, 0, 0);
    expectInterval(at(5, 1000), at(5, 999000), 0, 998);
    expectInterval(at(7, 250000000), at(3, 250000000), 4, 0);
    // sub-microsecond differences truncate
    expectInterval(at(1, 900), at(1, 0), 0, 0);
    // the largest representable difference
    expectInterval(at(0xFFFFFFFFLL, 999999900), at(0, 0), 0xFFFFFFFFu, 999999);
}

// REQ-OSCFS-034: a captured time survives serialization in either byte order
TEST_F(CfsRawTimeTest, SerializeRoundTrip) {
    const CfsRawTime time = at(0x01020304, 0x05060708 - (0x05060708 % 100));
    U8 storage[CfsRawTime::SERIALIZED_SIZE];
    for (const Fw::Endianness mode : {Fw::Endianness::BIG, Fw::Endianness::LITTLE}) {
        Fw::ExternalSerializeBuffer buffer(storage, sizeof(storage));
        ASSERT_EQ(time.serializeTo(buffer, mode), Fw::FW_SERIALIZE_OK);
        EXPECT_EQ(buffer.getSize(), 8u);
        EXPECT_EQ(storage[0], (mode == Fw::Endianness::BIG) ? 0x01 : 0x04);
        CfsRawTime copy;
        ASSERT_EQ(copy.deserializeFrom(buffer, mode), Fw::FW_SERIALIZE_OK);
        expectInterval(time, copy, 0, 0);
        const CfsRawTimeHandle* handle = static_cast<CfsRawTimeHandle*>(copy.getHandle());
        EXPECT_EQ(handle->m_seconds, 0x01020304u);
    }
}

// REQ-OSCFS-034: serialization into a buffer that is too small fails
TEST_F(CfsRawTimeTest, SerializeNoRoom) {
    const CfsRawTime time = at(1, 2);
    U8 storage[8];
    Fw::ExternalSerializeBuffer none(storage, 3);
    EXPECT_EQ(time.serializeTo(none), Fw::FW_SERIALIZE_NO_ROOM_LEFT);
    Fw::ExternalSerializeBuffer half(storage, 7);
    EXPECT_EQ(time.serializeTo(half), Fw::FW_SERIALIZE_NO_ROOM_LEFT);
}

// REQ-OSCFS-056: deserialization from a short buffer fails and keeps the captured time
TEST_F(CfsRawTimeTest, DeserializeShort) {
    CfsRawTime time = at(50, 600);
    U8 storage[8] = {0, 0, 0, 9, 0, 0, 0, 9};
    for (const Fw::Serializable::SizeType length : {0u, 3u, 4u, 7u}) {
        Fw::ExternalSerializeBuffer buffer(storage, sizeof(storage));
        ASSERT_EQ(buffer.setBuffLen(length), Fw::FW_SERIALIZE_OK);
        EXPECT_EQ(time.deserializeFrom(buffer), Fw::FW_DESERIALIZE_BUFFER_EMPTY) << length;
        expectInterval(time, at(50, 600), 0, 0);
    }
}

// REQ-OSCFS-065: nanoseconds of a second or more are rejected
TEST_F(CfsRawTimeTest, DeserializeBadNanoseconds) {
    CfsRawTime time = at(50, 600);
    // 1000000000 = 0x3B9ACA00
    U8 storage[8] = {0, 0, 0, 9, 0x3B, 0x9A, 0xCA, 0x00};
    Fw::ExternalSerializeBuffer buffer(storage, sizeof(storage));
    ASSERT_EQ(buffer.setBuffLen(8), Fw::FW_SERIALIZE_OK);
    EXPECT_EQ(time.deserializeFrom(buffer), Fw::FW_DESERIALIZE_FORMAT_ERROR);
    expectInterval(time, at(50, 600), 0, 0);
    // 999999999 is accepted
    U8 valid[8] = {0, 0, 0, 9, 0x3B, 0x9A, 0xC9, 0xFF};
    Fw::ExternalSerializeBuffer valid_buffer(valid, sizeof(valid));
    ASSERT_EQ(valid_buffer.setBuffLen(8), Fw::FW_SERIALIZE_OK);
    EXPECT_EQ(time.deserializeFrom(valid_buffer), Fw::FW_SERIALIZE_OK);
    const CfsRawTimeHandle* handle = static_cast<CfsRawTimeHandle*>(time.getHandle());
    EXPECT_EQ(handle->m_seconds, 9u);
    EXPECT_EQ(handle->m_nanoseconds, 999999999u);
}

}  // namespace
