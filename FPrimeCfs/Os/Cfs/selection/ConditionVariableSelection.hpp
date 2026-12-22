// ======================================================================
// \title FPrimeCfs/Os/Cfs/selection/ConditionVariableSelection.hpp
// \brief Selects the OSAL implementation of Os::ConditionVariable
// ======================================================================
#ifndef CONFIG_CONDITIONVARIABLESELECTION_HPP
#define CONFIG_CONDITIONVARIABLESELECTION_HPP

#include <FPrimeCfs/Os/Cfs/ConditionVariable.hpp>

namespace Os {
namespace Selected {
using ConditionVariable = Cfs::Mutex::CfsConditionVariable;
}  // namespace Selected
}  // namespace Os

#endif  // CONFIG_CONDITIONVARIABLESELECTION_HPP
