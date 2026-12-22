// ======================================================================
// \title FPrimeCfs/Os/Cfs/Osal.cpp
// \brief helpers shared by the OSAL-backed Os implementations
// ======================================================================
#include "FPrimeCfs/Os/Cfs/Osal.hpp"
#include <atomic>
#include <cinttypes>
#include "Fw/Types/Assert.hpp"
#include "Fw/Types/StringUtils.hpp"
#include "Fw/Types/format.hpp"

namespace Os {
namespace Cfs {

static std::atomic<U32> s_name_counter(0);
//! Use count of each OSAL open-file table slot
static std::atomic<U32> s_file_slot_use[OS_MAX_NUM_OPEN_FILES];

static_assert(sizeof(osal_id_t) <= sizeof(U32), "OSAL object ids are stored as U32");
static_assert(OS_MAX_API_NAME >= 15, "OSAL object names must hold a 6 character prefix and 8 hex digits");

PathProbe probePath(const char* path) {
    FW_ASSERT(path != nullptr);
    os_fstat_t stats;
    const int32 status = OS_stat(path, &stats);
    PathProbe probe = PathProbe::UNKNOWN;
    if (status == OS_SUCCESS) {
        probe = (OS_FILESTAT_ISDIR(stats) != 0) ? PathProbe::DIRECTORY : PathProbe::FILE;
    } else if (status == OS_ERROR) {
        probe = PathProbe::MISSING;
    }
    return probe;
}

void makeObjectName(const char* prefix, char* name) {
    FW_ASSERT(prefix != nullptr);
    FW_ASSERT(name != nullptr);
    FW_ASSERT(Fw::StringUtils::string_length(prefix, 7) <= 6);
    const U32 count = s_name_counter.fetch_add(1);
    const Fw::FormatStatus status = Fw::stringFormat(name, OS_MAX_API_NAME, "%s%08" PRIX32, prefix, count);
    FW_ASSERT(status == Fw::FormatStatus::SUCCESS, static_cast<FwAssertArgType>(status));
}

//! \brief use count of the slot a file id maps to, or nullptr
static std::atomic<U32>* findFileSlot(U32 id) {
    osal_index_t index = 0;
    const int32 status = OS_ObjectIdToArrayIndex(OS_OBJECT_TYPE_OS_STREAM, OS_ObjectIdFromInteger(id), &index);
    if ((status != OS_SUCCESS) || (index >= OS_MAX_NUM_OPEN_FILES)) {
        return nullptr;
    }
    return &s_file_slot_use[index];
}

bool openFileSlot(U32 id, U32& use) {
    std::atomic<U32>* const slot = findFileSlot(id);
    use = (slot != nullptr) ? (slot->fetch_add(1) + 1) : 0;
    return slot != nullptr;
}

bool fileSlotUse(U32 id, U32& use) {
    const std::atomic<U32>* const slot = findFileSlot(id);
    use = (slot != nullptr) ? slot->load() : 0;
    return slot != nullptr;
}

bool retireFileSlot(U32 id, U32 use) {
    std::atomic<U32>* const slot = findFileSlot(id);
    U32 expected = use;
    return (slot != nullptr) && slot->compare_exchange_strong(expected, use + 1);
}

}  // namespace Cfs
}  // namespace Os
