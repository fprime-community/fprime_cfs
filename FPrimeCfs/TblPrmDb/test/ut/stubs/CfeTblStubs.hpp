// ======================================================================
// \title  CfeTblStubs.hpp
// \brief  cFE and OSAL stubs used by TblPrmDb unit tests
//
// The stubs model one registered double-buffered table: two buffers of which
// one is active, a staged image awaiting validation or activation, a table
// file image and a Critical Data Store copy. A load or an activation makes the
// other buffer the active one, as cFE does. Every call can be forced to return
// a status. The OSAL file calls write files held in memory, and the Executive
// and File Services calls answer as cFE does on a little-endian processor.
// ======================================================================
#ifndef FPRIME_CFS_TBLPRMDB_UT_CFE_TBL_STUBS_HPP
#define FPRIME_CFS_TBLPRMDB_UT_CFE_TBL_STUBS_HPP

#include <map>
#include <string>
#include <vector>

#include "FPrimeCfs/TblPrmDb/TblPrmDbTable.hpp"
#include "cfe.h"

namespace CfeTblStub {

//! Handle the stub gives the registered table
constexpr CFE_TBL_Handle_t HANDLE = 7;

//! Application ID and name the Executive Services stubs return
constexpr CFE_ES_AppId_t APP_ID = 0x00110007;
constexpr const char* APP_NAME = "UT_APP";

//! Values the File Services stub writes in the cFE file header
constexpr uint32 SPACECRAFT_ID = 0x42;
constexpr uint32 PROCESSOR_ID = 1;
constexpr uint32 TIME_SECONDS = 1000;
constexpr uint32 TIME_SUBSECONDS = 0x80000000;

//! Files held in memory and the forced statuses of the calls that write them
struct Files {
    std::map<std::string, std::vector<U8>> contents;  //!< Closed and open files by path
    std::string openPath;                             //!< Path of the open file; empty when none is open
    osal_id_t openId = 0;                             //!< ID of the open file
    U32 openCount = 0;                                //!< Files opened
    U32 closeCount = 0;                               //!< Files closed
    U32 writeCount = 0;                               //!< OS_write calls, including those of the file header
    U32 removeCount = 0;                              //!< OS_remove calls

    // Forced statuses: used instead of the modelled behaviour when not success
    CFE_Status_t getAppIdStatus = CFE_SUCCESS;
    CFE_Status_t getAppNameStatus = CFE_SUCCESS;
    int32 openStatus = OS_SUCCESS;
    CFE_Status_t writeHeaderStatus = CFE_SUCCESS;
    U32 writeFailCall = 0;      //!< Number of the one OS_write call that fails; 0 for none
    int32 writeFailStatus = 0;  //!< Status that call returns: an error, or a short byte count
    int32 closeStatus = OS_SUCCESS;
    int32 renameStatus = OS_SUCCESS;
    std::string appName = APP_NAME;  //!< Name CFE_ES_GetAppName returns
};

struct State {
    // Forced statuses: used instead of the modelled behaviour when not
    // CFE_SUCCESS
    CFE_Status_t registerStatus;
    CFE_Status_t loadFileStatus;
    CFE_Status_t loadAddressStatus;
    CFE_Status_t reloadStatus;  //!< Load of the active table's own contents
    CFE_Status_t getAddressStatus;
    U32 getAddressFailCall;  //!< Number of the one CFE_TBL_GetAddress call that fails; 0 for none
    CFE_Status_t releaseStatus;
    CFE_Status_t modifiedStatus;
    CFE_Status_t getStatusStatus;
    CFE_Status_t validateStatus;
    CFE_Status_t updateStatus;

    // Call counts
    U32 registerCount;
    U32 loadFileCount;
    U32 loadAddressCount;
    U32 reloadCount;  //!< Loads of the active table's own contents
    U32 getAddressCount;
    U32 releaseCount;
    U32 modifiedCount;
    U32 getStatusCount;
    U32 validateCount;
    U32 updateCount;
    bool sizeRecorded;   //!< A load recorded the content size: the table can be
                         //!< dumped
    U32 badHandleCount;  //!< Calls made with a handle other than HANDLE

    // Arguments of the registration
    char registeredName[64];
    size_t registeredSize;
    uint16 registeredOptions;
    CFE_TBL_CallbackFuncPtr_t validationFunction;
    char loadedFile[128];

    // Modelled table
    bool loaded;                          //!< The active buffer holds a table
    U32 addressHeld;                      //!< Addresses obtained and not released
    bool validationPending;               //!< Ground asked for validation of the staged image
    bool updatePending;                   //!< Ground asked for activation of the staged image
    CFE_Status_t lastValidationResult;    //!< Result of the validation function in
                                          //!< CFE_TBL_Validate
    FPrimeCfs::TblPrmDbTable buffers[2];  //!< The two table buffers
    U32 activeIndex;                      //!< Index of the active buffer
    U32 lockedIndex;                      //!< Index of the buffer the held address locks
    bool updated;                         //!< A load or update not yet reported by an address call
    FPrimeCfs::TblPrmDbTable staged;      //!< Image loaded by ground, awaiting activation
    FPrimeCfs::TblPrmDbTable file;        //!< Contents of the table file
    FPrimeCfs::TblPrmDbTable cds;         //!< Critical Data Store copy
    bool updateWithAddressHeld;           //!< CFE_TBL_Update was called while an address
                                          //!< was held

    //! The active buffer
    FPrimeCfs::TblPrmDbTable& active() { return this->buffers[this->activeIndex]; }
};

//! The stub state
State& state();

//! The files
Files& files();

//! Reset the stub state: nothing registered, every call succeeds, the table
//! file is absent, no file exists
void reset();

//! An empty table image with the layout fields of this build
FPrimeCfs::TblPrmDbTable emptyImage();

}  // namespace CfeTblStub

#endif
