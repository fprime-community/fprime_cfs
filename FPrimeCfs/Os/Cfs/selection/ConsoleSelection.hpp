// ======================================================================
// \title FPrimeCfs/Os/Cfs/selection/ConsoleSelection.hpp
// \brief Selects the OSAL implementation of Os::Console
// ======================================================================
#ifndef CONFIG_CONSOLESELECTION_HPP
#define CONFIG_CONSOLESELECTION_HPP

#include <FPrimeCfs/Os/Cfs/Console.hpp>

namespace Os {
namespace Selected {
using Console = Cfs::Console::CfsConsole;
}  // namespace Selected
}  // namespace Os

#endif  // CONFIG_CONSOLESELECTION_HPP
