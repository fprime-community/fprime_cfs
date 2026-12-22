// ======================================================================
// \title  CfeTblStubs.cpp
// \brief  cFE Table Services stubs used by TblPrmDb unit tests
// ======================================================================
#include "CfeTblStubs.hpp"

#include <cstring>

namespace CfeTblStub {

State& state() {
    static State s_state;
    return s_state;
}

void reset() {
    State& s = state();
    (void)std::memset(&s, 0, sizeof(State));
    // The table file is absent until a test supplies one
    s.loadFileStatus = CFE_TBL_ERR_ACCESS;
}

FPrimeCfs::TblPrmDbTable emptyImage() {
    FPrimeCfs::TblPrmDbTable table;
    (void)std::memset(&table, 0, sizeof table);
    table.slotCapacity = FPrimeCfs::TblPrmDbLayout::SLOT_CAPACITY;
    table.slotValueSize = FPrimeCfs::TblPrmDbLayout::SLOT_VALUE_SIZE;
    table.idSize = sizeof(FwPrmIdType);
    return table;
}

namespace {

//! Count a call made with the wrong handle
void checkHandle(CFE_TBL_Handle_t handle) {
    if (handle != HANDLE) {
        state().badHandleCount++;
    }
}

//! Load an image as CFE_TBL_Load does for a double-buffered table: copy it
//! into the inactive buffer, validate it, make that buffer the active one and
//! write the CDS copy
CFE_Status_t loadImage(const FPrimeCfs::TblPrmDbTable& image) {
    State& s = state();
    const U32 inactive = 1 - s.activeIndex;
    if ((s.addressHeld > 0) && (s.lockedIndex == inactive)) {
        return CFE_TBL_ERR_NO_BUFFER_AVAIL;
    }
    FPrimeCfs::TblPrmDbTable copy = image;
    if ((s.validationFunction != nullptr) && (s.validationFunction(&copy) != CFE_SUCCESS)) {
        return CFE_STATUS_VALIDATION_FAILURE;
    }
    s.buffers[inactive] = copy;
    s.activeIndex = inactive;
    s.cds = copy;
    s.loaded = true;
    s.sizeRecorded = true;
    s.updated = true;
    return CFE_SUCCESS;
}

}  // namespace

}  // namespace CfeTblStub

extern "C" CFE_Status_t CFE_TBL_Register(CFE_TBL_Handle_t* TblHandlePtr,
                                         const char* Name,
                                         size_t Size,
                                         uint16 TblOptionFlags,
                                         CFE_TBL_CallbackFuncPtr_t TblValidationFuncPtr) {
    CfeTblStub::State& s = CfeTblStub::state();
    s.registerCount++;
    (void)std::strncpy(s.registeredName, Name, sizeof s.registeredName - 1);
    s.registeredSize = Size;
    s.registeredOptions = TblOptionFlags;
    s.validationFunction = TblValidationFuncPtr;
    if (s.registerStatus < CFE_SUCCESS) {
        return s.registerStatus;
    }
    *TblHandlePtr = CfeTblStub::HANDLE;
    if (s.registerStatus == CFE_TBL_INFO_RECOVERED_TBL) {
        // The test put the recovered contents in the CDS copy
        s.active() = s.cds;
        s.loaded = true;
        // As cFE 7.0.1: the recovery records no content size
        s.sizeRecorded = false;
        // As cFE: the recovery notifies the access descriptor of an update
        s.updated = true;
    }
    return s.registerStatus;
}

extern "C" CFE_Status_t CFE_TBL_Load(CFE_TBL_Handle_t TblHandle, CFE_TBL_SrcEnum_t SrcType, const void* SrcDataPtr) {
    CfeTblStub::State& s = CfeTblStub::state();
    CfeTblStub::checkHandle(TblHandle);
    if (SrcType == CFE_TBL_SRC_FILE) {
        s.loadFileCount++;
        (void)std::strncpy(s.loadedFile, static_cast<const char*>(SrcDataPtr), sizeof s.loadedFile - 1);
        if (s.loadFileStatus < CFE_SUCCESS) {
            return s.loadFileStatus;
        }
        const CFE_Status_t status = CfeTblStub::loadImage(s.file);
        return (status == CFE_SUCCESS) ? s.loadFileStatus : status;
    }
    if (SrcDataPtr == &s.active()) {
        // The held active contents are loaded into the other buffer
        s.reloadCount++;
        if (s.reloadStatus != CFE_SUCCESS) {
            return s.reloadStatus;
        }
        return CfeTblStub::loadImage(s.active());
    }
    s.loadAddressCount++;
    if (s.loadAddressStatus != CFE_SUCCESS) {
        return s.loadAddressStatus;
    }
    return CfeTblStub::loadImage(*static_cast<const FPrimeCfs::TblPrmDbTable*>(SrcDataPtr));
}

extern "C" CFE_Status_t CFE_TBL_GetAddress(void** TblPtr, CFE_TBL_Handle_t TblHandle) {
    CfeTblStub::State& s = CfeTblStub::state();
    CfeTblStub::checkHandle(TblHandle);
    s.getAddressCount++;
    *TblPtr = nullptr;
    if (s.getAddressCount == s.getAddressFailCall) {
        return CFE_TBL_ERR_NO_ACCESS;
    }
    if (s.getAddressStatus < CFE_SUCCESS) {
        return s.getAddressStatus;
    }
    if (!s.loaded) {
        return CFE_TBL_ERR_NEVER_LOADED;
    }
    *TblPtr = &s.active();
    s.lockedIndex = s.activeIndex;
    s.addressHeld++;
    if (s.getAddressStatus != CFE_SUCCESS) {
        return s.getAddressStatus;
    }
    // As cFE: the first address obtained after a load or update reports it
    const bool updated = s.updated;
    s.updated = false;
    return updated ? CFE_TBL_INFO_UPDATED : CFE_SUCCESS;
}

extern "C" CFE_Status_t CFE_TBL_ReleaseAddress(CFE_TBL_Handle_t TblHandle) {
    CfeTblStub::State& s = CfeTblStub::state();
    CfeTblStub::checkHandle(TblHandle);
    s.releaseCount++;
    if (s.addressHeld > 0) {
        s.addressHeld--;
    }
    if (s.releaseStatus != CFE_SUCCESS) {
        return s.releaseStatus;
    }
    return s.updated ? CFE_TBL_INFO_UPDATED : CFE_SUCCESS;
}

extern "C" CFE_Status_t CFE_TBL_Modified(CFE_TBL_Handle_t TblHandle) {
    CfeTblStub::State& s = CfeTblStub::state();
    CfeTblStub::checkHandle(TblHandle);
    s.modifiedCount++;
    if (s.modifiedStatus != CFE_SUCCESS) {
        return s.modifiedStatus;
    }
    s.cds = s.active();
    return CFE_SUCCESS;
}

extern "C" CFE_Status_t CFE_TBL_GetStatus(CFE_TBL_Handle_t TblHandle) {
    CfeTblStub::State& s = CfeTblStub::state();
    CfeTblStub::checkHandle(TblHandle);
    s.getStatusCount++;
    if (s.getStatusStatus != CFE_SUCCESS) {
        return s.getStatusStatus;
    }
    if (s.validationPending) {
        return CFE_TBL_INFO_VALIDATION_PENDING;
    }
    if (s.updatePending) {
        return CFE_TBL_INFO_UPDATE_PENDING;
    }
    return CFE_SUCCESS;
}

extern "C" CFE_Status_t CFE_TBL_Validate(CFE_TBL_Handle_t TblHandle) {
    CfeTblStub::State& s = CfeTblStub::state();
    CfeTblStub::checkHandle(TblHandle);
    s.validateCount++;
    if (s.validateStatus != CFE_SUCCESS) {
        return s.validateStatus;
    }
    if (!s.validationPending) {
        return CFE_TBL_INFO_NO_VALIDATION_PENDING;
    }
    s.validationPending = false;
    s.lastValidationResult = s.validationFunction(&s.staged);
    return CFE_SUCCESS;
}

extern "C" CFE_Status_t CFE_TBL_Update(CFE_TBL_Handle_t TblHandle) {
    CfeTblStub::State& s = CfeTblStub::state();
    CfeTblStub::checkHandle(TblHandle);
    s.updateCount++;
    if (s.addressHeld > 0) {
        s.updateWithAddressHeld = true;
    }
    if (s.updateStatus != CFE_SUCCESS) {
        return s.updateStatus;
    }
    if (!s.updatePending) {
        return CFE_TBL_INFO_NO_UPDATE_PENDING;
    }
    // As cFE for a double-buffered table: the other buffer becomes active even
    // while an address is held
    s.updatePending = false;
    s.activeIndex = 1 - s.activeIndex;
    s.active() = s.staged;
    s.cds = s.staged;
    s.loaded = true;
    s.updated = true;
    return CFE_SUCCESS;
}
