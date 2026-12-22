// ======================================================================
// \title FPrimeCfs/Os/Cfs/selection/FileSystemSelection.hpp
// \brief Selects the OSAL implementation of Os::FileSystem
// ======================================================================
#ifndef CONFIG_FILESYSTEMSELECTION_HPP
#define CONFIG_FILESYSTEMSELECTION_HPP

#include <FPrimeCfs/Os/Cfs/FileSystem.hpp>

namespace Os {
namespace Selected {
using FileSystem = Cfs::FileSystem::CfsFileSystem;
}  // namespace Selected
}  // namespace Os

#endif  // CONFIG_FILESYSTEMSELECTION_HPP
