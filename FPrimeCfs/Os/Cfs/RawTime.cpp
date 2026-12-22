// ======================================================================
// \title FPrimeCfs/Os/Cfs/RawTime.cpp
// \brief OSAL monotonic clock implementation of Os::RawTime
// ======================================================================
#include "FPrimeCfs/Os/Cfs/RawTime.hpp"
#include <limits>
#include "FPrimeCfs/Os/Cfs/Osal.hpp"
#include "Fw/Types/Assert.hpp"

namespace Os {
namespace Cfs {
namespace RawTime {

static constexpr U32 NANOSECONDS_PER_SECOND = 1000000000U;

CfsRawTime::CfsRawTime(RawTimeSource source) {
    (void)source;
}

RawTimeHandle* CfsRawTime::getHandle() {
    return &this->m_handle;
}

CfsRawTime::Status CfsRawTime::now() {
    OS_time_t time;
    const int32 status = OS_GetMonotonicTime(&time);
    if (status != OS_SUCCESS) {
        return Status::OTHER_ERROR;
    }
    const int64 seconds = OS_TimeGetTotalSeconds(time);
    const uint32 nanoseconds = OS_TimeGetNanosecondsPart(time);
    if ((seconds < 0) || (seconds > static_cast<int64>(std::numeric_limits<U32>::max())) ||
        (nanoseconds >= NANOSECONDS_PER_SECOND)) {
        return Status::OP_OVERFLOW;
    }
    this->m_handle.m_seconds = static_cast<U32>(seconds);
    this->m_handle.m_nanoseconds = nanoseconds;
    return Status::OP_OK;
}

CfsRawTime::Status CfsRawTime::getTimeInterval(const RawTimeInterface& other, Fw::TimeInterval& interval) const {
    // Os::RawTime is selected for the whole build, so the other handle is a CfsRawTimeHandle
    const CfsRawTimeHandle* other_handle =
        static_cast<const CfsRawTimeHandle*>(const_cast<RawTimeInterface&>(other).getHandle());
    FW_ASSERT(other_handle != nullptr);
    const CfsRawTimeHandle* later = &this->m_handle;
    const CfsRawTimeHandle* earlier = other_handle;
    if ((later->m_seconds < earlier->m_seconds) ||
        ((later->m_seconds == earlier->m_seconds) && (later->m_nanoseconds < earlier->m_nanoseconds))) {
        later = other_handle;
        earlier = &this->m_handle;
    }
    U32 seconds = later->m_seconds - earlier->m_seconds;
    U32 nanoseconds = 0;
    if (later->m_nanoseconds < earlier->m_nanoseconds) {
        // later is after earlier, so seconds is at least 1 here
        seconds -= 1;
        nanoseconds = later->m_nanoseconds + (NANOSECONDS_PER_SECOND - earlier->m_nanoseconds);
    } else {
        nanoseconds = later->m_nanoseconds - earlier->m_nanoseconds;
    }
    interval.set(seconds, nanoseconds / 1000U);
    return Status::OP_OK;
}

Fw::SerializeStatus CfsRawTime::serializeTo(Fw::SerialBufferBase& buffer, Fw::Endianness mode) const {
    static_assert(CfsRawTime::SERIALIZED_SIZE >= 2 * sizeof(U32),
                  "CfsRawTime requires a serialization size of at least 2 * sizeof(U32)");
    const Fw::SerializeStatus status = buffer.serializeFrom(this->m_handle.m_seconds, mode);
    if (status != Fw::SerializeStatus::FW_SERIALIZE_OK) {
        return status;
    }
    return buffer.serializeFrom(this->m_handle.m_nanoseconds, mode);
}

Fw::SerializeStatus CfsRawTime::deserializeFrom(Fw::SerialBufferBase& buffer, Fw::Endianness mode) {
    U32 seconds = 0;
    U32 nanoseconds = 0;
    // Checked first so a short buffer is reported the same way whatever its length
    if (buffer.getDeserializeSizeLeft() < (2 * sizeof(U32))) {
        return Fw::SerializeStatus::FW_DESERIALIZE_BUFFER_EMPTY;
    }
    Fw::SerializeStatus status = buffer.deserializeTo(seconds, mode);
    if (status != Fw::SerializeStatus::FW_SERIALIZE_OK) {
        return status;
    }
    status = buffer.deserializeTo(nanoseconds, mode);
    if (status != Fw::SerializeStatus::FW_SERIALIZE_OK) {
        return status;
    }
    if (nanoseconds >= NANOSECONDS_PER_SECOND) {
        return Fw::SerializeStatus::FW_DESERIALIZE_FORMAT_ERROR;
    }
    this->m_handle.m_seconds = seconds;
    this->m_handle.m_nanoseconds = nanoseconds;
    return Fw::SerializeStatus::FW_SERIALIZE_OK;
}

}  // namespace RawTime
}  // namespace Cfs
}  // namespace Os
