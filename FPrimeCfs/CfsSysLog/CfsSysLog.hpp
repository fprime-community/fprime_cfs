// ======================================================================
// \title  CfsSysLog.hpp
// \brief  Writer of messages to the cFE ES system log
// ======================================================================
#ifndef FPRIMECFS_CFSSYSLOG_HPP
#define FPRIMECFS_CFSSYSLOG_HPP

#include "FPrimeCfsConfig/CfsSysLogCfg.hpp"
#include "Fw/FPrimeBasicTypes.hpp"
#include "Fw/Types/ConstStringBase.hpp"

namespace FPrimeCfs {

//! Bytes of message text cFE keeps in one system log entry, terminating NUL not
//! counted
constexpr FwSizeType SYSLOG_ENTRY_TEXT_SIZE = static_cast<FwSizeType>(CFE_MISSION_EVS_MAX_MESSAGE_LENGTH);

//! Text ending the last entry of a message cut at
//! SYSLOG_MAX_ENTRIES_PER_MESSAGE entries
constexpr CHAR SYSLOG_TRUNCATION_MARK[] = "[trunc]";

//! Length of SYSLOG_TRUNCATION_MARK, terminating NUL not counted
constexpr FwSizeType SYSLOG_TRUNCATION_MARK_LENGTH = static_cast<FwSizeType>(sizeof(SYSLOG_TRUNCATION_MARK)) - 1;

static_assert(CfsSysLogCfg::SYSLOG_MAX_ENTRIES_PER_MESSAGE >= 1, "SYSLOG_MAX_ENTRIES_PER_MESSAGE must be at least 1");
static_assert(SYSLOG_TRUNCATION_MARK_LENGTH <= SYSLOG_ENTRY_TEXT_SIZE,
              "SYSLOG_TRUNCATION_MARK must fit in one system log entry");

//! \brief Writer of messages to the cFE ES system log
//!
//! Splits a message into entries of at most SYSLOG_ENTRY_TEXT_SIZE bytes. A
//! message longer than SYSLOG_MAX_ENTRIES_PER_MESSAGE entries is cut and its
//! last entry ends with SYSLOG_TRUNCATION_MARK. The cFE status is discarded:
//! the writer never asserts, retries or waits on it.
class CfsSysLog {
  public:
    //! Write a message: at most size bytes of text, ending at the first NUL
    //! \param text: message text; nullptr writes nothing
    //! \param size: most bytes read from text
    static void write(const CHAR* text, FwSizeType size);

    //! Write an F Prime string
    //! \param message: message text
    static void write(const Fw::ConstStringBase& message);
};

}  // namespace FPrimeCfs

#endif
