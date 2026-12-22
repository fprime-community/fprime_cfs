// ======================================================================
// \title  CfsSysLogTester.cpp
// \brief  Test fixture of the CfsSysLog writer
// ======================================================================
#include "CfsSysLogTester.hpp"

namespace FPrimeCfs {

void CfsSysLogTester::SetUp() { CfeStub::reset(); }

std::vector<std::string> CfsSysLogTester::texts() {
  std::vector<std::string> result;
  for (const CfeStub::Entry &entry : CfeStub::get().entries) {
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

} // namespace FPrimeCfs
