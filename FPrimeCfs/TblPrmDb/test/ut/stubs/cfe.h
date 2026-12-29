/**
 * @file
 *   Minimal cFE stub header for TblPrmDb unit testing.
 *
 *   Provides only the types, constants, and function prototypes of cFE Table
 *   Services, Executive Services, File Services and the OSAL file API used by
 *   the TblPrmDb component. The functions are implemented by CfeTblStubs.cpp,
 *   which holds the table buffer and the files and returns scripted statuses.
 *   Status values match cfe_error.h of cFE v7.0.1.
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

/* Executive Services */
#define CFE_MISSION_MAX_API_LEN (20)
#define CFE_ES_ERR_RESOURCEID_NOT_VALID ((CFE_Status_t)0xc4000002)
typedef uint32 CFE_ES_AppId_t;
CFE_Status_t CFE_ES_GetAppID(CFE_ES_AppId_t* AppIdPtr);
CFE_Status_t CFE_ES_GetAppName(char* AppName, CFE_ES_AppId_t AppId, size_t BufferLength);

/* Table file header (default_cfe_tbl_extern_typedefs.h) */
#define CFE_MISSION_TBL_MAX_FULL_NAME_LEN (CFE_MISSION_TBL_MAX_NAME_LENGTH + CFE_MISSION_MAX_API_LEN + 4)
typedef struct CFE_TBL_File_Hdr {
    uint32 Reserved;
    uint32 Offset;
    uint32 NumBytes;
    char TableName[CFE_MISSION_TBL_MAX_FULL_NAME_LEN];
} CFE_TBL_File_Hdr_t;

/* File Services (default_cfe_fs_filedef.h) */
#define CFE_FS_HDR_DESC_MAX_LEN (32)
#define CFE_FS_FILE_CONTENT_ID (0x63464531)
#define CFE_FS_SubType_TBL_IMG (8)
typedef struct CFE_FS_Header {
    uint32 ContentType;
    uint32 SubType;
    uint32 Length;
    uint32 SpacecraftID;
    uint32 ProcessorID;
    uint32 ApplicationID;
    uint32 TimeSeconds;
    uint32 TimeSubSeconds;
    char Description[CFE_FS_HDR_DESC_MAX_LEN];
} CFE_FS_Header_t;

/* OSAL file API */
typedef uint32 osal_id_t;
#define OS_SUCCESS (0)
#define OS_ERROR (-1)
#define OS_WRITE_ONLY (1)
#define OS_FILE_FLAG_CREATE (0x01)
#define OS_FILE_FLAG_TRUNCATE (0x02)
int32 OS_OpenCreate(osal_id_t* filedes, const char* path, int32 flags, int32 access_mode);
int32 OS_write(osal_id_t filedes, const void* buffer, size_t nbytes);
int32 OS_close(osal_id_t filedes);
int32 OS_rename(const char* old_filename, const char* new_filename);
int32 OS_remove(const char* path);

void CFE_FS_InitHeader(CFE_FS_Header_t* Hdr, const char* Description, uint32 SubType);
CFE_Status_t CFE_FS_WriteHeader(osal_id_t FileDes, CFE_FS_Header_t* Hdr);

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
