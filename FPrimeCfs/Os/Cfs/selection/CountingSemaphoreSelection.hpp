// ======================================================================
// \title FPrimeCfs/Os/Cfs/selection/CountingSemaphoreSelection.hpp
// \brief Selects the OSAL implementation of Os::CountingSemaphore
// ======================================================================
#ifndef CONFIG_COUNTINGSEMAPHORESELECTION_HPP
#define CONFIG_COUNTINGSEMAPHORESELECTION_HPP

#include <FPrimeCfs/Os/Cfs/CountingSemaphore.hpp>

namespace Os {
namespace Selected {
using CountingSemaphore = Cfs::CountingSemaphore::CfsCountingSemaphore;
}  // namespace Selected
}  // namespace Os

#endif  // CONFIG_COUNTINGSEMAPHORESELECTION_HPP
