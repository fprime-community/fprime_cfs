// ======================================================================
// \title FPrimeCfs/Os/Cfs/RawTime.hpp
// \brief OSAL monotonic clock implementation of Os::RawTime
// ======================================================================
#ifndef FPRIMECFS_OS_CFS_RAWTIME_HPP
#define FPRIMECFS_OS_CFS_RAWTIME_HPP

#include <Os/Interfaces/RawTimeInterface.hpp>

namespace Os {
namespace Cfs {
namespace RawTime {

//! \brief captured OSAL monotonic time
struct CfsRawTimeHandle : public RawTimeHandle {
    U32 m_seconds = 0;      //!< whole seconds of the captured time
    U32 m_nanoseconds = 0;  //!< nanoseconds within the second, 0 to 999999999
};

//! \brief Os::RawTime implemented on the OSAL monotonic clock (OS_GetMonotonicTime)
//!
//! Every `RawTimeSource` reads the OSAL monotonic clock.
class CfsRawTime : public RawTimeInterface {
  public:
    //! \brief constructor
    CfsRawTime() = default;

    //! \brief constructor from a source; the source is not used
    explicit CfsRawTime(RawTimeSource source);

    //! \brief destructor
    ~CfsRawTime() override = default;

    //! \brief return the underlying handle (implementation specific)
    //! \return internal handle representation
    RawTimeHandle* getHandle() override;

    //! \brief capture the current OSAL monotonic time
    //! \return OP_OK, OTHER_ERROR when OS_GetMonotonicTime fails, or OP_OVERFLOW when the
    //!         seconds do not fit in 32 bits; the captured time is unchanged on failure
    Status now() override;

    //! \brief absolute difference between this and another captured time
    //! \param other: the other captured time
    //! \param interval: (output) difference, truncated to microseconds
    //! \return OP_OK
    Status getTimeInterval(const RawTimeInterface& other, Fw::TimeInterval& interval) const override;

    //! \brief serialize the captured time as seconds then nanoseconds, each a U32
    //! \param buffer: buffer to serialize into
    //! \param mode: endianness
    //! \return serialization status
    Fw::SerializeStatus serializeTo(Fw::SerialBufferBase& buffer,
                                    Fw::Endianness mode = Fw::Endianness::BIG) const override;

    //! \brief deserialize a captured time; unchanged when the buffer is too short
    //! \param buffer: buffer to deserialize from
    //! \param mode: endianness
    //! \return deserialization status
    Fw::SerializeStatus deserializeFrom(Fw::SerialBufferBase& buffer,
                                        Fw::Endianness mode = Fw::Endianness::BIG) override;

  private:
    CfsRawTimeHandle m_handle;  //!< captured time
};

}  // namespace RawTime
}  // namespace Cfs
}  // namespace Os
#endif
