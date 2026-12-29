// ======================================================================
// \title  CfsSystemTime.cpp
// \brief  cpp file for CfsSystemTime component implementation class
// ======================================================================

#include "FPrimeCfs/CfsSystemTime/CfsSystemTime.hpp"
#include "Fw/FPrimeBasicTypes.hpp"

// Some cFE versions (e.g. draco) use compound literals in inline functions,
// which is a GCC extension when compiled as C++
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
extern "C" {
    #include "cfe.h"
    #include "cfe_time.h"  // for CFE_TIME_GetTime and subsecond conversions
}
#pragma GCC diagnostic pop

namespace FPrimeCfs {

namespace {

//! Days from 1970-01-01 to January 1st of a year (Gregorian calendar, year >= 1970)
constexpr I64 daysToYear(I64 year) {
    return (365 * (year - 1970)) + ((year - 1969) / 4) - ((year - 1901) / 100) + ((year - 1601) / 400);
}

//! The cFE mission epoch as Unix time in seconds
constexpr I64 CFE_EPOCH_UNIX_SECONDS =
    ((((((daysToYear(CFE_MISSION_TIME_EPOCH_YEAR) + CFE_MISSION_TIME_EPOCH_DAY - 1) * 24) +
        CFE_MISSION_TIME_EPOCH_HOUR) *
       60) +
      CFE_MISSION_TIME_EPOCH_MINUTE) *
     60) +
    CFE_MISSION_TIME_EPOCH_SECOND;

// The dictionary tells the ground the epoch of TB_CFS_TIME: it must be the epoch cFE counts from
static_assert(TimeBaseEpoch::TB_CFS_TIME == CFE_EPOCH_UNIX_SECONDS,
              "TimeBaseEpoch.TB_CFS_TIME (FpConfig.fpp) is not the cFE mission epoch CFE_MISSION_TIME_EPOCH_*");
static_assert(CFE_MISSION_TIME_EPOCH_MICROS == 0,
              "TimeBaseEpoch.TB_CFS_TIME is in whole seconds: CFE_MISSION_TIME_EPOCH_MICROS must be 0");

}  // namespace

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

CfsSystemTime ::CfsSystemTime(const char* const compName) : CfsSystemTimeComponentBase(compName) {}

CfsSystemTime ::~CfsSystemTime() {}

// ----------------------------------------------------------------------
// Handler implementations for user-defined typed input ports
// ----------------------------------------------------------------------

void CfsSystemTime ::timeGetPort_handler(FwIndexType portNum, Fw::Time& time) {
    const CFE_TIME_SysTime_t cfsTime = CFE_TIME_GetTime();
    time.set(TimeBase::TB_CFS_TIME, static_cast<U32>(cfsTime.Seconds),
             static_cast<U32>(CFE_TIME_Sub2MicroSecs(cfsTime.Subseconds)));
}

CfsTime CfsSystemTime ::cfsTimeConvert_handler(FwIndexType portNum, const Fw::Time& time) {
    return CfsTime(time.getSeconds(), CFE_TIME_Micro2SubSecs(time.getUSeconds()));
}

}  // namespace FPrimeCfs
