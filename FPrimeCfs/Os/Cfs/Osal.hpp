// ======================================================================
// \title FPrimeCfs/Os/Cfs/Osal.hpp
// \brief OSAL include and helpers shared by the OSAL-backed Os implementations
//
// Include only from implementation (.cpp) files: the Os implementation headers
// are visible to every module that uses the Os layer and must not pull in OSAL.
// ======================================================================
#ifndef FPRIMECFS_OS_CFS_OSAL_HPP
#define FPRIMECFS_OS_CFS_OSAL_HPP

#include <Fw/FPrimeBasicTypes.hpp>

// Some OSAL versions use compound literals in inline functions, which is a GCC
// extension when compiled as C++
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
extern "C" {
#include "osapi.h"
}
#pragma GCC diagnostic pop

namespace Os {
namespace Cfs {

//! \brief result of probing a path with OS_stat
enum class PathProbe : U8 {
    MISSING,    //!< OS_stat returned OS_ERROR: taken as a path that does not exist
    FILE,       //!< path exists and is not a directory
    DIRECTORY,  //!< path exists and is a directory
    UNKNOWN,    //!< OS_stat failed for another reason; nothing is known about the path
};

//! \brief probe a path with OS_stat
//! \param path: OSAL virtual path
//! \return probe result
PathProbe probePath(const char* path);

//! \brief build an OSAL object name that is unique within this process
//!
//! The name is `<prefix><8 hex digits>` from a counter shared by all object types.
//!
//! \param prefix: at most 6 characters naming the object type
//! \param name: (output) buffer of OS_MAX_API_NAME characters
void makeObjectName(const char* prefix, char* name);

//! \brief creation attempts for an object type whose OSAL table holds `table_size` objects
//!
//! At most `table_size` names of the type are taken, so this many consecutive names include a free one.
constexpr U32 createNameAttempts(U32 table_size) {
    return table_size + 1;
}

//! \brief advance and read the use count of the open-file table slot of a newly opened OSAL file
//!
//! OSAL issues the id of a closed file again. Opening and closing a file each advance the count of
//! its slot and the handle records the count from its open, so a handle whose file was closed, by a
//! copy or by OSAL itself, is told from a later file.
//!
//! \param id: OSAL file id as an integer
//! \param use: (output) use count of the slot
//! \return false when the id maps to no slot of the table
bool openFileSlot(U32 id, U32& use);

//! \brief read the use count of the open-file table slot an OSAL file id maps to
//! \param id: OSAL file id as an integer
//! \param use: (output) use count of the slot
//! \return false when the id maps to no slot of the table
bool fileSlotUse(U32 id, U32& use);

//! \brief advance the use count of an open-file table slot, if it still equals `use`
//! \param id: OSAL file id as an integer
//! \param use: use count recorded when the file was opened
//! \return true when the count was advanced: the caller closes the OSAL file
bool retireFileSlot(U32 id, U32 use);

}  // namespace Cfs
}  // namespace Os

#endif
