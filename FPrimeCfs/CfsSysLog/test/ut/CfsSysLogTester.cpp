// ======================================================================
// \title  CfsSysLogTester.cpp
// \brief  Test fixture of the CfsSysLog writer and assert hook
// ======================================================================
#include "CfsSysLogTester.hpp"

#include <pthread.h>

#include "Fw/Types/assert_hook.hpp"

namespace FPrimeCfs {

void RecordingHook::reportAssert(FILE_NAME_ARG file,
                                 FwSizeType lineNo,
                                 FwSizeType numArgs,
                                 FwAssertArgType arg1,
                                 FwAssertArgType arg2,
                                 FwAssertArgType arg3,
                                 FwAssertArgType arg4,
                                 FwAssertArgType arg5,
                                 FwAssertArgType arg6) {
    this->calls.push_back("report");
    this->entriesSeen.push_back(CfeStub::get().entries.size());
    this->lastFile = file;
    this->lastLineNo = lineNo;
    this->lastNumArgs = numArgs;
    const FwAssertArgType args[6] = {arg1, arg2, arg3, arg4, arg5, arg6};
    for (FwSizeType arg = 0; arg < 6; arg++) {
        this->lastArgs[arg] = args[arg];
    }
    if (this->nestedReports > 0) {
        this->nestedReports--;
        // An assertion raised while this task's assertion is being handled, as
        // Fw::SwAssert makes it
        Fw::AssertHook* const registered = Fw::AssertHook::getRegisteredHook();
        registered->reportAssert(file, lineNo + 100, 0, 0, 0, 0, 0, 0, 0);
        registered->doAssert();
    }
    const FwSizeType siblings = this->siblingReports;
    this->siblingReports = 0;
    for (FwSizeType sibling = 0; sibling < siblings; sibling++) {
        Fw::AssertHook* const registered = Fw::AssertHook::getRegisteredHook();
        registered->reportAssert(file, lineNo + 200 + sibling, 0, 0, 0, 0, 0, 0, 0);
        registered->doAssert();
    }
}

void RecordingHook::doAssert() {
    this->calls.push_back("do");
    this->entriesSeen.push_back(CfeStub::get().entries.size());
}

void CfsSysLogTester::SetUp() {
    CfeStub::reset();
    reinstall(nullptr);
}

void CfsSysLogTester::TearDown() {
    deregisterAll();
}

void CfsSysLogTester::deregisterAll() {
    // Unwind the whole chain, so that no hook of an earlier test stays registered
    for (Fw::AssertHook* registered = Fw::AssertHook::getRegisteredHook(); registered != nullptr;
         registered = Fw::AssertHook::getRegisteredHook()) {
        registered->deregisterHook();
    }
    CfsSysLogAssertHook::s_hook.m_registered = false;
    CfsSysLogAssertHook::s_hook.m_earlier = nullptr;
}

void CfsSysLogTester::reinstall(Fw::AssertHook* earlier) {
    deregisterAll();
    if (earlier != nullptr) {
        earlier->registerHook();
    }
    CfsSysLogAssertHook::install();
}

CfsSysLogAssertHook& CfsSysLogTester::hook() {
    return CfsSysLogAssertHook::s_hook;
}

void CfsSysLogTester::setHandling(FwSizeType index, bool handling) {
    CfsSysLogAssertHook::s_hook.m_handling[index] = handling;
}

bool CfsSysLogTester::getHandling(FwSizeType index) {
    return CfsSysLogAssertHook::s_hook.m_handling[index];
}

Fw::AssertHook* CfsSysLogTester::getEarlier() {
    return CfsSysLogAssertHook::s_hook.m_earlier;
}

std::vector<std::string> CfsSysLogTester::texts() {
    std::vector<std::string> result;
    for (const CfeStub::Entry& entry : CfeStub::get().entries) {
        result.push_back(entry.text);
    }
    return result;
}

std::string CfsSysLogTester::pattern(FwSizeType length) {
    std::string message;
    for (FwSizeType index = 0; index < length; index++) {
        // Period 94 is not the entry size, so a misplaced split shows
        message.push_back(static_cast<char>('!' + (index % 94)));
    }
    return message;
}

std::string CfsSysLogTester::assertText(FwSizeType lineNo,
                                        FwSizeType numArgs,
                                        FwAssertArgType arg1,
                                        FwAssertArgType arg2) {
    CHAR text[FW_ASSERT_TEXT_SIZE];
    Fw::formatAssertMessage(TEST_ASSERT_FILE, lineNo, numArgs, arg1, arg2, 0, 0, 0, 0, text, sizeof text);
    return std::string(text);
}

namespace {
void* doAssertThread(void* argument) {
    static_cast<CfsSysLogAssertHook*>(argument)->doAssert();
    return argument;
}
}  // namespace

void CfsSysLogTester::runDoAssertOnThread() {
    pthread_t thread;
    ASSERT_EQ(pthread_create(&thread, nullptr, doAssertThread, &hook()), 0);
    void* result = &thread;
    ASSERT_EQ(pthread_join(thread, &result), 0);
    // nullptr: ended by the OS_TaskDelay stub inside the hold loop, not by
    // doAssert returning
    ASSERT_EQ(result, nullptr);
}

}  // namespace FPrimeCfs
