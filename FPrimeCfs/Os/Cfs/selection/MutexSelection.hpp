// ======================================================================
// \title FPrimeCfs/Os/Cfs/selection/MutexSelection.hpp
// \brief Selects the OSAL implementation of Os::Mutex
// ======================================================================
#ifndef CONFIG_MUTEXSELECTION_HPP
#define CONFIG_MUTEXSELECTION_HPP

#include <FPrimeCfs/Os/Cfs/Mutex.hpp>

namespace Os {
namespace Selected {
using Mutex = Cfs::Mutex::CfsMutex;
}  // namespace Selected
}  // namespace Os

#endif  // CONFIG_MUTEXSELECTION_HPP
