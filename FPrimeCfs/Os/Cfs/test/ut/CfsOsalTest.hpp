// ======================================================================
// \title FPrimeCfs/Os/Cfs/test/ut/CfsOsalTest.hpp
// \brief fixture shared by the unit tests of the OSAL-backed Os implementations
// ======================================================================
#ifndef FPRIME_CFS_OS_CFS_UT_CFS_OSAL_TEST_HPP
#define FPRIME_CFS_OS_CFS_UT_CFS_OSAL_TEST_HPP

#include <gtest/gtest.h>

#include "Fw/Types/Assert.hpp"
#include "OsalStubs.hpp"

//! Assert hook that counts asserts instead of aborting
class CountingAssertHook : public Fw::AssertHook {
  public:
    void reportAssert(FILE_NAME_ARG file,
                      FwSizeType lineNo,
                      FwSizeType numArgs,
                      FwAssertArgType arg1,
                      FwAssertArgType arg2,
                      FwAssertArgType arg3,
                      FwAssertArgType arg4,
                      FwAssertArgType arg5,
                      FwAssertArgType arg6) override {
        this->m_asserts++;
        this->m_lastArg = arg1;
    }
    void doAssert() override {}
    unsigned int m_asserts = 0;
    FwAssertArgType m_lastArg = 0;
};

//! Resets the OSAL fake before each test and counts asserts during it
class CfsOsalTest : public ::testing::Test {
  protected:
    void SetUp() override {
        OsalStub::reset();
        this->m_hook.registerHook();
    }
    void TearDown() override { this->m_hook.deregisterHook(); }
    CountingAssertHook m_hook;
};

#endif
