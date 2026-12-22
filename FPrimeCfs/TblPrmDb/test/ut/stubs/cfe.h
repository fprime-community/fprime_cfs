/**
 * @file
 *   Minimal cFE stub header for TblPrmDb unit testing.
 *
 *   Provides only the types, constants, and function prototypes of cFE Table
 *   Services used by the TblPrmDb component. The functions are implemented by
 *   CfeTblStubs.cpp, which holds the table buffer and returns scripted
 * statuses. Status values match cfe_error.h of cFE v7.0.1.
 */
#ifndef FPRIME_CFS_TBLPRMDB_UT_STUB_CFE_H
#define FPRIME_CFS_TBLPRMDB_UT_STUB_CFE_H

#include <stddef.h>
#include <stdint.h>

#if defined(__cplusplus)
extern "C" {
#endif

typedef uint16_t uint16;
typedef int16_t int16;
typedef uint32_t uint32;
typedef int32_t int32;

typedef int32 CFE_Status_t;

#define CFE_SUCCESS ((CFE_Status_t)0)

#define CFE_TBL_ERR_INVALID_HANDLE ((CFE_Status_t)0xcc000001)
#define CFE_TBL_INFO_UPDATE_PENDING ((CFE_Status_t)0x4c000004)
#define CFE_TBL_ERR_NEVER_LOADED ((CFE_Status_t)0xcc000005)
#define CFE_TBL_ERR_NO_ACCESS ((CFE_Status_t)0xcc000008)
#define CFE_TBL_ERR_NO_BUFFER_AVAIL ((CFE_Status_t)0xcc00000F)
#define CFE_TBL_ERR_REGISTRY_FULL ((CFE_Status_t)0xcc000006)
#define CFE_TBL_INFO_UPDATED ((CFE_Status_t)0x4c00000E)
#define CFE_TBL_ERR_ACCESS ((CFE_Status_t)0xcc00002c)
#define CFE_STATUS_VALIDATION_FAILURE ((CFE_Status_t)0xc8000007)
#define CFE_TBL_WARN_SHORT_FILE ((CFE_Status_t)0x4c000015)
#define CFE_TBL_INFO_NO_UPDATE_PENDING ((CFE_Status_t)0x4c000017)
#define CFE_TBL_INFO_TABLE_LOCKED ((CFE_Status_t)0x4c000018)
#define CFE_TBL_INFO_VALIDATION_PENDING ((CFE_Status_t)0x4c000019)
#define CFE_TBL_INFO_NO_VALIDATION_PENDING ((CFE_Status_t)0x4c00001A)
#define CFE_TBL_WARN_PARTIAL_LOAD ((CFE_Status_t)0x4c000022)
#define CFE_TBL_WARN_NOT_CRITICAL ((CFE_Status_t)0x4c000026)
#define CFE_TBL_INFO_RECOVERED_TBL ((CFE_Status_t)0x4c000027)

/* Configuration limits (values of the cFS reference configuration) */
#define CFE_PLATFORM_TBL_MAX_DBL_TABLE_SIZE (16384)
#define CFE_MISSION_TBL_MAX_NAME_LENGTH (16)
#define OS_MAX_PATH_LEN (64)

/* Table options */
#define CFE_TBL_OPT_DBL_BUFFER (0x0001)
#define CFE_TBL_OPT_LOAD_DUMP (0x0000)
#define CFE_TBL_OPT_CRITICAL (0x0008)

typedef int16 CFE_TBL_Handle_t;
#define CFE_TBL_BAD_TABLE_HANDLE ((CFE_TBL_Handle_t)0xFFFF)

typedef int32 (*CFE_TBL_CallbackFuncPtr_t)(void* TblPtr);

typedef enum CFE_TBL_SrcEnum { CFE_TBL_SRC_FILE = 0, CFE_TBL_SRC_ADDRESS } CFE_TBL_SrcEnum_t;

/* Table Services API (implemented by CfeTblStubs.cpp) */
CFE_Status_t CFE_TBL_Register(CFE_TBL_Handle_t* TblHandlePtr,
                              const char* Name,
                              size_t Size,
                              uint16 TblOptionFlags,
                              CFE_TBL_CallbackFuncPtr_t TblValidationFuncPtr);
CFE_Status_t CFE_TBL_Load(CFE_TBL_Handle_t TblHandle, CFE_TBL_SrcEnum_t SrcType, const void* SrcDataPtr);
CFE_Status_t CFE_TBL_Update(CFE_TBL_Handle_t TblHandle);
CFE_Status_t CFE_TBL_Validate(CFE_TBL_Handle_t TblHandle);
CFE_Status_t CFE_TBL_Modified(CFE_TBL_Handle_t TblHandle);
CFE_Status_t CFE_TBL_GetAddress(void** TblPtr, CFE_TBL_Handle_t TblHandle);
CFE_Status_t CFE_TBL_ReleaseAddress(CFE_TBL_Handle_t TblHandle);
CFE_Status_t CFE_TBL_GetStatus(CFE_TBL_Handle_t TblHandle);

#if defined(__cplusplus)
}
#endif

#endif
