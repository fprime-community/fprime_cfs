/**
 * @file
 *   Minimal cFE stub header for FPrimeCfs/CfsSysLog unit testing.
 *
 *   Provides only the types, constants and prototypes the module uses. The
 *   function is implemented by CfeStubs.cpp, which records calls and returns
 *   the value the tests set.
 */
#ifndef FPRIME_CFS_CFSSYSLOG_UT_STUB_CFE_H
#define FPRIME_CFS_CFSSYSLOG_UT_STUB_CFE_H

#include <stddef.h>
#include <stdint.h>

#if defined(__cplusplus)
extern "C" {
#endif

typedef uint32_t uint32;
typedef int32_t int32;

typedef int32 CFE_Status_t;
typedef uint32 osal_id_t;

#define CFE_SUCCESS ((CFE_Status_t)0)
#define CFE_ES_ERR_SYS_LOG_FULL ((CFE_Status_t)0xc4000006)
#define CFE_ES_ERR_SYS_LOG_TRUNCATED ((CFE_Status_t)0x44000029)

/* Same value as the reference mission configuration */
#define CFE_MISSION_EVS_MAX_MESSAGE_LENGTH 122

CFE_Status_t CFE_ES_WriteToSysLog(const char* SpecStringPtr, ...);

#if defined(__cplusplus)
}
#endif

#endif
