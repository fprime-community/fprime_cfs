// ======================================================================
// \title  CfsSysLogTester.hpp
// \brief  Test fixture of the CfsSysLog writer
// ======================================================================
#ifndef FPRIMECFS_CFSSYSLOGTESTER_HPP
#define FPRIMECFS_CFSSYSLOGTESTER_HPP

#include <gtest/gtest.h>
#include <string>
#include <vector>

#include "FPrimeCfs/CfsSysLog/CfsSysLog.hpp"
#include "stubs/CfeStubs.hpp"

namespace FPrimeCfs {

class CfsSysLogTester : public ::testing::Test {
protected:
  void SetUp() override;

  //! Texts of the recorded entries
  static std::vector<std::string> texts();
  //! Message of the given length made of a repeating, position-dependent
  //! pattern
  static std::string pattern(FwSizeType length);
};

} // namespace FPrimeCfs

#endif
