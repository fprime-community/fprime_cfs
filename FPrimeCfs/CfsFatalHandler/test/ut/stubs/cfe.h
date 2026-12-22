/**
 * @file
 *   Minimal cFE/OSAL stub header for CfsFatalHandler unit testing.
 *
 *   Provides only the types, constants, and function prototypes used by the
 *   CfsFatalHandler component. The functions are implemented by CfeStubs.cpp
 *   which records calls and allows tests to inject return values.
 */
#ifndef FPRIME_CFS_CFSFATALHANDLER_UT_STUB_CFE_H
#define FPRIME_CFS_CFSFATALHANDLER_UT_STUB_CFE_H

#include <stdint.h>

#if defined(__cplusplus)
extern "C" {
#endif

typedef uint32_t uint32;
typedef int32_t int32;

typedef int32 CFE_Status_t;
typedef uint32 CFE_ES_AppId_t;

#define CFE_SUCCESS ((CFE_Status_t)0)
#define CFE_ES_ERR_RESOURCEID_NOT_VALID ((CFE_Status_t)0xc4000001)
#define CFE_ES_ERR_SYS_LOG_FULL ((CFE_Status_t)0xc4000006)

/* Same value as the reference mission configuration; sizes the entries of
 * FPrimeCfs::CfsSysLog, through which the component writes */
#define CFE_MISSION_EVS_MAX_MESSAGE_LENGTH 122

/* Values match CFE_ES_RunStatus_Enum_t */
#define CFE_ES_RunStatus_APP_RUN (1)
#define CFE_ES_RunStatus_APP_EXIT (2)
#define CFE_ES_RunStatus_APP_ERROR (3)

/* Values match CFE_ES_AppType_Enum_t */
#define CFE_ES_AppType_CORE (1)
#define CFE_ES_AppType_EXTERNAL (2)
#define CFE_ES_AppType_LIBRARY (3)

/* Subset of CFE_ES_AppInfo_t sufficient for CfsFatalHandler usage */
typedef struct {
    uint32 Type;
} CFE_ES_AppInfo_t;

/* Executive services API (implemented by CfeStubs.cpp) */
CFE_Status_t CFE_ES_WriteToSysLog(const char* SpecStringPtr, ...);
void CFE_ES_ExitApp(uint32 ExitStatus);
CFE_Status_t CFE_ES_GetAppID(CFE_ES_AppId_t* AppIdPtr);
CFE_Status_t CFE_ES_GetAppInfo(CFE_ES_AppInfo_t* AppInfo, CFE_ES_AppId_t AppId);

/* OSAL API (implemented by CfeStubs.cpp) */
#define OS_SUCCESS (0)
#define OS_ERROR (-1)
int32 OS_TaskDelay(uint32 millisecond);

#if defined(__cplusplus)
}
#endif

#endif
