// ======================================================================
// \title  CfsSysLogTester.hpp
// \brief  Test fixture of the CfsSysLog writer and assert hook
// ======================================================================
#ifndef FPRIMECFS_CFSSYSLOGTESTER_HPP
#define FPRIMECFS_CFSSYSLOGTESTER_HPP

#include <gtest/gtest.h>
#include <string>
#include <vector>

#include "FPrimeCfs/CfsSysLog/CfsSysLogAssertHook.hpp"
#include "stubs/CfeStubs.hpp"

//! File argument of the assertions the tests report directly
#if FW_ASSERT_LEVEL == FW_FILEID_ASSERT
#define TEST_ASSERT_FILE 0x1234
#else
#define TEST_ASSERT_FILE "CfsSysLogTest.cpp"
#endif

namespace FPrimeCfs {

//! Earlier hook recording what is forwarded to it
class RecordingHook : public Fw::AssertHook {
  public:
    void reportAssert(FILE_NAME_ARG file,
                      FwSizeType lineNo,
                      FwSizeType numArgs,
                      FwAssertArgType arg1,
                      FwAssertArgType arg2,
                      FwAssertArgType arg3,
                      FwAssertArgType arg4,
                      FwAssertArgType arg5,
                      FwAssertArgType arg6) override;
    void doAssert() override;

    std::vector<std::string> calls;       //!< "report" and "do", in order
    std::vector<FwSizeType> entriesSeen;  //!< System log entries written when each call arrived
    FILE_NAME_ARG lastFile = 0;
    FwSizeType lastLineNo = 0;
    FwSizeType lastNumArgs = 0;
    FwAssertArgType lastArgs[6] = {0, 0, 0, 0, 0, 0};
    FwSizeType nestedReports = 0;   //!< Assertions to raise, nested, from inside reportAssert
    FwSizeType siblingReports = 0;  //!< Assertions the outermost reportAssert raises one after another
};

class CfsSysLogTester : public ::testing::Test {
  protected:
    void SetUp() override;
    void TearDown() override;

    //! Deregister every assert hook
    static void deregisterAll();
    //! Deregister every hook and install the module's again in front of earlier
    //! (nullptr: none)
    static void reinstall(Fw::AssertHook* earlier);
    //! The module's hook
    static CfsSysLogAssertHook& hook();
    //! Set one task's nested-assertion flag
    static void setHandling(FwSizeType index, bool handling);
    static bool getHandling(FwSizeType index);
    static Fw::AssertHook* getEarlier();

    //! Texts of the recorded entries
    static std::vector<std::string> texts();
    //! Message of the given length made of a repeating, position-dependent
    //! pattern
    static std::string pattern(FwSizeType length);
    //! Expected text of an assertion
    static std::string assertText(FwSizeType lineNo, FwSizeType numArgs, FwAssertArgType arg1, FwAssertArgType arg2);
    //! Run doAssert on a new thread and wait for the thread to end
    static void runDoAssertOnThread();

    RecordingHook m_recorder;
};

}  // namespace FPrimeCfs

#endif
