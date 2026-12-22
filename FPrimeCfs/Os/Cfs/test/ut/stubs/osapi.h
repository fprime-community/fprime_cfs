/**
 * @file
 *   Minimal OSAL stub header for unit testing the OSAL-backed Os implementations.
 *
 *   Provides only the types, constants and function prototypes the implementations
 *   use, with the values of the OSAL headers (osal/src/os/inc). The functions are
 *   implemented by OsalStubs.cpp (and OS_TaskDelay by CfeEsStubs.cpp).
 */
#ifndef FPRIME_CFS_OS_CFS_UT_STUB_OSAPI_H
#define FPRIME_CFS_OS_CFS_UT_STUB_OSAPI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if defined(__cplusplus)
extern "C" {
#endif

typedef int32_t int32;
typedef uint32_t uint32;
typedef int64_t int64;
typedef uint32 osal_id_t;
typedef long osal_offset_t;
typedef size_t osal_blockcount_t;

/* Status codes (osapi-error.h) */
#define OS_SUCCESS (0)
#define OS_ERROR (-1)
#define OS_INVALID_POINTER (-2)
#define OS_SEM_FAILURE (-6)
#define OS_SEM_TIMEOUT (-7)
#define OS_ERR_NAME_TOO_LONG (-13)
#define OS_ERR_NO_FREE_IDS (-14)
#define OS_ERR_NAME_TAKEN (-15)
#define OS_ERR_INVALID_ID (-16)
#define OS_ERR_NAME_NOT_FOUND (-17)
#define OS_INVALID_SEM_VALUE (-20)
#define OS_ERR_NOT_IMPLEMENTED (-28)
#define OS_ERR_INCORRECT_OBJ_STATE (-35)
#define OS_ERR_OPERATION_NOT_SUPPORTED (-38)
#define OS_ERR_INVALID_SIZE (-40)
#define OS_ERR_OUTPUT_TOO_LARGE (-41)
#define OS_ERR_INVALID_ARGUMENT (-42)
#define OS_FS_ERR_PATH_TOO_LONG (-103)
#define OS_FS_ERR_NAME_TOO_LONG (-104)
#define OS_FS_ERR_PATH_INVALID (-108)

/* Configuration (osconfig.h); small values so tests reach the limits */
#define OS_MAX_API_NAME 20
#define OS_MAX_FILE_NAME 20
#define OS_MAX_PATH_LEN 64
#define OS_FS_PHYS_NAME_LEN 64
#define OS_BUFFER_SIZE 32
#define OS_MAX_MUTEXES 32
#define OS_MAX_CONDVARS 8
#define OS_MAX_COUNT_SEMAPHORES 8
#define OS_MAX_NUM_OPEN_FILES 8

/* Object ids (osapi-idmap.h) */
static inline unsigned long OS_ObjectIdToInteger(osal_id_t object_id) {
    return object_id;
}
static inline osal_id_t OS_ObjectIdFromInteger(unsigned long value) {
    return (osal_id_t)value;
}
typedef uint32 osal_index_t;
typedef uint32 osal_objtype_t;
#define OS_OBJECT_TYPE_OS_STREAM 0x06
int32 OS_ObjectIdToArrayIndex(osal_objtype_t idtype, osal_id_t object_id, osal_index_t* ArrayIndex);

/* Clock (osapi-clock.h): ticks of 100 ns */
typedef struct {
    int64 ticks;
} OS_time_t;
static inline int64 OS_TimeGetTotalSeconds(OS_time_t tm) {
    return tm.ticks / 10000000;
}
static inline uint32 OS_TimeGetNanosecondsPart(OS_time_t tm) {
    return (uint32)(tm.ticks % 10000000) * 100;
}
int32 OS_GetMonotonicTime(OS_time_t* time_struct);

/* Files (osapi-file.h) */
#define OS_READ_ONLY 0
#define OS_WRITE_ONLY 1
#define OS_READ_WRITE 2
#define OS_SEEK_SET 0
#define OS_SEEK_CUR 1
#define OS_SEEK_END 2
typedef struct {
    uint32 FileModeBits;
    OS_time_t FileTime;
    size_t FileSize;
} os_fstat_t;
enum {
    OS_FILESTAT_MODE_EXEC = 0x00001,
    OS_FILESTAT_MODE_WRITE = 0x00002,
    OS_FILESTAT_MODE_READ = 0x00004,
    OS_FILESTAT_MODE_DIR = 0x10000
};
#define OS_FILESTAT_ISDIR(x) ((x).FileModeBits & OS_FILESTAT_MODE_DIR)
typedef enum { OS_FILE_FLAG_NONE = 0x00, OS_FILE_FLAG_CREATE = 0x01, OS_FILE_FLAG_TRUNCATE = 0x02 } OS_file_flag_t;
int32 OS_OpenCreate(osal_id_t* filedes, const char* path, int32 flags, int32 access_mode);
int32 OS_close(osal_id_t filedes);
int32 OS_read(osal_id_t filedes, void* buffer, size_t nbytes);
int32 OS_write(osal_id_t filedes, const void* buffer, size_t nbytes);
int32 OS_FileAllocate(osal_id_t filedes, osal_offset_t offset, osal_offset_t len);
int32 OS_stat(const char* path, os_fstat_t* filestats);
int32 OS_lseek(osal_id_t filedes, osal_offset_t offset, uint32 whence);
int32 OS_remove(const char* path);
int32 OS_rename(const char* old_filename, const char* new_filename);

/* Directories (osapi-dir.h) */
typedef struct {
    char FileName[OS_MAX_FILE_NAME];
} os_dirent_t;
#define OS_DIRENTRY_NAME(x) ((x).FileName)
int32 OS_DirectoryOpen(osal_id_t* dir_id, const char* path);
int32 OS_DirectoryClose(osal_id_t dir_id);
int32 OS_DirectoryRewind(osal_id_t dir_id);
int32 OS_DirectoryRead(osal_id_t dir_id, os_dirent_t* dirent);
int32 OS_mkdir(const char* path, uint32 access);
int32 OS_rmdir(const char* path);

/* File systems (osapi-filesys.h) */
typedef struct {
    size_t block_size;
    osal_blockcount_t total_blocks;
    osal_blockcount_t blocks_free;
} OS_statvfs_t;
int32 OS_FileSysStatVolume(const char* name, OS_statvfs_t* statbuf);
int32 OS_FS_GetPhysDriveName(char* PhysDriveName, const char* MountPoint);

/* Mutexes (osapi-mutex.h) */
int32 OS_MutSemCreate(osal_id_t* sem_id, const char* sem_name, uint32 options);
int32 OS_MutSemGive(osal_id_t sem_id);
int32 OS_MutSemTake(osal_id_t sem_id);
int32 OS_MutSemDelete(osal_id_t sem_id);

/* Condition variables (osapi-condvar.h) */
int32 OS_CondVarCreate(osal_id_t* var_id, const char* var_name, uint32 options);
int32 OS_CondVarLock(osal_id_t var_id);
int32 OS_CondVarUnlock(osal_id_t var_id);
int32 OS_CondVarSignal(osal_id_t var_id);
int32 OS_CondVarBroadcast(osal_id_t var_id);
int32 OS_CondVarWait(osal_id_t var_id);
int32 OS_CondVarDelete(osal_id_t var_id);

/* Counting semaphores (osapi-countsem.h) */
int32 OS_CountSemCreate(osal_id_t* sem_id, const char* sem_name, uint32 sem_initial_value, uint32 options);
int32 OS_CountSemGive(osal_id_t sem_id);
int32 OS_CountSemTake(osal_id_t sem_id);
int32 OS_CountSemTimedWait(osal_id_t sem_id, uint32 msecs);
int32 OS_CountSemDelete(osal_id_t sem_id);

/* Console (osapi-printf.h) */
void OS_printf(const char* string, ...);

/* Tasks (osapi-task.h) */
int32 OS_TaskDelay(uint32 millisecond);

#if defined(__cplusplus)
}
#endif

#endif
