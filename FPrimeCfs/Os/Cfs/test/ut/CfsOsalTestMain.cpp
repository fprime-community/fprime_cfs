// ======================================================================
// \title FPrimeCfs/Os/Cfs/test/ut/CfsOsalTestMain.cpp
// \brief entry point of the unit tests of the OSAL-backed Os implementations
// ======================================================================
#include <gtest/gtest.h>

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
