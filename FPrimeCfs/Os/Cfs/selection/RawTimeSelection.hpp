// ======================================================================
// \title FPrimeCfs/Os/Cfs/selection/RawTimeSelection.hpp
// \brief Selects the OSAL implementation of Os::RawTime
// ======================================================================
#ifndef CONFIG_RAWTIMESELECTION_HPP
#define CONFIG_RAWTIMESELECTION_HPP

#include <FPrimeCfs/Os/Cfs/RawTime.hpp>

namespace Os {
namespace Selected {
using RawTime = Cfs::RawTime::CfsRawTime;
}  // namespace Selected
}  // namespace Os

#endif  // CONFIG_RAWTIMESELECTION_HPP
