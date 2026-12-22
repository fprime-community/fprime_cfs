// ======================================================================
// \title  CfsSysLogTestMain.cpp
// \brief  Unit tests of the CfsSysLog writer and assert hook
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
}  // namespace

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
        ASSERT_EQ(texts(), std::vector<std::string>({oneOver.substr(0, ENTRY), oneOver.substr(ENTRY)}));
    }
}

// REQ-CFSSYSLOG-004, REQ-CFSSYSLOG-005: every length up to the capacity
TEST_F(CfsSysLogTester, UncutMessageIsFewestEntries) {
    for (FwSizeType length = 1; length <= CAPACITY; length++) {
        CfeStub::reset();
        const std::string message = pattern(length);
        CfsSysLog::write(message.c_str(), message.size());
        const std::vector<std::string> entries = texts();
        ASSERT_EQ(entries.size(), (length + ENTRY - 1) / ENTRY) << "length " << length;
        std::string joined;
        for (const std::string& entry : entries) {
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
    const CFE_Status_t statuses[] = {CFE_SUCCESS, CFE_ES_ERR_SYS_LOG_FULL, CFE_ES_ERR_SYS_LOG_TRUNCATED};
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
            ASSERT_EQ(state.entries[entry].text, message.substr(entry * ENTRY, ENTRY)) << "status " << status;
        }
        ASSERT_TRUE(state.delays.empty()) << "status " << status;
        ASSERT_TRUE(state.exitStatuses.empty()) << "status " << status;
    }
}

// REQ-CFSSYSLOG-009
TEST_F(CfsSysLogTester, ConcurrentWritersKeepEntriesWholeAndOrdered) {
    const FwSizeType writers = 4;
    const FwSizeType repeats = 200;
    std::vector<std::string> messages;
    for (FwSizeType writer = 0; writer < writers; writer++) {
        messages.push_back(std::string(CAPACITY, static_cast<char>('A' + writer)).replace(0, 5, pattern(5)));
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
    for (std::thread& thread : threads) {
        thread.join();
    }
    const CfeStub::State state = CfeStub::get();
    ASSERT_EQ(state.entries.size(), writers * repeats * MAX_ENTRIES);
    std::vector<FwSizeType> seen(writers, 0);
    for (const CfeStub::Entry& entry : state.entries) {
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
        for (const std::string& entry : entries) {
            ASSERT_LE(entry.size(), ENTRY) << "length " << length;
            joined += entry;
        }
        ASSERT_EQ(joined, message.substr(0, CAPACITY - MARK.size()) + MARK) << "length " << length;
    }
}

// ----------------------------------------------------------------------
// Assert hook
// ----------------------------------------------------------------------

// REQ-CFSSYSLOG-013
TEST_F(CfsSysLogTester, HookWritesAssertText) {
    reinstall(nullptr);
    hook().reportAssert(TEST_ASSERT_FILE, 42, 2, 7, 9, 0, 0, 0, 0);
    ASSERT_EQ(texts(), std::vector<std::string>({assertText(42, 2, 7, 9)}));
}

// REQ-CFSSYSLOG-013: the registered hook is the one Fw::SwAssert calls
TEST_F(CfsSysLogTester, FwAssertReachesHook) {
    reinstall(&this->m_recorder);
    const FwAssertArgType value = 5;
    FW_ASSERT(value == 6, value);
    // The text holds the path of this file, so its length depends on where the sources are
    // checked out: a long path spreads the text over more than one entry
    std::string text;
    for (const std::string& entry : texts()) {
        text += entry;
    }
    ASSERT_LE(text.size(), CAPACITY);
    ASSERT_EQ(texts().size(), (text.size() + ENTRY - 1) / ENTRY);
    // File and line are those of the FW_ASSERT above; the text ends with its argument
    ASSERT_EQ(text.find("Assert: "), 0U);
    const std::string argument = std::to_string(value);
    ASSERT_GE(text.size(), argument.size());
    ASSERT_EQ(text.substr(text.size() - argument.size()), argument);
    ASSERT_EQ(this->m_recorder.calls, std::vector<std::string>({"report", "do"}));
}

// REQ-CFSSYSLOG-014
TEST_F(CfsSysLogTester, HookForwardsAfterWriting) {
    reinstall(&this->m_recorder);
    FILE_NAME_ARG file = TEST_ASSERT_FILE;
    hook().reportAssert(file, 11, 6, 1, 2, 3, 4, 5, 6);
    hook().doAssert();
    ASSERT_EQ(this->m_recorder.calls, std::vector<std::string>({"report", "do"}));
    // The text was in the log when the report arrived
    ASSERT_EQ(this->m_recorder.entriesSeen[0], 1U);
    ASSERT_EQ(this->m_recorder.lastFile, file);
    ASSERT_EQ(this->m_recorder.lastLineNo, 11U);
    ASSERT_EQ(this->m_recorder.lastNumArgs, 6U);
    for (FwSizeType arg = 0; arg < 6; arg++) {
        ASSERT_EQ(this->m_recorder.lastArgs[arg], arg + 1);
    }
    // With an earlier hook the hook itself requests no ES exit
    ASSERT_TRUE(CfeStub::get().exitStatuses.empty());
}

// REQ-CFSSYSLOG-015, REQ-CFSSYSLOG-020, REQ-CFSSYSLOG-021
TEST_F(CfsSysLogTester, NoEarlierHookExitsAppAndHoldsNonCoreTask) {
    reinstall(nullptr);
    CfeStub::State state = CfeStub::get();
    state.appType = CFE_ES_AppType_EXTERNAL;
    state.delaysBeforeThreadExit = 3;
    CfeStub::set(state);
    runDoAssertOnThread();
    state = CfeStub::get();
    ASSERT_EQ(state.exitStatuses, std::vector<uint32>({CFE_ES_RunStatus_APP_ERROR}));
    ASSERT_EQ(texts(), std::vector<std::string>({ASSERT_EXIT_RETURNED_TEXT}));
    // Nothing was written before ES exit was requested
    ASSERT_EQ(state.entriesAtExit, std::vector<FwSizeType>({0}));
    // The loop was still delaying when the stub ended the thread
    ASSERT_EQ(state.delays, std::vector<uint32>(3, ASSERT_HOLD_DELAY_MS));
}

// REQ-CFSSYSLOG-021: a task ES does not know is non-core
TEST_F(CfsSysLogTester, UnknownTaskIsHeld) {
    reinstall(nullptr);
    const CFE_Status_t failing[2][2] = {{CFE_ES_ERR_RESOURCEID_NOT_VALID, CFE_SUCCESS},
                                        {CFE_SUCCESS, CFE_ES_ERR_RESOURCEID_NOT_VALID}};
    for (const CFE_Status_t* statuses : failing) {
        CfeStub::reset();
        CfeStub::State state = CfeStub::get();
        state.getAppIdStatus = statuses[0];
        state.getAppInfoStatus = statuses[1];
        state.appType = CFE_ES_AppType_CORE;
        CfeStub::set(state);
        runDoAssertOnThread();
        ASSERT_EQ(CfeStub::get().delays, std::vector<uint32>({ASSERT_HOLD_DELAY_MS}));
    }
}

// REQ-CFSSYSLOG-015, REQ-CFSSYSLOG-020, REQ-CFSSYSLOG-022
TEST_F(CfsSysLogTester, NoEarlierHookReturnsOnCoreTask) {
    reinstall(nullptr);
    CfeStub::State state = CfeStub::get();
    state.appType = CFE_ES_AppType_CORE;
    CfeStub::set(state);
    hook().doAssert();
    state = CfeStub::get();
    ASSERT_EQ(state.exitStatuses, std::vector<uint32>({CFE_ES_RunStatus_APP_ERROR}));
    ASSERT_EQ(texts(), std::vector<std::string>({ASSERT_EXIT_RETURNED_TEXT}));
    ASSERT_EQ(state.entriesAtExit, std::vector<FwSizeType>({0}));
    ASSERT_TRUE(state.delays.empty());
}

// REQ-CFSSYSLOG-018
TEST_F(CfsSysLogTester, NestedAssertionIsForwardedNotWritten) {
    reinstall(&this->m_recorder);
    this->m_recorder.nestedReports = 2;
    hook().reportAssert(TEST_ASSERT_FILE, 30, 0, 0, 0, 0, 0, 0, 0);
    // The recorder raises each nested assertion from inside the report of the one
    // before it, so the outermost report and two nested ones reached the earlier
    // hook, then the nested actions; one text was written
    ASSERT_EQ(this->m_recorder.calls, std::vector<std::string>({"report", "report", "report", "do", "do"}));
    ASSERT_EQ(texts(), std::vector<std::string>({assertText(30, 0, 0, 0)}));
    // The next assertion of the task is outermost again
    hook().reportAssert(TEST_ASSERT_FILE, 31, 0, 0, 0, 0, 0, 0, 0);
    ASSERT_EQ(texts(), std::vector<std::string>({assertText(30, 0, 0, 0), assertText(31, 0, 0, 0)}));
}

// REQ-CFSSYSLOG-018: a nested assertion that returns leaves the task handling
// its outermost one
TEST_F(CfsSysLogTester, SiblingNestedAssertionsAreNotWritten) {
    reinstall(&this->m_recorder);
    this->m_recorder.siblingReports = 2;
    hook().reportAssert(TEST_ASSERT_FILE, 40, 0, 0, 0, 0, 0, 0, 0);
    ASSERT_EQ(this->m_recorder.calls, std::vector<std::string>({"report", "report", "do", "report", "do"}));
    ASSERT_EQ(texts(), std::vector<std::string>({assertText(40, 0, 0, 0)}));
}

// REQ-CFSSYSLOG-018: nested detection is per task
TEST_F(CfsSysLogTester, OtherTasksAssertionIsWrittenWhileOneIsHandled) {
    reinstall(nullptr);
    setHandling(0, true);
    CfeStub::setTaskId(2);
    hook().reportAssert(TEST_ASSERT_FILE, 50, 0, 0, 0, 0, 0, 0, 0);
    ASSERT_EQ(texts(), std::vector<std::string>({assertText(50, 0, 0, 0)}));
    ASSERT_TRUE(getHandling(0));
    ASSERT_FALSE(getHandling(1));
    CfeStub::setTaskId(1);
    hook().reportAssert(TEST_ASSERT_FILE, 51, 0, 0, 0, 0, 0, 0, 0);
    ASSERT_EQ(texts(), std::vector<std::string>({assertText(50, 0, 0, 0)}));
}

// REQ-CFSSYSLOG-013: a task OSAL does not know is always outermost
TEST_F(CfsSysLogTester, TaskWithoutIndexIsWritten) {
    reinstall(nullptr);
    CfeStub::State state = CfeStub::get();
    state.indexStatus = OS_ERROR;
    CfeStub::set(state);
    hook().reportAssert(TEST_ASSERT_FILE, 60, 0, 0, 0, 0, 0, 0, 0);
    hook().reportAssert(TEST_ASSERT_FILE, 61, 0, 0, 0, 0, 0, 0, 0);
    ASSERT_EQ(texts(), std::vector<std::string>({assertText(60, 0, 0, 0), assertText(61, 0, 0, 0)}));
    for (FwSizeType index = 0; index < OS_MAX_TASKS; index++) {
        ASSERT_FALSE(getHandling(index));
    }
}

// Design 3.3: install registers once and clears the nested-assertion state
// every time
TEST_F(CfsSysLogTester, InstallRegistersOnceAndClearsState) {
    reinstall(&this->m_recorder);
    ASSERT_EQ(Fw::AssertHook::getRegisteredHook(), &hook());
    setHandling(3, true);
    CfsSysLogAssertHook::install();
    ASSERT_FALSE(getHandling(3));
    // Still forwarding to the first earlier hook, not to itself
    ASSERT_EQ(getEarlier(), &this->m_recorder);
    ASSERT_EQ(Fw::AssertHook::getRegisteredHook(), &hook());
}

}  // namespace FPrimeCfs

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
