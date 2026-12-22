// ======================================================================
// \title FPrimeCfs/Os/Cfs/test/ut/CfsConsoleTests.cpp
// \brief unit tests for the OSAL implementation of Os::Console
// ======================================================================
#include <string>

#include "CfsOsalTest.hpp"
#include "FPrimeCfs/Os/Cfs/Console.hpp"

using Os::Cfs::Console::CfsConsole;

namespace {

class CfsConsoleTest : public CfsOsalTest {
  protected:
    std::string printed() {
        std::string all;
        for (const std::string& piece : OsalStub::printed()) {
            all += piece;
        }
        return all;
    }
    CfsConsole m_console;
};

// REQ-OSCFS-036: the message is written verbatim, `%` included, in one OS_printf call
TEST_F(CfsConsoleTest, WritesVerbatim) {
    const char message[] = "100% %s %d %n\n";
    m_console.writeMessage(message, sizeof(message) - 1);
    EXPECT_EQ(OsalStub::printed().size(), 1u);
    EXPECT_EQ(printed(), message);
}

// REQ-OSCFS-036: exactly `size` characters are written
TEST_F(CfsConsoleTest, WritesSizeCharacters) {
    m_console.writeMessage("abcdef", 3);
    EXPECT_EQ(printed(), "abc");
}

// REQ-OSCFS-036: nothing is written for an empty or null message
TEST_F(CfsConsoleTest, EmptyMessage) {
    m_console.writeMessage("abc", 0);
    m_console.writeMessage(nullptr, 5);
    m_console.writeMessage("", 4);
    EXPECT_EQ(OsalStub::calls(OsalStub::PRINTF), 0u);
    EXPECT_NE(m_console.getHandle(), nullptr);
}

// REQ-OSCFS-057: a message longer than the OSAL print buffer is written in consecutive pieces
TEST_F(CfsConsoleTest, LongMessageInPieces) {
    const size_t piece = OS_BUFFER_SIZE - 1;
    std::string message;
    for (size_t i = 0; i < (2 * piece) + 5; i++) {
        message += static_cast<char>('a' + (i % 26));
    }
    m_console.writeMessage(message.c_str(), message.size());
    EXPECT_EQ(OsalStub::printed().size(), 3u);
    EXPECT_EQ(printed(), message);
    // a message of exactly the piece size, and one character more
    OsalStub::reset();
    m_console.writeMessage(message.c_str(), piece);
    EXPECT_EQ(OsalStub::printed().size(), 1u);
    EXPECT_EQ(printed(), message.substr(0, piece));
    OsalStub::reset();
    m_console.writeMessage(message.c_str(), piece + 1);
    EXPECT_EQ(OsalStub::printed().size(), 2u);
    EXPECT_EQ(printed(), message.substr(0, piece + 1));
}

}  // namespace
