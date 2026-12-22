// ======================================================================
// \title  CfeTblStubs.hpp
// \brief  cFE Table Services stubs used by TblPrmDb unit tests
//
// The stubs model one registered double-buffered table: two buffers of which
// one is active, a staged image awaiting validation or activation, a table
// file image and a Critical Data Store copy. A load or an activation makes the
// other buffer the active one, as cFE does. Every call can be forced to return
// a status.
// ======================================================================
#ifndef FPRIME_CFS_TBLPRMDB_UT_CFE_TBL_STUBS_HPP
#define FPRIME_CFS_TBLPRMDB_UT_CFE_TBL_STUBS_HPP

#include "FPrimeCfs/TblPrmDb/TblPrmDbTable.hpp"
#include "cfe.h"

namespace CfeTblStub {

//! Handle the stub gives the registered table
constexpr CFE_TBL_Handle_t HANDLE = 7;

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

//! Reset the stub state: nothing registered, every call succeeds, the table
//! file is absent
void reset();

//! An empty table image with the layout fields of this build
FPrimeCfs::TblPrmDbTable emptyImage();

}  // namespace CfeTblStub

#endif
