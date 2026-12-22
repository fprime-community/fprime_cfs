// ======================================================================
// \title FPrimeCfs/Os/Cfs/selection/FileSelection.hpp
// \brief Selects the OSAL implementation of Os::File
// ======================================================================
#ifndef CONFIG_FILESELECTION_HPP
#define CONFIG_FILESELECTION_HPP

#include <FPrimeCfs/Os/Cfs/File.hpp>

namespace Os {
namespace Selected {
using File = Cfs::File::CfsFile;
}  // namespace Selected
}  // namespace Os

#endif  // CONFIG_FILESELECTION_HPP
