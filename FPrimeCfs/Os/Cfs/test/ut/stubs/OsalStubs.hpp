// ======================================================================
// \title FPrimeCfs/Os/Cfs/test/ut/stubs/OsalStubs.hpp
// \brief in-memory OSAL fake with failure injection for the Os implementation unit tests
// ======================================================================
#ifndef FPRIME_CFS_OS_CFS_UT_OSAL_STUBS_HPP
#define FPRIME_CFS_OS_CFS_UT_OSAL_STUBS_HPP

#include <string>
#include <vector>

#include "osapi.h"

namespace OsalStub {

//! OSAL calls that record their call count and accept an injected status
enum Call {
    OPEN_CREATE,
    CLOSE,
    READ,
    WRITE,
    LSEEK,
    FILE_ALLOCATE,
    STAT,
    REMOVE,
    RENAME,
    MKDIR,
    RMDIR,
    DIR_OPEN,
    DIR_CLOSE,
    DIR_REWIND,
    DIR_READ,
    STAT_VOLUME,
    GET_PHYS_DRIVE_NAME,
    MUT_CREATE,
    MUT_TAKE,
    MUT_GIVE,
    MUT_DELETE,
    CONDVAR_CREATE,
    CONDVAR_LOCK,
    CONDVAR_UNLOCK,
    CONDVAR_SIGNAL,
    CONDVAR_BROADCAST,
    CONDVAR_WAIT,
    CONDVAR_DELETE,
    COUNTSEM_CREATE,
    COUNTSEM_GIVE,
    COUNTSEM_TAKE,
    COUNTSEM_TIMED_WAIT,
    COUNTSEM_DELETE,
    GET_MONOTONIC_TIME,
    PRINTF,
    NUM_CALLS
};

//! Kinds of OSAL object the fake tracks
enum ObjectType { FILE_OBJECT, DIR_OBJECT, MUTEX_OBJECT, CONDVAR_OBJECT, COUNTSEM_OBJECT, NUM_OBJECT_TYPES };

//! Reset the fake: empty file system with volumes `/cf` and `/ram`, no objects, no injected failures
void reset();

//! Make the next `count` calls of `call`, after skipping `skip` calls, return `status` without acting
void inject(Call call, int32 status, unsigned int count = 1, unsigned int skip = 0);

//! Number of times `call` was called since reset
unsigned int calls(Call call);

//! When false, object creation fails with OS_ERROR as it does before OS_API_Init
void setInitialized(bool initialized);

//! Limit on live objects of a type; creation beyond it returns OS_ERR_NO_FREE_IDS
void setObjectLimit(ObjectType type, unsigned int limit);

//! Number of live objects of a type
unsigned int liveObjects(ObjectType type);

//! Names of every object of a type created since reset, in creation order
std::vector<std::string> createdNames(ObjectType type);

//! Reserve a name so that a creation using it returns OS_ERR_NAME_TAKEN
void reserveName(ObjectType type, const std::string& name);

//! Largest byte count one OS_read or OS_write transfers (0 = unlimited)
void setMaxTransfer(size_t bytes);

//! Capacity of the fake file system in bytes; writes beyond it transfer 0 bytes
void setCapacity(size_t bytes);

// File system content
void addFile(const std::string& path, const std::string& content);
void addDirectory(const std::string& path);
bool exists(const std::string& path);
bool isDirectory(const std::string& path);
std::string fileContent(const std::string& path);

//! Arguments of the last OS_OpenCreate call
struct OpenCreateCall {
    std::string path;
    int32 flags;
    int32 access;
};
OpenCreateCall lastOpenCreate();

//! Arguments of the last OS_FileAllocate call
struct FileAllocateCall {
    osal_offset_t offset;
    osal_offset_t length;
};
FileAllocateCall lastFileAllocate();

//! Values reported by OS_FileSysStatVolume
void setVolumeStats(size_t blockSize, size_t totalBlocks, size_t freeBlocks);

//! Time returned by OS_GetMonotonicTime
void setMonotonicTime(int64 seconds, uint32 nanoseconds);

//! Timeout in milliseconds of the last OS_CountSemTimedWait call
uint32 lastTimedWaitMilliseconds();

//! Number of condition variable locks the calling thread holds
unsigned int condVarLocksHeldByCaller();

//! Number of OSAL calls of any kind since reset
unsigned int totalCalls();

//! Count of a live counting semaphore, by creation order index
uint32 semaphoreCount(unsigned int index);

//! Messages written by OS_printf, each truncated to OS_BUFFER_SIZE - 1 characters as OSAL does
std::vector<std::string> printed();

//! Number of tasks blocked in OS_CondVarWait
unsigned int condVarWaiters();

}  // namespace OsalStub

#endif
