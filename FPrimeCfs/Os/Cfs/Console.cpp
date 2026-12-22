// ======================================================================
// \title FPrimeCfs/Os/Cfs/Console.cpp
// \brief OSAL console (OS_printf) implementation of Os::Console
// ======================================================================
#include "FPrimeCfs/Os/Cfs/Console.hpp"
#include "FPrimeCfs/Os/Cfs/Osal.hpp"
#include "Fw/Types/StringUtils.hpp"

namespace Os {
namespace Cfs {
namespace Console {

//! Largest piece OS_printf writes without truncation: its buffer less the terminator
static constexpr FwSizeType MAX_PIECE_SIZE = OS_BUFFER_SIZE - 1;
static_assert(OS_BUFFER_SIZE >= 2, "OS_printf buffer must hold at least one character");

void CfsConsole::writeMessage(const CHAR* message, const FwSizeType size) {
    if (message == nullptr) {
        return;
    }
    // OS_printf stops at a null character, so write only up to the first one
    const FwSizeType length = Fw::StringUtils::string_length(message, size);
    FwSizeType written = 0;
    while (written < length) {
        const FwSizeType remaining = length - written;
        const FwSizeType piece = (remaining < MAX_PIECE_SIZE) ? remaining : MAX_PIECE_SIZE;
        // piece is at most OS_BUFFER_SIZE - 1, so it fits in an int precision
        OS_printf("%.*s", static_cast<int>(piece), &message[written]);
        written += piece;
    }
}

ConsoleHandle* CfsConsole::getHandle() {
    return &this->m_handle;
}

}  // namespace Console
}  // namespace Cfs
}  // namespace Os
