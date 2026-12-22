// ======================================================================
// \title  CfsSysLog.cpp
// \brief  Writer of messages to the cFE ES system log
// ======================================================================
#include "FPrimeCfs/CfsSysLog/CfsSysLog.hpp"

#include <cstring>

#include "Fw/Types/StringUtils.hpp"

namespace FPrimeCfs {

namespace {
//! Most message bytes one message's entries hold
constexpr FwSizeType SYSLOG_MESSAGE_CAPACITY = CfsSysLogCfg::SYSLOG_MAX_ENTRIES_PER_MESSAGE * SYSLOG_ENTRY_TEXT_SIZE;
}  // namespace

void CfsSysLog::write(const CHAR* text, FwSizeType size) {
    if (text == nullptr) {
        return;
    }
    const FwSizeType length = Fw::StringUtils::string_length(text, size);
    const bool cut = length > SYSLOG_MESSAGE_CAPACITY;
    // Message bytes written: all of an uncut message, or what the entries hold
    // beside the mark
    const FwSizeType textLength = cut ? (SYSLOG_MESSAGE_CAPACITY - SYSLOG_TRUNCATION_MARK_LENGTH) : length;
    const FwSizeType entries = cut ? CfsSysLogCfg::SYSLOG_MAX_ENTRIES_PER_MESSAGE
                                   : ((length + SYSLOG_ENTRY_TEXT_SIZE - 1) / SYSLOG_ENTRY_TEXT_SIZE);

    // textLength > (entries - 1) * SYSLOG_ENTRY_TEXT_SIZE: by the count of an
    // uncut message, and for a cut one because the mark fits in one entry
    // (static_assert in CfsSysLog.hpp). So remaining is positive and the mark
    // fits behind the last entry's text.
    for (FwSizeType entry = 0; entry < entries; entry++) {
        CHAR entryText[SYSLOG_ENTRY_TEXT_SIZE + 1] = {};
        const FwSizeType offset = entry * SYSLOG_ENTRY_TEXT_SIZE;
        const FwSizeType remaining = textLength - offset;
        const FwSizeType count = (remaining < SYSLOG_ENTRY_TEXT_SIZE) ? remaining : SYSLOG_ENTRY_TEXT_SIZE;
        (void)::memcpy(entryText, &text[offset], static_cast<size_t>(count));
        FwSizeType end = count;
        if (cut && ((entry + 1) == entries)) {
            (void)::memcpy(&entryText[count], SYSLOG_TRUNCATION_MARK,
                           static_cast<size_t>(SYSLOG_TRUNCATION_MARK_LENGTH));
            end += SYSLOG_TRUNCATION_MARK_LENGTH;
        }
        entryText[end] = '\0';
        // Status discarded: one attempt per entry, no retry, assert or wait
        // (REQ-CFSSYSLOG-007, -008)
        (void)CFE_ES_WriteToSysLog("%s", entryText);
    }
}

void CfsSysLog::write(const Fw::ConstStringBase& message) {
    CfsSysLog::write(message.toChar(), static_cast<FwSizeType>(message.length()));
}

}  // namespace FPrimeCfs
