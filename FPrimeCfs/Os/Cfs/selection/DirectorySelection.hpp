// ======================================================================
// \title FPrimeCfs/Os/Cfs/selection/DirectorySelection.hpp
// \brief Selects the OSAL implementation of Os::Directory
// ======================================================================
#ifndef CONFIG_DIRECTORYSELECTION_HPP
#define CONFIG_DIRECTORYSELECTION_HPP

#include <FPrimeCfs/Os/Cfs/Directory.hpp>

namespace Os {
namespace Selected {
using Directory = Cfs::Directory::CfsDirectory;
}  // namespace Selected
}  // namespace Os

#endif  // CONFIG_DIRECTORYSELECTION_HPP
