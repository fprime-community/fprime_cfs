// ======================================================================
// \title  CfsSysLogTestMain.cpp
// \brief  Unit tests of the CfsSysLog writer
// ======================================================================
#include <thread>

#include "CfsSysLogTester.hpp"
#include "Fw/Types/String.hpp"

namespace FPrimeCfs {

namespace {
const FwSizeType ENTRY = SYSLOG_ENTRY_TEXT_SIZE;
const FwSizeType MAX_ENTRIES = CfsSysLogCfg::SYSLOG_MAX_ENTRIES_PER_MESSAGE;
const FwSizeType CAPACITY = ENTRY * MAX_ENTRIES;
const std::string MARK(SYSLOG_TRUNCATION_MARK);
} // namespace

// ----------------------------------------------------------------------
// Writer
// ----------------------------------------------------------------------

// REQ-CFSSYSLOG-001
TEST_F(CfsSysLogTester, WritesMessage) {
  CfsSysLog::write("hello", 6);
  ASSERT_EQ(texts(), std::vector<std::string>({"hello"}));
}

// REQ-CFSSYSLOG-001
TEST_F(CfsSysLogTester, WritesFwString) {
  const Fw::String message("FATAL 0x1234 announced");
  CfsSysLog::write(message);
  ASSERT_EQ(texts(), std::vector<std::string>({"FATAL 0x1234 announced"}));
}

// REQ-CFSSYSLOG-002
TEST_F(CfsSysLogTester, WritesFormatSpecifiersVerbatim) {
  const std::string message = "100%% %s %d %n %x";
  CfsSysLog::write(message.c_str(), message.size());
  const CfeStub::State state = CfeStub::get();
  ASSERT_EQ(state.entries.size(), 1U);
  ASSERT_EQ(state.entries[0].spec, "%s");
  ASSERT_EQ(state.entries[0].text, message);
}

// REQ-CFSSYSLOG-003
TEST_F(CfsSysLogTester, EndsAtSizeBeforeNul) {
  CfsSysLog::write("abcdef", 3);
  ASSERT_EQ(texts(), std::vector<std::string>({"abc"}));
}

// REQ-CFSSYSLOG-003
TEST_F(CfsSysLogTester, EndsAtNulBeforeSize) {
  const char message[] = "abc\0def";
  CfsSysLog::write(message, sizeof message);
  ASSERT_EQ(texts(), std::vector<std::string>({"abc"}));
}

// REQ-CFSSYSLOG-003: no byte at or past size is read (the buffer has no NUL)
TEST_F(CfsSysLogTester, EndsAtSizeWithoutNul) {
  const char message[4] = {'w', 'x', 'y', 'z'};
  CfsSysLog::write(message, sizeof message);
  ASSERT_EQ(texts(), std::vector<std::string>({"wxyz"}));
}

// REQ-CFSSYSLOG-004, REQ-CFSSYSLOG-005: boundaries of one entry
TEST_F(CfsSysLogTester, EntryBoundaries) {
  const std::string oneShort = pattern(ENTRY - 1);
  CfsSysLog::write(oneShort.c_str(), oneShort.size());
  ASSERT_EQ(texts(), std::vector<std::string>({oneShort}));

  CfeStub::reset();
  const std::string exact = pattern(ENTRY);
  CfsSysLog::write(exact.c_str(), exact.size());
  ASSERT_EQ(texts(), std::vector<std::string>({exact}));

  if (MAX_ENTRIES >= 2) {
    CfeStub::reset();
    const std::string oneOver = pattern(ENTRY + 1);
    CfsSysLog::write(oneOver.c_str(), oneOver.size());
    ASSERT_EQ(texts(), std::vector<std::string>(
                           {oneOver.substr(0, ENTRY), oneOver.substr(ENTRY)}));
  }
}

// REQ-CFSSYSLOG-004, REQ-CFSSYSLOG-005: every length up to the capacity
TEST_F(CfsSysLogTester, UncutMessageIsFewestEntries) {
  for (FwSizeType length = 1; length <= CAPACITY; length++) {
    CfeStub::reset();
    const std::string message = pattern(length);
    CfsSysLog::write(message.c_str(), message.size());
    const std::vector<std::string> entries = texts();
    ASSERT_EQ(entries.size(), (length + ENTRY - 1) / ENTRY)
        << "length " << length;
    std::string joined;
    for (const std::string &entry : entries) {
      ASSERT_LE(entry.size(), ENTRY) << "length " << length;
      joined += entry;
    }
    ASSERT_EQ(joined, message) << "length " << length;
  }
}

// REQ-CFSSYSLOG-004, REQ-CFSSYSLOG-011: a message that fits exactly has no mark
TEST_F(CfsSysLogTester, ExactFitHasNoMark) {
  const std::string message = pattern(CAPACITY);
  CfsSysLog::write(message.c_str(), message.size());
  const std::vector<std::string> entries = texts();
  ASSERT_EQ(entries.size(), MAX_ENTRIES);
  ASSERT_EQ(entries.back(), message.substr(CAPACITY - ENTRY));
}

// REQ-CFSSYSLOG-006
TEST_F(CfsSysLogTester, NoEntryForEmptyMessages) {
  CfsSysLog::write(nullptr, 10);
  CfsSysLog::write("abc", 0);
  CfsSysLog::write("", 1);
  const char nulLeading[] = "\0abc";
  CfsSysLog::write(nulLeading, sizeof nulLeading);
  CfsSysLog::write(Fw::String(""));
  ASSERT_TRUE(texts().empty());
}

// REQ-CFSSYSLOG-007, REQ-CFSSYSLOG-008
TEST_F(CfsSysLogTester, EachEntryOnceWhateverTheStatus) {
  const CFE_Status_t statuses[] = {CFE_SUCCESS, CFE_ES_ERR_SYS_LOG_FULL,
                                   CFE_ES_ERR_SYS_LOG_TRUNCATED};
  const std::string message = pattern(CAPACITY);
  for (const CFE_Status_t status : statuses) {
    CfeStub::reset();
    CfeStub::State state = CfeStub::get();
    state.writeStatus = status;
    CfeStub::set(state);
    CfsSysLog::write(message.c_str(), message.size());
    state = CfeStub::get();
    ASSERT_EQ(state.entries.size(), MAX_ENTRIES) << "status " << status;
    for (FwSizeType entry = 0; entry < MAX_ENTRIES; entry++) {
      ASSERT_EQ(state.entries[entry].text, message.substr(entry * ENTRY, ENTRY))
          << "status " << status;
    }
  }
}

// REQ-CFSSYSLOG-009
TEST_F(CfsSysLogTester, ConcurrentWritersKeepEntriesWholeAndOrdered) {
  const FwSizeType writers = 4;
  const FwSizeType repeats = 200;
  std::vector<std::string> messages;
  for (FwSizeType writer = 0; writer < writers; writer++) {
    messages.push_back(std::string(CAPACITY, static_cast<char>('A' + writer))
                           .replace(0, 5, pattern(5)));
  }
  std::vector<std::thread> threads;
  for (FwSizeType writer = 0; writer < writers; writer++) {
    threads.emplace_back([writer, &messages]() {
      CfeStub::setTaskId(static_cast<osal_id_t>(writer + 1));
      for (FwSizeType repeat = 0; repeat < repeats; repeat++) {
        CfsSysLog::write(messages[writer].c_str(), messages[writer].size());
      }
    });
  }
  for (std::thread &thread : threads) {
    thread.join();
  }
  const CfeStub::State state = CfeStub::get();
  ASSERT_EQ(state.entries.size(), writers * repeats * MAX_ENTRIES);
  std::vector<FwSizeType> seen(writers, 0);
  for (const CfeStub::Entry &entry : state.entries) {
    const FwSizeType writer = entry.task - 1;
    ASSERT_LT(writer, writers);
    const FwSizeType position = seen[writer] % MAX_ENTRIES;
    ASSERT_EQ(entry.text, messages[writer].substr(position * ENTRY, ENTRY));
    seen[writer]++;
  }
  for (FwSizeType writer = 0; writer < writers; writer++) {
    ASSERT_EQ(seen[writer], repeats * MAX_ENTRIES);
  }
}

// REQ-CFSSYSLOG-005, REQ-CFSSYSLOG-010, REQ-CFSSYSLOG-011
TEST_F(CfsSysLogTester, CutMessageEndsWithMark) {
  const FwSizeType lengths[] = {CAPACITY + 1, CAPACITY + ENTRY, 4 * CAPACITY};
  for (const FwSizeType length : lengths) {
    CfeStub::reset();
    const std::string message = pattern(length);
    CfsSysLog::write(message.c_str(), message.size());
    const std::vector<std::string> entries = texts();
    ASSERT_EQ(entries.size(), MAX_ENTRIES) << "length " << length;
    std::string joined;
    for (const std::string &entry : entries) {
      ASSERT_LE(entry.size(), ENTRY) << "length " << length;
      joined += entry;
    }
    ASSERT_EQ(joined, message.substr(0, CAPACITY - MARK.size()) + MARK)
        << "length " << length;
  }
}

} // namespace FPrimeCfs

int main(int argc, char **argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
