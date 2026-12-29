// ======================================================================
// \title  TblPrmDb.cpp
// \brief  cpp file for TblPrmDb component implementation class
// ======================================================================

#include "FPrimeCfs/TblPrmDb/TblPrmDb.hpp"

#include <cstring>
#include <limits>

#include "Fw/Types/Assert.hpp"
#include "Fw/Types/ExternalString.hpp"
#include "Fw/Types/StringUtils.hpp"

namespace FPrimeCfs {

using TblPrmDbLayout::SLOT_CAPACITY;
using TblPrmDbLayout::SLOT_VALUE_SIZE;

static_assert(sizeof(TblPrmDbTable) <= CFE_PLATFORM_TBL_MAX_DBL_TABLE_SIZE,
              "The parameter table exceeds CFE_PLATFORM_TBL_MAX_DBL_TABLE_SIZE: lower "
              "TBL_PRM_DB_SLOT_CAPACITY or "
              "TBL_PRM_DB_SLOT_VALUE_SIZE");
static_assert(sizeof(CFE_Status_t) == sizeof(I32), "CFE_Status_t must be reportable as I32");

namespace {

//! Suffix of the temporary file PRM_SAVE_FILE writes beside the table file
const char* const TEMPORARY_SUFFIX = ".tmp";

//! Size of a temporary file path buffer
constexpr FwSizeType TEMPORARY_PATH_SIZE = OS_MAX_PATH_LEN;

//! Offsets of the table header fields in a table file, after the cFE file
//! header
constexpr FwSizeType HEADER_NUM_BYTES_OFFSET = 8;
constexpr FwSizeType HEADER_TABLE_NAME_OFFSET = 12;

static_assert(offsetof(CFE_TBL_File_Hdr_t, Reserved) == 0, "CFE_TBL_File_Hdr_t layout differs");
static_assert(offsetof(CFE_TBL_File_Hdr_t, Offset) == 4, "CFE_TBL_File_Hdr_t layout differs");
static_assert(offsetof(CFE_TBL_File_Hdr_t, NumBytes) == HEADER_NUM_BYTES_OFFSET, "CFE_TBL_File_Hdr_t layout differs");
static_assert(offsetof(CFE_TBL_File_Hdr_t, TableName) == HEADER_TABLE_NAME_OFFSET, "CFE_TBL_File_Hdr_t layout differs");
static_assert(sizeof(TblPrmDbTable) <= std::numeric_limits<U32>::max(), "The table size must fit the table header");
static_assert(CFE_MISSION_TBL_MAX_FULL_NAME_LEN >= CFE_MISSION_MAX_API_LEN + CFE_MISSION_TBL_MAX_NAME_LENGTH,
              "The table header name field must hold an application name, '.' and a table name");

}  // namespace

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

TblPrmDb::TblPrmDb(const char* const compName) : TblPrmDbComponentBase(compName) {
    this->m_emptyTable.slotCapacity = SLOT_CAPACITY;
    this->m_emptyTable.slotValueSize = SLOT_VALUE_SIZE;
    this->m_emptyTable.idSize = static_cast<U32>(sizeof(FwPrmIdType));
}

TblPrmDb::~TblPrmDb() {}

void TblPrmDb::setup() {
    FW_ASSERT(!this->m_registered);
    // The table name and file are FPP string constants, which are not constant
    // expressions
    FW_ASSERT(Fw::StringUtils::string_length(TBL_PRM_DB_TABLE_NAME, CFE_MISSION_TBL_MAX_NAME_LENGTH) <
              CFE_MISSION_TBL_MAX_NAME_LENGTH);
    FW_ASSERT(Fw::StringUtils::string_length(TBL_PRM_DB_TABLE_FILE, OS_MAX_PATH_LEN) < OS_MAX_PATH_LEN);
    // The temporary file of PRM_SAVE_FILE has the table file path and a suffix
    FW_ASSERT(Fw::StringUtils::string_length(TBL_PRM_DB_TABLE_FILE, OS_MAX_PATH_LEN) +
                  Fw::StringUtils::string_length(TEMPORARY_SUFFIX, OS_MAX_PATH_LEN) <
              TEMPORARY_PATH_SIZE);

    const CFE_Status_t registerStatus = CFE_TBL_Register(
        &this->m_handle, TBL_PRM_DB_TABLE_NAME, sizeof(TblPrmDbTable),
        CFE_TBL_OPT_DBL_BUFFER | CFE_TBL_OPT_LOAD_DUMP | CFE_TBL_OPT_CRITICAL, &TblPrmDb::validateTable);
    if (registerStatus < CFE_SUCCESS) {
        this->reportError(TblPrmDb_TableCall::REGISTER, registerStatus);
        this->updateState();
        return;
    }
    this->m_registered = true;
    if (registerStatus == CFE_TBL_WARN_NOT_CRITICAL) {
        this->log_WARNING_HI_TableNotCritical();
    }

    const bool recovered = (registerStatus == CFE_TBL_INFO_RECOVERED_TBL);
    if (!(recovered && this->serveRecovered())) {
        this->loadTable();
        if (this->m_contentsValid) {
            const CFE_Status_t addressStatus = this->obtainAddress();
            if (addressStatus < CFE_SUCCESS) {
                this->reportError(TblPrmDb_TableCall::SETUP_GET_ADDRESS, addressStatus);
            }
        }
    }

    if (this->m_contentsValid) {
        TblPrmDb_TableSource source = TblPrmDb_TableSource::EMPTY;
        switch (this->m_source.e) {
            case TblPrmDb_TableState::RECOVERED:
                source = TblPrmDb_TableSource::RECOVERED;
                break;
            case TblPrmDb_TableState::FROM_FILE:
                source = TblPrmDb_TableSource::FROM_FILE;
                break;
            case TblPrmDb_TableState::EMPTY:
                source = TblPrmDb_TableSource::EMPTY;
                break;
            default:
                FW_ASSERT(0, static_cast<FwAssertArgType>(this->m_source.e));
                break;
        }
        this->log_ACTIVITY_HI_TableLoaded(source);
    }
    this->updateState();
}

bool TblPrmDb::serveRecovered() {
    const CFE_Status_t addressStatus = this->obtainAddress();
    if (addressStatus < CFE_SUCCESS) {
        this->reportError(TblPrmDb_TableCall::SETUP_GET_ADDRESS, addressStatus);
    }
    if (this->m_table == nullptr) {
        return false;
    }
    TblPrmDb_TableRule rule = TblPrmDb_TableRule::V0_LAYOUT;
    if (!TblPrmDb::findViolation(*this->m_table, rule)) {
        this->m_contentsValid = true;
        this->m_source = TblPrmDb_TableState::RECOVERED;
        this->reloadRecovered();
        return true;
    }
    this->log_WARNING_HI_RecoveredTableInvalid(rule);
    this->m_table = nullptr;
    const CFE_Status_t releaseStatus = CFE_TBL_ReleaseAddress(this->m_handle);
    if (releaseStatus < CFE_SUCCESS) {
        this->reportError(TblPrmDb_TableCall::SETUP_RELEASE_ADDRESS, releaseStatus);
    }
    return false;
}

int32 TblPrmDb::validateTable(void* tablePtr) {
    if (tablePtr == nullptr) {
        return -1;
    }
    const TblPrmDbTable& table = *static_cast<const TblPrmDbTable*>(tablePtr);
    TblPrmDb_TableRule rule = TblPrmDb_TableRule::V0_LAYOUT;
    if (!TblPrmDb::findViolation(table, rule)) {
        return CFE_SUCCESS;
    }
    // V0 to V3 are reported as -1 to -4
    static const int32 RULE_STATUS[] = {-1, -2, -3, -4};
    FW_ASSERT(rule.e <= TblPrmDb_TableRule::V3_DUPLICATE_ID, static_cast<FwAssertArgType>(rule.e));
    return RULE_STATUS[rule.e];
}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

Fw::ParamValid TblPrmDb::getPrm_handler(FwIndexType portNum, FwPrmIdType id, Fw::ParamBuffer& val) {
    // Guarded port: the component lock is held
    if (this->m_table == nullptr) {
        return Fw::ParamValid::INVALID;
    }
    const U32 index = this->findSlot(id);
    if (index >= SLOT_CAPACITY) {
        return Fw::ParamValid::INVALID;
    }
    const TblPrmDbSlot& slot = this->m_table->slots[index];
    const U32 size = slot.size;
    if (size > SLOT_VALUE_SIZE) {
        return Fw::ParamValid::INVALID;
    }
    (void)std::memcpy(val.getBuffAddr(), slot.value, size);
    const Fw::SerializeStatus status = val.setBuffLen(size);
    FW_ASSERT(status == Fw::FW_SERIALIZE_OK, static_cast<FwAssertArgType>(status));
    return Fw::ParamValid::VALID;
}

void TblPrmDb::pingIn_handler(FwIndexType portNum, U32 key) {
    this->pingOut_out(0, key);
}

void TblPrmDb::run_handler(FwIndexType portNum, U32 context) {
    if (!this->m_registered) {
        return;
    }
    FW_ASSERT(portNum == 0, static_cast<FwAssertArgType>(portNum));
    bool called[TICK_CALL_COUNT] = {};
    CFE_Status_t statuses[TICK_CALL_COUNT] = {};
    bool updated = false;

    statuses[TICK_GET_STATUS] = CFE_TBL_GetStatus(this->m_handle);
    called[TICK_GET_STATUS] = true;

    if (statuses[TICK_GET_STATUS] == CFE_TBL_INFO_VALIDATION_PENDING) {
        // The address stays held: gets are served while the loaded image is
        // validated
        statuses[TICK_VALIDATE] = CFE_TBL_Validate(this->m_handle);
        called[TICK_VALIDATE] = true;
    } else if (statuses[TICK_GET_STATUS] == CFE_TBL_INFO_UPDATE_PENDING) {
        // The held address locks the active buffer, which the update makes the
        // inactive one: kept, it would block the next ground load
        this->lock();
        if (this->m_table != nullptr) {
            this->m_table = nullptr;
            statuses[TICK_RELEASE] = CFE_TBL_ReleaseAddress(this->m_handle);
            called[TICK_RELEASE] = true;
        }
        statuses[TICK_UPDATE] = CFE_TBL_Update(this->m_handle);
        called[TICK_UPDATE] = true;
        if (statuses[TICK_UPDATE] == CFE_SUCCESS) {
            this->m_contentsValid = true;
            this->m_source = TblPrmDb_TableState::FROM_GROUND;
            updated = true;
        }
        if (this->m_contentsValid) {
            statuses[TICK_GET_ADDRESS] = this->obtainAddress();
            called[TICK_GET_ADDRESS] = true;
        }
        this->unLock();
    } else if ((this->m_table == nullptr) && this->m_contentsValid) {
        this->lock();
        statuses[TICK_GET_ADDRESS] = this->obtainAddress();
        called[TICK_GET_ADDRESS] = true;
        this->unLock();
    } else {
        // Nothing pending and the address is held
    }

    if (updated) {
        TblPrmDb::increment(this->m_tableUpdatedCount);
        this->log_ACTIVITY_HI_TableUpdated();
        this->tlmWrite_TableUpdatedCount(this->m_tableUpdatedCount);
    }
    for (U32 call = 0; call < TICK_CALL_COUNT; call++) {
        if (called[call]) {
            this->recordTickStatus(static_cast<TickCall>(call), statuses[call]);
        }
    }
    this->updateState();
}

void TblPrmDb::setPrm_handler(FwIndexType portNum, FwPrmIdType id, Fw::ParamBuffer& val) {
    // m_table is written only by this task after setup
    if (this->m_table == nullptr) {
        TblPrmDb::increment(this->m_tableNotLoadedCount);
        this->log_WARNING_HI_TableNotLoaded(id);
        this->tlmWrite_TableNotLoadedCount(this->m_tableNotLoadedCount);
        return;
    }
    const FwSizeType size = val.getSize();
    if (size > SLOT_VALUE_SIZE) {
        TblPrmDb::increment(this->m_valueTooLargeCount);
        this->log_WARNING_HI_ValueTooLarge(id, size);
        this->tlmWrite_ValueTooLargeCount(this->m_valueTooLargeCount);
        return;
    }

    bool full = false;
    this->lock();
    U32 index = this->findSlot(id);
    const bool adding = (index >= SLOT_CAPACITY);
    if (adding) {
        index = FW_MIN(this->m_table->numUsed, SLOT_CAPACITY);
        full = (index >= SLOT_CAPACITY);
    }
    if (!full) {
        FW_ASSERT(index < SLOT_CAPACITY, static_cast<FwAssertArgType>(index));
        TblPrmDbSlot& slot = this->m_table->slots[index];
        slot.id = id;
        slot.size = static_cast<U32>(size);
        (void)std::memset(slot.value, 0, sizeof slot.value);
        (void)std::memcpy(slot.value, val.getBuffAddr(), static_cast<size_t>(size));
        if (adding) {
            // The slot is complete before it is counted as used
            this->m_table->numUsed = index + 1;
        }
    }
    this->unLock();

    if (full) {
        TblPrmDb::increment(this->m_tableFullCount);
        this->log_WARNING_HI_TableFull(id);
        this->tlmWrite_TableFullCount(this->m_tableFullCount);
        return;
    }
    // Recomputes the table CRC and rewrites the Critical Data Store copy
    const CFE_Status_t status = CFE_TBL_Modified(this->m_handle);
    if (status < CFE_SUCCESS) {
        this->reportError(TblPrmDb_TableCall::MODIFIED, status);
    }
}

// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

void TblPrmDb::PRM_SAVE_FILE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    TblPrmDb_SaveStage stage = TblPrmDb_SaveStage::NO_TABLE;
    I32 status = 0;
    const bool saved = this->saveTableFile(stage, status);
    if (saved) {
        this->log_ACTIVITY_HI_TableFileSaved(static_cast<U32>(sizeof(TblPrmDbTable)));
    } else {
        this->log_WARNING_HI_TableFileSaveFailed(stage, status);
    }
    this->cmdResponse_out(opCode, cmdSeq, saved ? Fw::CmdResponse::OK : Fw::CmdResponse::EXECUTION_ERROR);
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

bool TblPrmDb::saveTableFile(TblPrmDb_SaveStage& stage, I32& status) {
    // m_table is written only by this task after setup, which also makes
    // every change to the table: the table does not change during the save
    if (this->m_table == nullptr) {
        stage = TblPrmDb_SaveStage::NO_TABLE;
        status = 0;
        return false;
    }

    // Table Services names the table <application>.<table>
    stage = TblPrmDb_SaveStage::APP_NAME;
    CFE_ES_AppId_t appId;
    status = static_cast<I32>(CFE_ES_GetAppID(&appId));
    if (status != CFE_SUCCESS) {
        return false;
    }
    char appName[CFE_MISSION_MAX_API_LEN] = {};
    status = static_cast<I32>(CFE_ES_GetAppName(appName, appId, sizeof appName));
    if (status != CFE_SUCCESS) {
        return false;
    }
    char tableNameBuffer[CFE_MISSION_TBL_MAX_FULL_NAME_LEN] = {};
    Fw::ExternalString tableName(tableNameBuffer, sizeof tableNameBuffer);
    const Fw::FormatStatus nameStatus = tableName.format("%s.%s", appName, TBL_PRM_DB_TABLE_NAME);
    // The field holds the longest application name and the longest table name
    FW_ASSERT(nameStatus == Fw::FormatStatus::SUCCESS, static_cast<FwAssertArgType>(nameStatus));

    char temporaryPathBuffer[TEMPORARY_PATH_SIZE] = {};
    Fw::ExternalString temporaryPath(temporaryPathBuffer, sizeof temporaryPathBuffer);
    const Fw::FormatStatus pathStatus = temporaryPath.format("%s%s", TBL_PRM_DB_TABLE_FILE, TEMPORARY_SUFFIX);
    // setup checked the length
    FW_ASSERT(pathStatus == Fw::FormatStatus::SUCCESS, static_cast<FwAssertArgType>(pathStatus));

    stage = TblPrmDb_SaveStage::OPEN;
    osal_id_t file{};
    status = static_cast<I32>(
        OS_OpenCreate(&file, temporaryPath.toChar(), OS_FILE_FLAG_CREATE | OS_FILE_FLAG_TRUNCATE, OS_WRITE_ONLY));
    if (status != OS_SUCCESS) {
        return false;
    }

    bool written = this->writeTableFile(file, tableName.toChar(), stage, status);
    const int32 closeStatus = OS_close(file);
    if (written && (closeStatus != OS_SUCCESS)) {
        stage = TblPrmDb_SaveStage::CLOSE;
        status = static_cast<I32>(closeStatus);
        written = false;
    }
    if (written) {
        // The table file is replaced only by a complete temporary file
        stage = TblPrmDb_SaveStage::RENAME;
        status = static_cast<I32>(OS_rename(temporaryPath.toChar(), TBL_PRM_DB_TABLE_FILE));
        written = (status == OS_SUCCESS);
    }
    if (!written) {
        // The failure already reported is the one that matters: a temporary
        // file left behind is overwritten by the next save
        (void)OS_remove(temporaryPath.toChar());
    }
    return written;
}

bool TblPrmDb::writeTableFile(osal_id_t file, const char* tableName, TblPrmDb_SaveStage& stage, I32& status) {
    FW_ASSERT(tableName != nullptr);
    FW_ASSERT(this->m_table != nullptr);

    stage = TblPrmDb_SaveStage::FILE_HEADER;
    CFE_FS_Header_t fileHeader;
    CFE_FS_InitHeader(&fileHeader, "Parameter table", CFE_FS_SubType_TBL_IMG);
    status = static_cast<I32>(CFE_FS_WriteHeader(file, &fileHeader));
    if (status != static_cast<I32>(sizeof(CFE_FS_Header_t))) {
        return false;
    }

    // The table header as the Table Services loader reads it: the reserved
    // and offset fields zero, the size big-endian, the name, and zero fill
    stage = TblPrmDb_SaveStage::TABLE_HEADER;
    U8 tableHeader[sizeof(CFE_TBL_File_Hdr_t)] = {};
    const U32 numBytes = static_cast<U32>(sizeof(TblPrmDbTable));
    tableHeader[HEADER_NUM_BYTES_OFFSET] = static_cast<U8>(numBytes >> 24);
    tableHeader[HEADER_NUM_BYTES_OFFSET + 1] = static_cast<U8>(numBytes >> 16);
    tableHeader[HEADER_NUM_BYTES_OFFSET + 2] = static_cast<U8>(numBytes >> 8);
    tableHeader[HEADER_NUM_BYTES_OFFSET + 3] = static_cast<U8>(numBytes);
    // The last byte of the name field stays zero
    (void)Fw::StringUtils::string_copy(reinterpret_cast<char*>(&tableHeader[HEADER_TABLE_NAME_OFFSET]), tableName,
                                       static_cast<FwSizeType>(CFE_MISSION_TBL_MAX_FULL_NAME_LEN));
    status = static_cast<I32>(OS_write(file, tableHeader, sizeof tableHeader));
    if (status != static_cast<I32>(sizeof tableHeader)) {
        return false;
    }

    stage = TblPrmDb_SaveStage::TABLE_DATA;
    status = static_cast<I32>(OS_write(file, this->m_table, sizeof(TblPrmDbTable)));
    return status == static_cast<I32>(sizeof(TblPrmDbTable));
}

bool TblPrmDb::findViolation(const TblPrmDbTable& table, TblPrmDb_TableRule& rule) {
    if ((table.slotCapacity != SLOT_CAPACITY) || (table.slotValueSize != SLOT_VALUE_SIZE) ||
        (table.idSize != sizeof(FwPrmIdType))) {
        rule = TblPrmDb_TableRule::V0_LAYOUT;
        return true;
    }
    if (table.numUsed > SLOT_CAPACITY) {
        rule = TblPrmDb_TableRule::V1_USED_COUNT;
        return true;
    }
    for (U32 i = 0; i < table.numUsed; i++) {
        if (table.slots[i].size > SLOT_VALUE_SIZE) {
            rule = TblPrmDb_TableRule::V2_VALUE_SIZE;
            return true;
        }
    }
    for (U32 i = 0; i < table.numUsed; i++) {
        for (U32 j = i + 1; j < table.numUsed; j++) {
            if (table.slots[i].id == table.slots[j].id) {
                rule = TblPrmDb_TableRule::V3_DUPLICATE_ID;
                return true;
            }
        }
    }
    return false;
}

U32 TblPrmDb::findSlot(FwPrmIdType id) const {
    FW_ASSERT(this->m_table != nullptr);
    // A used count read from the table is bounded: Table Services, not this
    // component, wrote it on a ground activation
    const U32 numUsed = FW_MIN(this->m_table->numUsed, SLOT_CAPACITY);
    for (U32 i = 0; i < numUsed; i++) {
        if (this->m_table->slots[i].id == id) {
            return i;
        }
    }
    return SLOT_CAPACITY;
}

void TblPrmDb::loadTable() {
    FW_ASSERT(this->m_registered);
    const CFE_Status_t fileStatus = CFE_TBL_Load(this->m_handle, CFE_TBL_SRC_FILE, TBL_PRM_DB_TABLE_FILE);
    // A short or partial file leaves part of the table unwritten
    const bool fileLoaded = (fileStatus >= CFE_SUCCESS) && (fileStatus != CFE_TBL_WARN_SHORT_FILE) &&
                            (fileStatus != CFE_TBL_WARN_PARTIAL_LOAD);
    if (fileLoaded) {
        this->m_contentsValid = true;
        this->m_source = TblPrmDb_TableState::FROM_FILE;
        return;
    }
    this->reportError(TblPrmDb_TableCall::LOAD, fileStatus);
    const CFE_Status_t emptyStatus = CFE_TBL_Load(this->m_handle, CFE_TBL_SRC_ADDRESS, &this->m_emptyTable);
    if (emptyStatus < CFE_SUCCESS) {
        this->reportError(TblPrmDb_TableCall::LOAD_EMPTY, emptyStatus);
        return;
    }
    this->m_contentsValid = true;
    this->m_source = TblPrmDb_TableState::EMPTY;
}

void TblPrmDb::reloadRecovered() {
    FW_ASSERT(this->m_table != nullptr);
    // Table Services records no content size for a table it recovered, and
    // dumps none of it. A load of the recovered contents records the size. The
    // table is double-buffered: the load copies the held buffer into the
    // other one, which becomes the active buffer.
    const CFE_Status_t loadStatus = CFE_TBL_Load(this->m_handle, CFE_TBL_SRC_ADDRESS, this->m_table);
    if (loadStatus < CFE_SUCCESS) {
        // The recovered contents stay served from the buffer still held
        this->reportError(TblPrmDb_TableCall::RELOAD_RECOVERED, loadStatus);
        return;
    }
    this->m_table = nullptr;
    const CFE_Status_t releaseStatus = CFE_TBL_ReleaseAddress(this->m_handle);
    if (releaseStatus < CFE_SUCCESS) {
        this->reportError(TblPrmDb_TableCall::SETUP_RELEASE_ADDRESS, releaseStatus);
    }
    const CFE_Status_t addressStatus = this->obtainAddress();
    if (addressStatus < CFE_SUCCESS) {
        this->reportError(TblPrmDb_TableCall::SETUP_GET_ADDRESS, addressStatus);
    }
}

CFE_Status_t TblPrmDb::obtainAddress() {
    void* address = nullptr;
    const CFE_Status_t status = CFE_TBL_GetAddress(&address, this->m_handle);
    // CFE_TBL_INFO_UPDATED is not an error
    this->m_table = (status >= CFE_SUCCESS) ? static_cast<TblPrmDbTable*>(address) : nullptr;
    return status;
}

void TblPrmDb::reportError(TblPrmDb_TableCall call, CFE_Status_t status) {
    TblPrmDb::increment(this->m_tableServiceErrorCount);
    this->log_WARNING_HI_TableServiceError(call, static_cast<I32>(status));
    this->tlmWrite_TableServiceErrorCount(this->m_tableServiceErrorCount);
}

void TblPrmDb::recordTickStatus(TickCall call, CFE_Status_t status) {
    static const TblPrmDb_TableCall::T TABLE_CALLS[TICK_CALL_COUNT] = {
        TblPrmDb_TableCall::GET_STATUS, TblPrmDb_TableCall::VALIDATE, TblPrmDb_TableCall::RELEASE_ADDRESS,
        TblPrmDb_TableCall::UPDATE, TblPrmDb_TableCall::TICK_GET_ADDRESS};
    FW_ASSERT(call < TICK_CALL_COUNT, static_cast<FwAssertArgType>(call));
    if (status >= CFE_SUCCESS) {
        this->m_tickErrorStatus[call] = CFE_SUCCESS;
        return;
    }
    if (status != this->m_tickErrorStatus[call]) {
        this->m_tickErrorStatus[call] = status;
        this->reportError(TABLE_CALLS[call], status);
    }
}

void TblPrmDb::updateState() {
    TblPrmDb_TableState state = TblPrmDb_TableState::NOT_REGISTERED;
    if (this->m_registered) {
        state = (this->m_table == nullptr) ? TblPrmDb_TableState(TblPrmDb_TableState::NOT_LOADED) : this->m_source;
    }
    // The channel updates on change: an unchanged state is not sent again
    this->tlmWrite_TableState(state);
}

void TblPrmDb::increment(U32& counter) {
    if (counter < std::numeric_limits<U32>::max()) {
        counter++;
    }
}

}  // namespace FPrimeCfs
