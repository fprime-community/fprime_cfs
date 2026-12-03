// ======================================================================
// \title config/TaskSelection.hpp
// \brief selection of Cfs::Task::CfsTask as the Os::Task implementation
//
// Supplied as one of the CONFIGURATION_HEADERS of the implementation module: the build system places this file at
// config/TaskSelection.hpp when that implementation is chosen (CHOOSES_IMPLEMENTATIONS in register_fprime_config).
// Os/Task.hpp then defines Os::Task as Os::TaskCommon<Os::Selected::Task>.
// ======================================================================
#ifndef CONFIG_TASKSELECTION_HPP
#define CONFIG_TASKSELECTION_HPP

#include <FPrimeCfs/Os/Cfs/Task.hpp>

namespace Os {
namespace Selected {
using Task = Cfs::Task::CfsTask;
}  // namespace Selected
}  // namespace Os

#endif  // CONFIG_TASKSELECTION_HPP
