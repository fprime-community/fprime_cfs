/**
 * @file
 *   Minimal cFE/OSAL stub header for FPrimeCfs/CfsSysLog unit testing.
 *
 *   Provides only the types, constants and prototypes the module uses. The
 *   functions are implemented by CfeStubs.cpp, which records calls and returns
 *   values the tests set.
 */
#ifndef FPRIME_CFS_CFSSYSLOG_UT_STUB_CFE_H
#define FPRIME_CFS_CFSSYSLOG_UT_STUB_CFE_H

#include <stddef.h>
#include <stdint.h>

#if defined(__cplusplus)
extern "C" {
#endif

typedef uint8_t uint8;
typedef uint32_t uint32;
typedef int32_t int32;

typedef int32 CFE_Status_t;
typedef uint32 CFE_ES_AppId_t;
typedef uint32 osal_id_t;
typedef uint32 osal_index_t;
typedef uint32 osal_objtype_t;

#define CFE_SUCCESS ((CFE_Status_t)0)
#define CFE_ES_ERR_SYS_LOG_FULL ((CFE_Status_t)0xc4000006)
#define CFE_ES_ERR_SYS_LOG_TRUNCATED ((CFE_Status_t)0x44000029)
#define CFE_ES_ERR_RESOURCEID_NOT_VALID ((CFE_Status_t)0xc400000b)

#define CFE_ES_APPID_UNDEFINED ((CFE_ES_AppId_t)0)

/* Same value as the reference mission configuration */
#define CFE_MISSION_EVS_MAX_MESSAGE_LENGTH 122

enum CFE_ES_AppType { CFE_ES_AppType_CORE = 1, CFE_ES_AppType_EXTERNAL = 2, CFE_ES_AppType_LIBRARY = 3 };
enum CFE_ES_RunStatus { CFE_ES_RunStatus_APP_RUN = 1, CFE_ES_RunStatus_APP_EXIT = 2, CFE_ES_RunStatus_APP_ERROR = 3 };

/* Subset of CFE_ES_AppInfo_t sufficient for CfsSysLog usage */
typedef struct CFE_ES_AppInfo {
    uint32 Type;
} CFE_ES_AppInfo_t;

CFE_Status_t CFE_ES_WriteToSysLog(const char* SpecStringPtr, ...);
void CFE_ES_ExitApp(uint32 ExitStatus);
CFE_Status_t CFE_ES_GetAppID(CFE_ES_AppId_t* AppIdPtr);
CFE_Status_t CFE_ES_GetAppInfo(CFE_ES_AppInfo_t* AppInfo, CFE_ES_AppId_t AppId);

#define OS_SUCCESS (0)
#define OS_ERROR (-1)
#define OS_MAX_TASKS 8
#define OS_OBJECT_TYPE_OS_TASK 0x01

osal_id_t OS_TaskGetId(void);
int32 OS_ObjectIdToArrayIndex(osal_objtype_t idtype, osal_id_t object_id, osal_index_t* ArrayIndex);
int32 OS_TaskDelay(uint32 millisecond);

#if defined(__cplusplus)
}
#endif

#endif
