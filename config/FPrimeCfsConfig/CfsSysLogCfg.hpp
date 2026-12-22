// ======================================================================
// \title  CfsSysLogCfg.hpp
// \brief  Configuration of the cFE ES system log writer (FPrimeCfs/CfsSysLog)
// ======================================================================
#ifndef FPRIMECFS_CFSSYSLOGCFG_HPP
#define FPRIMECFS_CFSSYSLOGCFG_HPP

#include "Fw/FPrimeBasicTypes.hpp"

// A project override must keep this include: the module takes cFE from it
extern "C" {
#include "cfe.h"
}

namespace FPrimeCfs {
namespace CfsSysLogCfg {

//! Most system log entries written for one message. The default holds a full
//! Fw::String.
constexpr FwSizeType SYSLOG_MAX_ENTRIES_PER_MESSAGE =
    static_cast<FwSizeType>(FW_FIXED_LENGTH_STRING_SIZE) / static_cast<FwSizeType>(CFE_MISSION_EVS_MAX_MESSAGE_LENGTH) +
    1;

}  // namespace CfsSysLogCfg
}  // namespace FPrimeCfs

#endif
