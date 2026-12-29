// ======================================================================
// \title  TblPrmDbTester.cpp
// \brief  cpp file for TblPrmDb component test harness implementation class
// ======================================================================

#include "TblPrmDbTester.hpp"

#include <atomic>
#include <cstring>
#include <thread>
#include <vector>

namespace FPrimeCfs {

namespace {

using TblPrmDbLayout::SLOT_CAPACITY;
using TblPrmDbLayout::SLOT_VALUE_SIZE;

const FwPrmIdType ID_A = 0x1001;
const FwPrmIdType ID_B = 0x1002;
const FwPrmIdType ID_ABSENT = 0x7777;
const U8 MARKER = 0xEE;
const U32 CMD_SEQ = 17;
const char* const TABLE_FILE = "/cf/prm_tbl.tbl";
const char* const TEMPORARY_FILE = "/cf/prm_tbl.tbl.tmp";
//! Bytes of the cFE file header and of the table header in a table file
const size_t FILE_HEADER_SIZE = 64;
const size_t TABLE_HEADER_SIZE = 52;

//! Append a 32-bit value in big-endian order
void appendBigEndian(std::vector<U8>& bytes, U32 value) {
    bytes.push_back(static_cast<U8>(value >> 24));
    bytes.push_back(static_cast<U8>(value >> 16));
    bytes.push_back(static_cast<U8>(value >> 8));
    bytes.push_back(static_cast<U8>(value));
}

//! Append a string in a zero-filled field
void appendField(std::vector<U8>& bytes, const char* text, size_t size) {
    const size_t length = std::strlen(text);
    ASSERT_LT(length, size);
    bytes.insert(bytes.end(), text, text + length);
    bytes.insert(bytes.end(), size - length, 0);
}

}  // namespace

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

TblPrmDbTester::TblPrmDbTester() : TblPrmDbGTestBase("TblPrmDbTester", MAX_HISTORY_SIZE), component("TblPrmDb") {
    CfeTblStub::reset();
    this->initComponents();
    this->connectPorts();
}

TblPrmDbTester::~TblPrmDbTester() {
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

void TblPrmDbTester::setupEmpty() {
    this->component.setup();
    ASSERT_EQ(CfeTblStub::state().loadAddressCount, 1U);
    ASSERT_NE(this->component.m_table, nullptr);
    this->clearHistory();
}

void TblPrmDbTester::set(FwPrmIdType id, U8 fill, FwSizeType size) {
    Fw::ParamBuffer val;
    ASSERT_LE(size, val.getCapacity());
    (void)std::memset(val.getBuffAddr(), fill, static_cast<size_t>(size));
    ASSERT_EQ(val.setBuffLen(size), Fw::FW_SERIALIZE_OK);
    this->invoke_to_setPrm(0, id, val);
    ASSERT_EQ(this->component.doDispatch(), Fw::QueuedComponentBase::MSG_DISPATCH_OK);
}

Fw::ParamValid TblPrmDbTester::get(FwPrmIdType id, Fw::ParamBuffer& val) {
    val.getBuffAddr()[0] = MARKER;
    EXPECT_EQ(val.setBuffLen(1), Fw::FW_SERIALIZE_OK);
    return this->invoke_to_getPrm(0, id, val);
}

void TblPrmDbTester::expectValue(FwPrmIdType id, U8 fill, FwSizeType size) {
    Fw::ParamBuffer val;
    ASSERT_EQ(this->get(id, val), Fw::ParamValid::VALID);
    ASSERT_EQ(val.getSize(), size);
    for (FwSizeType i = 0; i < size; i++) {
        ASSERT_EQ(val.getBuffAddr()[i], fill) << "byte " << i;
    }
}

void TblPrmDbTester::saveFile(Fw::CmdResponse response) {
    this->sendCmd_PRM_SAVE_FILE(0, CMD_SEQ);
    ASSERT_EQ(this->component.doDispatch(), Fw::QueuedComponentBase::MSG_DISPATCH_OK);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, TblPrmDb::OPCODE_PRM_SAVE_FILE, CMD_SEQ, response);
}

void TblPrmDbTester::expectSaveFailed(TblPrmDb_SaveStage stage, I32 status, const std::vector<U8>& previous) {
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableFileSaveFailed_SIZE(1);
    ASSERT_EVENTS_TableFileSaveFailed(0, stage, status);
    ASSERT_TLM_SIZE(0);
    const CfeTblStub::Files& files = CfeTblStub::files();
    ASSERT_EQ(files.contents.count(TABLE_FILE), 1U);
    ASSERT_EQ(files.contents.at(TABLE_FILE), previous);
    ASSERT_EQ(files.contents.count(TEMPORARY_FILE), 0U);
    ASSERT_TRUE(files.openPath.empty());
    ASSERT_EQ(files.closeCount, files.openCount);
}

std::vector<U8> TblPrmDbTester::expectedTableFile() {
    std::vector<U8> file;
    // cFE file header
    appendBigEndian(file, 0x63464531);  // 'cFE1'
    appendBigEndian(file, 8);           // CFE_FS_SubType_TBL_IMG
    appendBigEndian(file, FILE_HEADER_SIZE);
    appendBigEndian(file, CfeTblStub::SPACECRAFT_ID);
    appendBigEndian(file, CfeTblStub::PROCESSOR_ID);
    appendBigEndian(file, CfeTblStub::APP_ID);
    appendBigEndian(file, CfeTblStub::TIME_SECONDS);
    appendBigEndian(file, CfeTblStub::TIME_SUBSECONDS);
    appendField(file, "Parameter table", 32);
    // Table header: reserved, offset, size, name
    appendBigEndian(file, 0);
    appendBigEndian(file, 0);
    appendBigEndian(file, sizeof(TblPrmDbTable));
    appendField(file, "UT_APP.PrmTbl", TABLE_HEADER_SIZE - 12);
    // The table, in the byte order of the processor
    const U8* const table = reinterpret_cast<const U8*>(&CfeTblStub::state().active());
    file.insert(file.end(), table, table + sizeof(TblPrmDbTable));
    return file;
}

void TblPrmDbTester::tick() {
    this->invoke_to_run(0, 0);
    ASSERT_EQ(this->component.doDispatch(), Fw::QueuedComponentBase::MSG_DISPATCH_OK);
}

void TblPrmDbTester::putSlot(TblPrmDbTable& table, U32 index, FwPrmIdType id, U8 fill, U32 size) {
    ASSERT_LT(index, SLOT_CAPACITY);
    table.slots[index].id = id;
    table.slots[index].size = size;
    (void)std::memset(table.slots[index].value, 0, sizeof table.slots[index].value);
    (void)std::memset(table.slots[index].value, fill, FW_MIN(size, SLOT_VALUE_SIZE));
    if (table.numUsed <= index) {
        table.numUsed = index + 1;
    }
}

void TblPrmDbTester::stageActivation(const TblPrmDbTable& image) {
    // As cFE: a ground load is refused while an address locks the inactive buffer
    const CfeTblStub::State& stub = CfeTblStub::state();
    ASSERT_FALSE((stub.addressHeld > 0) && (stub.lockedIndex != stub.activeIndex));
    CfeTblStub::state().staged = image;
    CfeTblStub::state().updatePending = true;
}

void TblPrmDbTester::expectState(TblPrmDb_TableState state) {
    ASSERT_GE(this->tlmHistory_TableState->size(), 1U);
    ASSERT_EQ(this->tlmHistory_TableState->at(this->tlmHistory_TableState->size() - 1).arg, state);
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void TblPrmDbTester::testGetStored() {
    this->setupEmpty();
    this->set(ID_A, 0x11, 4);
    this->set(ID_B, 0x22, SLOT_VALUE_SIZE);
    this->expectValue(ID_A, 0x11, 4);
    this->expectValue(ID_B, 0x22, SLOT_VALUE_SIZE);
    // A zero-length value is stored and returned
    this->set(ID_A, 0x33, 0);
    this->expectValue(ID_A, 0x33, 0);
}

void TblPrmDbTester::testGetAbsent() {
    this->setupEmpty();
    this->set(ID_A, 0x11, 4);
    Fw::ParamBuffer val;
    ASSERT_EQ(this->get(ID_ABSENT, val), Fw::ParamValid::INVALID);
    ASSERT_EQ(val.getSize(), 1U);
    ASSERT_EQ(val.getBuffAddr()[0], MARKER);
    // An ID left in an unused slot is absent
    CfeTblStub::state().active().slots[SLOT_CAPACITY - 1].id = ID_ABSENT;
    ASSERT_EQ(this->get(ID_ABSENT, val), Fw::ParamValid::INVALID);
    // A slot whose size exceeds the slot value size is absent data
    CfeTblStub::state().active().slots[0].size = SLOT_VALUE_SIZE + 1;
    ASSERT_EQ(this->get(ID_A, val), Fw::ParamValid::INVALID);
    ASSERT_EQ(val.getBuffAddr()[0], MARKER);
    // A used count above the capacity is bounded to the capacity
    CfeTblStub::state().active().slots[0].size = 4;
    CfeTblStub::state().active().numUsed = SLOT_CAPACITY + 100;
    this->expectValue(ID_A, 0x11, 4);
    ASSERT_EQ(this->get(0x5555, val), Fw::ParamValid::INVALID);
}

void TblPrmDbTester::testSetNew() {
    this->setupEmpty();
    const TblPrmDbTable& table = CfeTblStub::state().active();
    ASSERT_EQ(table.numUsed, 0U);
    this->set(ID_A, 0x11, 4);
    ASSERT_EQ(table.numUsed, 1U);
    ASSERT_EQ(table.slots[0].id, ID_A);
    ASSERT_EQ(table.slots[0].size, 4U);
    this->set(ID_B, 0x22, SLOT_VALUE_SIZE);
    ASSERT_EQ(table.numUsed, 2U);
    ASSERT_EQ(table.slots[1].id, ID_B);
    ASSERT_EQ(table.slots[1].size, SLOT_VALUE_SIZE);
    for (U32 i = 0; i < sizeof table.slots[1].value; i++) {
        // Value bytes, then zero padding
        ASSERT_EQ(table.slots[1].value[i], (i < SLOT_VALUE_SIZE) ? 0x22 : 0) << "byte " << i;
    }
    ASSERT_EVENTS_SIZE(0);
}

void TblPrmDbTester::testSetExisting() {
    this->setupEmpty();
    const TblPrmDbTable& table = CfeTblStub::state().active();
    this->set(ID_A, 0x11, 8);
    this->set(ID_B, 0x22, 4);
    this->set(ID_A, 0x33, 2);
    ASSERT_EQ(table.numUsed, 2U);
    ASSERT_EQ(table.slots[0].id, ID_A);
    ASSERT_EQ(table.slots[0].size, 2U);
    for (U32 i = 0; i < sizeof table.slots[0].value; i++) {
        // Bytes of the longer prior value are zeroed
        ASSERT_EQ(table.slots[0].value[i], (i < 2) ? 0x33 : 0) << "byte " << i;
    }
    this->expectValue(ID_A, 0x33, 2);
    this->expectValue(ID_B, 0x22, 4);
}

void TblPrmDbTester::testSetReportsModified() {
    this->setupEmpty();
    CfeTblStub::State& stub = CfeTblStub::state();
    ASSERT_EQ(stub.modifiedCount, 0U);
    this->set(ID_A, 0x11, 4);
    ASSERT_EQ(stub.modifiedCount, 1U);
    // The Critical Data Store copy holds the value after the call
    ASSERT_EQ(std::memcmp(&stub.cds, &stub.active(), sizeof stub.cds), 0);
    this->set(ID_A, 0x12, 4);
    ASSERT_EQ(stub.modifiedCount, 2U);
    ASSERT_EQ(stub.cds.slots[0].value[0], 0x12);
    // A discarded set is not reported
    this->set(ID_B, 0x22, SLOT_VALUE_SIZE + 1);
    ASSERT_EQ(stub.modifiedCount, 2U);
    ASSERT_EQ(stub.badHandleCount, 0U);
}

void TblPrmDbTester::testSetupRegistersCritical() {
    this->component.setup();
    const CfeTblStub::State& stub = CfeTblStub::state();
    ASSERT_EQ(stub.registerCount, 1U);
    ASSERT_STREQ(stub.registeredName, TBL_PRM_DB_TABLE_NAME);
    ASSERT_EQ(stub.registeredSize, sizeof(TblPrmDbTable));
    ASSERT_EQ(stub.registeredOptions, CFE_TBL_OPT_DBL_BUFFER | CFE_TBL_OPT_LOAD_DUMP | CFE_TBL_OPT_CRITICAL);
    ASSERT_EQ(stub.validationFunction, &TblPrmDb::validateTable);
    ASSERT_EQ(this->component.m_handle, CfeTblStub::HANDLE);
    ASSERT_EQ(stub.badHandleCount, 0U);
    ASSERT_EVENTS_TableNotCritical_SIZE(0);
}

void TblPrmDbTester::testSetupLoadsFile() {
    CfeTblStub::State& stub = CfeTblStub::state();
    stub.loadFileStatus = CFE_SUCCESS;
    stub.file = CfeTblStub::emptyImage();
    putSlot(stub.file, 0, ID_A, 0x44, 6);
    this->component.setup();
    ASSERT_EQ(stub.loadFileCount, 1U);
    ASSERT_STREQ(stub.loadedFile, TBL_PRM_DB_TABLE_FILE);
    ASSERT_EQ(stub.loadAddressCount, 0U);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableLoaded_SIZE(1);
    ASSERT_EVENTS_TableLoaded(0, TblPrmDb_TableSource::FROM_FILE);
    ASSERT_TLM_SIZE(1);
    this->expectState(TblPrmDb_TableState::FROM_FILE);
    this->expectValue(ID_A, 0x44, 6);
}

void TblPrmDbTester::testSetupRecoveredValid() {
    CfeTblStub::State& stub = CfeTblStub::state();
    stub.registerStatus = CFE_TBL_INFO_RECOVERED_TBL;
    stub.cds = CfeTblStub::emptyImage();
    putSlot(stub.cds, 0, ID_A, 0x55, 3);
    this->component.setup();
    ASSERT_EQ(stub.loadFileCount, 0U);
    ASSERT_EQ(stub.loadAddressCount, 0U);
    // The recovered contents are loaded once more so that they can be dumped
    ASSERT_EQ(stub.reloadCount, 1U);
    ASSERT_TRUE(stub.sizeRecorded);
    ASSERT_EQ(stub.releaseCount, 1U);
    ASSERT_EQ(stub.getAddressCount, 2U);
    ASSERT_EQ(stub.addressHeld, 1U);
    // The served address is the active buffer, not the one a load or update left
    ASSERT_EQ(this->component.m_table, &stub.active());
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableLoaded(0, TblPrmDb_TableSource::RECOVERED);
    ASSERT_TLM_SIZE(1);
    this->expectState(TblPrmDb_TableState::RECOVERED);
    this->expectValue(ID_A, 0x55, 3);
}

void TblPrmDbTester::testSetupRecoveredInvalid() {
    // One invalid recovered image per rule
    TblPrmDbTable images[4];
    for (TblPrmDbTable& image : images) {
        image = CfeTblStub::emptyImage();
        putSlot(image, 0, ID_A, 0x55, 3);
    }
    images[0].slotValueSize = SLOT_VALUE_SIZE + 1;
    images[1].numUsed = SLOT_CAPACITY + 1;
    images[2].slots[0].size = SLOT_VALUE_SIZE + 1;
    putSlot(images[3], 1, ID_A, 0x56, 3);
    const TblPrmDb_TableRule rules[4] = {TblPrmDb_TableRule::V0_LAYOUT, TblPrmDb_TableRule::V1_USED_COUNT,
                                         TblPrmDb_TableRule::V2_VALUE_SIZE, TblPrmDb_TableRule::V3_DUPLICATE_ID};
    for (U32 i = 0; i < 4; i++) {
        TblPrmDbTester tester;
        CfeTblStub::State& stub = CfeTblStub::state();
        stub.registerStatus = CFE_TBL_INFO_RECOVERED_TBL;
        stub.cds = images[i];
        stub.loadFileStatus = CFE_SUCCESS;
        stub.file = CfeTblStub::emptyImage();
        putSlot(stub.file, 0, ID_B, 0x66, 5);
        tester.component.setup();
        ASSERT_EQ(tester.eventHistory_RecoveredTableInvalid->size(), 1U) << "rule " << i;
        ASSERT_EQ(tester.eventHistory_RecoveredTableInvalid->at(0).rule, rules[i]) << "rule " << i;
        // The invalid contents are released, then the file is loaded and served
        ASSERT_EQ(stub.releaseCount, 1U);
        ASSERT_EQ(stub.loadFileCount, 1U);
        ASSERT_EQ(tester.eventHistory_TableLoaded->size(), 1U);
        ASSERT_EQ(tester.eventHistory_TableLoaded->at(0).source, TblPrmDb_TableSource::FROM_FILE);
        tester.expectState(TblPrmDb_TableState::FROM_FILE);
        tester.expectValue(ID_B, 0x66, 5);
        Fw::ParamBuffer val;
        ASSERT_EQ(tester.get(ID_A, val), Fw::ParamValid::INVALID);
    }
    // The stub state of the last iteration belongs to a destroyed tester
    CfeTblStub::reset();
}

void TblPrmDbTester::testValidationRules() {
    TblPrmDbTable image = CfeTblStub::emptyImage();
    ASSERT_EQ(TblPrmDb::validateTable(&image), CFE_SUCCESS);
    putSlot(image, 0, ID_A, 0x11, SLOT_VALUE_SIZE);
    putSlot(image, 1, ID_B, 0x22, 0);
    ASSERT_EQ(TblPrmDb::validateTable(&image), CFE_SUCCESS);
    // A full table of distinct IDs is valid
    TblPrmDbTable full = CfeTblStub::emptyImage();
    for (U32 i = 0; i < SLOT_CAPACITY; i++) {
        putSlot(full, i, ID_A + i, 0x11, 1);
    }
    ASSERT_EQ(TblPrmDb::validateTable(&full), CFE_SUCCESS);
    ASSERT_EQ(TblPrmDb::validateTable(nullptr), -1);

    // V0: each layout field
    TblPrmDbTable bad = image;
    bad.slotCapacity = SLOT_CAPACITY + 1;
    ASSERT_EQ(TblPrmDb::validateTable(&bad), -1);
    bad = image;
    bad.slotValueSize = SLOT_VALUE_SIZE - 1;
    ASSERT_EQ(TblPrmDb::validateTable(&bad), -1);
    bad = image;
    bad.idSize = sizeof(FwPrmIdType) + 4;
    ASSERT_EQ(TblPrmDb::validateTable(&bad), -1);
    // V1
    bad = image;
    bad.numUsed = SLOT_CAPACITY + 1;
    ASSERT_EQ(TblPrmDb::validateTable(&bad), -2);
    // V2: in a used slot only
    bad = image;
    bad.slots[1].size = SLOT_VALUE_SIZE + 1;
    ASSERT_EQ(TblPrmDb::validateTable(&bad), -3);
    bad = image;
    bad.slots[2].size = SLOT_VALUE_SIZE + 1;
    ASSERT_EQ(TblPrmDb::validateTable(&bad), CFE_SUCCESS);
    // V3: in used slots only
    bad = full;
    bad.slots[SLOT_CAPACITY - 1].id = ID_A;
    ASSERT_EQ(TblPrmDb::validateTable(&bad), -4);
    bad = image;
    bad.slots[2].id = ID_A;
    ASSERT_EQ(TblPrmDb::validateTable(&bad), CFE_SUCCESS);
    // The first violated rule is reported
    bad = full;
    bad.slots[SLOT_CAPACITY - 1].id = ID_A;
    bad.slots[0].size = SLOT_VALUE_SIZE + 1;
    ASSERT_EQ(TblPrmDb::validateTable(&bad), -3);

    // Table Services refuses a ground image that fails: it is not activated
    this->setupEmpty();
    CfeTblStub::State& stub = CfeTblStub::state();
    stub.staged = bad;
    stub.validationPending = true;
    this->tick();
    ASSERT_EQ(stub.lastValidationResult, -3);
    ASSERT_EVENTS_SIZE(0);
}

void TblPrmDbTester::testTickNothingPending() {
    this->setupEmpty();
    this->set(ID_A, 0x11, 4);
    CfeTblStub::State& stub = CfeTblStub::state();
    const U32 getAddressCount = stub.getAddressCount;
    for (U32 i = 0; i < 3; i++) {
        this->tick();
        this->expectValue(ID_A, 0x11, 4);
    }
    ASSERT_EQ(stub.getStatusCount, 3U);
    ASSERT_EQ(stub.releaseCount, 0U);
    ASSERT_EQ(stub.getAddressCount, getAddressCount);
    ASSERT_EQ(stub.validateCount, 0U);
    ASSERT_EQ(stub.updateCount, 0U);
    ASSERT_EQ(stub.addressHeld, 1U);
    // The served address is the active buffer, not the one a load or update left
    ASSERT_EQ(this->component.m_table, &stub.active());
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

void TblPrmDbTester::testTickValidates() {
    this->setupEmpty();
    this->set(ID_A, 0x11, 4);
    CfeTblStub::State& stub = CfeTblStub::state();
    stub.staged = CfeTblStub::emptyImage();
    putSlot(stub.staged, 0, ID_A, 0x99, 4);
    stub.validationPending = true;
    stub.lastValidationResult = -100;
    this->tick();
    ASSERT_EQ(stub.validateCount, 1U);
    ASSERT_EQ(stub.lastValidationResult, CFE_SUCCESS);
    // The active table is still held and served
    ASSERT_EQ(stub.releaseCount, 0U);
    ASSERT_EQ(stub.addressHeld, 1U);
    // The served address is the active buffer, not the one a load or update left
    ASSERT_EQ(this->component.m_table, &stub.active());
    ASSERT_EQ(stub.updateCount, 0U);
    this->expectValue(ID_A, 0x11, 4);
    ASSERT_EVENTS_SIZE(0);
    // Validated once
    this->tick();
    ASSERT_EQ(stub.validateCount, 1U);
}

void TblPrmDbTester::testTickActivates() {
    this->setupEmpty();
    this->set(ID_A, 0x11, 4);
    this->clearHistory();
    CfeTblStub::State& stub = CfeTblStub::state();
    TblPrmDbTable image = CfeTblStub::emptyImage();
    putSlot(image, 0, ID_B, 0x77, 5);
    this->stageActivation(image);
    this->tick();
    ASSERT_EQ(stub.updateCount, 1U);
    ASSERT_FALSE(stub.updateWithAddressHeld);
    ASSERT_EQ(stub.addressHeld, 1U);
    // The served address is the active buffer, not the one a load or update left
    ASSERT_EQ(this->component.m_table, &stub.active());
    // The new table is served; the old value is gone
    this->expectValue(ID_B, 0x77, 5);
    Fw::ParamBuffer val;
    ASSERT_EQ(this->get(ID_A, val), Fw::ParamValid::INVALID);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableUpdated_SIZE(1);
    ASSERT_TLM_TableUpdatedCount_SIZE(1);
    ASSERT_TLM_TableUpdatedCount(0, 1);
    ASSERT_TLM_TableState_SIZE(1);
    this->expectState(TblPrmDb_TableState::FROM_GROUND);
    // A set after the activation goes to the new table
    this->set(ID_A, 0x12, 4);
    ASSERT_EQ(stub.active().numUsed, 2U);
    // A second activation is announced again
    putSlot(image, 0, ID_B, 0x78, 5);
    this->stageActivation(image);
    this->tick();
    ASSERT_EVENTS_TableUpdated_SIZE(2);
    ASSERT_TLM_TableUpdatedCount(1, 2);
    ASSERT_TLM_TableState_SIZE(1);
    this->expectValue(ID_B, 0x78, 5);
    ASSERT_EQ(stub.badHandleCount, 0U);
}

void TblPrmDbTester::testSetTableFull() {
    this->setupEmpty();
    for (U32 i = 0; i < SLOT_CAPACITY; i++) {
        this->set(ID_A + i, static_cast<U8>(i + 1), 4);
    }
    ASSERT_EVENTS_SIZE(0);
    CfeTblStub::State& stub = CfeTblStub::state();
    const TblPrmDbTable before = stub.active();
    const U32 modifiedCount = stub.modifiedCount;
    this->set(ID_ABSENT, 0xAA, 4);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableFull_SIZE(1);
    ASSERT_EVENTS_TableFull(0, ID_ABSENT);
    ASSERT_EQ(std::memcmp(&before, &stub.active(), sizeof before), 0);
    ASSERT_EQ(stub.modifiedCount, modifiedCount);
    Fw::ParamBuffer val;
    ASSERT_EQ(this->get(ID_ABSENT, val), Fw::ParamValid::INVALID);
    // A stored ID is still updated in a full table
    this->set(ID_A, 0xBB, 4);
    ASSERT_EVENTS_SIZE(1);
    this->expectValue(ID_A, 0xBB, 4);
}

void TblPrmDbTester::testSetValueTooLarge() {
    this->setupEmpty();
    this->set(ID_A, 0x11, SLOT_VALUE_SIZE);
    ASSERT_EVENTS_SIZE(0);
    CfeTblStub::State& stub = CfeTblStub::state();
    const TblPrmDbTable before = stub.active();
    this->set(ID_A, 0x22, SLOT_VALUE_SIZE + 1);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ValueTooLarge_SIZE(1);
    ASSERT_EVENTS_ValueTooLarge(0, ID_A, SLOT_VALUE_SIZE + 1);
    ASSERT_EQ(std::memcmp(&before, &stub.active(), sizeof before), 0);
    this->expectValue(ID_A, 0x11, SLOT_VALUE_SIZE);
    this->set(ID_B, 0x22, FW_PARAM_BUFFER_MAX_SIZE);
    ASSERT_EVENTS_ValueTooLarge_SIZE(2);
    ASSERT_EVENTS_ValueTooLarge(1, ID_B, FW_PARAM_BUFFER_MAX_SIZE);
    ASSERT_EQ(stub.active().numUsed, 1U);
}

void TblPrmDbTester::testSetNotLoaded() {
    CfeTblStub::State& stub = CfeTblStub::state();
    // Registered, both loads fail
    stub.loadAddressStatus = CFE_TBL_ERR_NO_ACCESS;
    this->component.setup();
    this->clearHistory();
    this->set(ID_A, 0x11, 4);
    this->set(ID_B, 0x22, 4);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_TableNotLoaded_SIZE(2);
    ASSERT_EVENTS_TableNotLoaded(0, ID_A);
    ASSERT_EVENTS_TableNotLoaded(1, ID_B);
    ASSERT_EQ(stub.modifiedCount, 0U);

    // Not registered
    TblPrmDbTester other;
    CfeTblStub::state().registerStatus = CFE_TBL_ERR_REGISTRY_FULL;
    other.component.setup();
    other.clearHistory();
    other.set(ID_A, 0x11, 4);
    ASSERT_EQ(other.eventHistory_TableNotLoaded->size(), 1U);
    ASSERT_EQ(CfeTblStub::state().modifiedCount, 0U);
    CfeTblStub::reset();
}

void TblPrmDbTester::testGetNotLoaded() {
    Fw::ParamBuffer val;
    // Before setup
    ASSERT_EQ(this->get(ID_A, val), Fw::ParamValid::INVALID);
    ASSERT_EQ(val.getBuffAddr()[0], MARKER);
    // Registered, both loads fail
    CfeTblStub::state().loadAddressStatus = CFE_TBL_ERR_NO_ACCESS;
    this->component.setup();
    ASSERT_EQ(this->get(ID_A, val), Fw::ParamValid::INVALID);
    ASSERT_EQ(val.getSize(), 1U);
    ASSERT_EQ(val.getBuffAddr()[0], MARKER);
    this->expectState(TblPrmDb_TableState::NOT_LOADED);
}

void TblPrmDbTester::testSetupErrors() {
    // Registration
    {
        TblPrmDbTester tester;
        CfeTblStub::state().registerStatus = CFE_TBL_ERR_REGISTRY_FULL;
        tester.component.setup();
        ASSERT_EQ(tester.eventHistory_TableServiceError->size(), 1U);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(0).call, TblPrmDb_TableCall::REGISTER);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(0).status, CFE_TBL_ERR_REGISTRY_FULL);
        ASSERT_EQ(tester.eventsSize, 1U);
        ASSERT_EQ(CfeTblStub::state().loadFileCount, 0U);
        tester.expectState(TblPrmDb_TableState::NOT_REGISTERED);
        // A tick makes no Table Services call
        tester.tick();
        ASSERT_EQ(CfeTblStub::state().getStatusCount, 0U);
    }
    // File load, then empty load
    {
        TblPrmDbTester tester;
        CfeTblStub::state().loadFileStatus = CFE_TBL_ERR_ACCESS;
        CfeTblStub::state().loadAddressStatus = CFE_TBL_ERR_NO_ACCESS;
        tester.component.setup();
        ASSERT_EQ(tester.eventHistory_TableServiceError->size(), 2U);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(0).call, TblPrmDb_TableCall::LOAD);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(0).status, CFE_TBL_ERR_ACCESS);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(1).call, TblPrmDb_TableCall::LOAD_EMPTY);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(1).status, CFE_TBL_ERR_NO_ACCESS);
        ASSERT_EQ(tester.eventHistory_TableLoaded->size(), 0U);
        ASSERT_EQ(CfeTblStub::state().getAddressCount, 0U);
        tester.expectState(TblPrmDb_TableState::NOT_LOADED);
    }
    // Get address
    {
        TblPrmDbTester tester;
        CfeTblStub::state().getAddressStatus = CFE_TBL_ERR_INVALID_HANDLE;
        tester.component.setup();
        ASSERT_EQ(tester.eventHistory_TableServiceError->size(), 2U);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(1).call, TblPrmDb_TableCall::SETUP_GET_ADDRESS);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(1).status, CFE_TBL_ERR_INVALID_HANDLE);
        // The table was loaded, so the load is announced; no table is served
        ASSERT_EQ(tester.eventHistory_TableLoaded->size(), 1U);
        tester.expectState(TblPrmDb_TableState::NOT_LOADED);
        // A later tick obtains the address
        CfeTblStub::state().getAddressStatus = CFE_SUCCESS;
        tester.tick();
        tester.expectState(TblPrmDb_TableState::EMPTY);
    }
    // Release of invalid recovered contents
    {
        TblPrmDbTester tester;
        CfeTblStub::State& stub = CfeTblStub::state();
        stub.registerStatus = CFE_TBL_INFO_RECOVERED_TBL;
        stub.cds = CfeTblStub::emptyImage();
        stub.cds.numUsed = SLOT_CAPACITY + 1;
        stub.releaseStatus = CFE_TBL_ERR_NO_ACCESS;
        tester.component.setup();
        ASSERT_EQ(tester.eventHistory_RecoveredTableInvalid->size(), 1U);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(0).call, TblPrmDb_TableCall::SETUP_RELEASE_ADDRESS);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(0).status, CFE_TBL_ERR_NO_ACCESS);
        tester.expectState(TblPrmDb_TableState::EMPTY);
    }
    // The address is lost after the recovered contents are loaded again, then obtained by a later tick
    {
        TblPrmDbTester tester;
        CfeTblStub::State& stub = CfeTblStub::state();
        stub.registerStatus = CFE_TBL_INFO_RECOVERED_TBL;
        stub.cds = CfeTblStub::emptyImage();
        putSlot(stub.cds, 0, ID_A, 0x55, 3);
        stub.getAddressFailCall = 2;
        tester.component.setup();
        ASSERT_EQ(stub.reloadCount, 1U);
        ASSERT_EQ(tester.eventHistory_TableServiceError->size(), 1U);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(0).call, TblPrmDb_TableCall::SETUP_GET_ADDRESS);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(0).status, CFE_TBL_ERR_NO_ACCESS);
        // The table was recovered, so the load is announced; no table is served
        ASSERT_EQ(tester.eventHistory_TableLoaded->size(), 1U);
        ASSERT_EQ(tester.eventHistory_TableLoaded->at(0).source, TblPrmDb_TableSource::RECOVERED);
        tester.expectState(TblPrmDb_TableState::NOT_LOADED);
        Fw::ParamBuffer val;
        ASSERT_EQ(tester.get(ID_A, val), Fw::ParamValid::INVALID);
        tester.tick();
        tester.expectState(TblPrmDb_TableState::RECOVERED);
        tester.expectValue(ID_A, 0x55, 3);
    }
    // Recovered contents that cannot be loaded again are still served
    {
        TblPrmDbTester tester;
        CfeTblStub::State& stub = CfeTblStub::state();
        stub.registerStatus = CFE_TBL_INFO_RECOVERED_TBL;
        stub.cds = CfeTblStub::emptyImage();
        putSlot(stub.cds, 0, ID_A, 0x55, 3);
        stub.reloadStatus = CFE_TBL_ERR_NO_ACCESS;
        tester.component.setup();
        ASSERT_EQ(tester.eventHistory_TableServiceError->size(), 1U);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(0).call, TblPrmDb_TableCall::RELOAD_RECOVERED);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(0).status, CFE_TBL_ERR_NO_ACCESS);
        ASSERT_EQ(stub.releaseCount, 0U);
        ASSERT_FALSE(stub.sizeRecorded);
        ASSERT_EQ(tester.eventHistory_TableLoaded->at(0).source, TblPrmDb_TableSource::RECOVERED);
        tester.expectState(TblPrmDb_TableState::RECOVERED);
        tester.expectValue(ID_A, 0x55, 3);
    }
    // Release of recovered contents after their load
    {
        TblPrmDbTester tester;
        CfeTblStub::State& stub = CfeTblStub::state();
        stub.registerStatus = CFE_TBL_INFO_RECOVERED_TBL;
        stub.cds = CfeTblStub::emptyImage();
        putSlot(stub.cds, 0, ID_A, 0x55, 3);
        stub.releaseStatus = CFE_TBL_ERR_NO_ACCESS;
        tester.component.setup();
        ASSERT_EQ(tester.eventHistory_TableServiceError->size(), 1U);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(0).call, TblPrmDb_TableCall::SETUP_RELEASE_ADDRESS);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(0).status, CFE_TBL_ERR_NO_ACCESS);
        tester.expectState(TblPrmDb_TableState::RECOVERED);
        tester.expectValue(ID_A, 0x55, 3);
    }
    // Recovered contents whose address cannot be obtained are not served
    {
        TblPrmDbTester tester;
        CfeTblStub::State& stub = CfeTblStub::state();
        stub.registerStatus = CFE_TBL_INFO_RECOVERED_TBL;
        stub.cds = CfeTblStub::emptyImage();
        stub.getAddressStatus = CFE_TBL_ERR_NO_ACCESS;
        tester.component.setup();
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(0).call, TblPrmDb_TableCall::SETUP_GET_ADDRESS);
        ASSERT_EQ(stub.loadFileCount, 1U);
        ASSERT_EQ(tester.eventHistory_TableLoaded->at(0).source, TblPrmDb_TableSource::EMPTY);
        tester.expectState(TblPrmDb_TableState::NOT_LOADED);
    }
    CfeTblStub::reset();
}

void TblPrmDbTester::testModifiedError() {
    this->setupEmpty();
    CfeTblStub::State& stub = CfeTblStub::state();
    stub.modifiedStatus = CFE_TBL_ERR_NO_ACCESS;
    this->set(ID_A, 0x11, 4);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableServiceError_SIZE(1);
    ASSERT_EVENTS_TableServiceError(0, TblPrmDb_TableCall::MODIFIED, CFE_TBL_ERR_NO_ACCESS);
    // Stored and served, but not in the Critical Data Store copy
    this->expectValue(ID_A, 0x11, 4);
    ASSERT_EQ(stub.cds.numUsed, 0U);
    // Each failing call is reported: errors outside ticks are not throttled
    this->set(ID_A, 0x12, 4);
    ASSERT_EVENTS_TableServiceError_SIZE(2);
}

void TblPrmDbTester::testShortFileFallsBack() {
    const CFE_Status_t warnings[2] = {CFE_TBL_WARN_SHORT_FILE, CFE_TBL_WARN_PARTIAL_LOAD};
    for (const CFE_Status_t warning : warnings) {
        TblPrmDbTester tester;
        CfeTblStub::State& stub = CfeTblStub::state();
        stub.loadFileStatus = warning;
        stub.file = CfeTblStub::emptyImage();
        putSlot(stub.file, 0, ID_A, 0x44, 6);
        tester.component.setup();
        ASSERT_EQ(tester.eventHistory_TableServiceError->size(), 1U);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(0).call, TblPrmDb_TableCall::LOAD);
        ASSERT_EQ(tester.eventHistory_TableServiceError->at(0).status, warning);
        ASSERT_EQ(stub.loadAddressCount, 1U);
        ASSERT_EQ(tester.eventHistory_TableLoaded->at(0).source, TblPrmDb_TableSource::EMPTY);
        tester.expectState(TblPrmDb_TableState::EMPTY);
        // The partly loaded file contents are not served
        Fw::ParamBuffer val;
        ASSERT_EQ(tester.get(ID_A, val), Fw::ParamValid::INVALID);
    }
    CfeTblStub::reset();
}

void TblPrmDbTester::testEmptyTableFallback() {
    CfeTblStub::State& stub = CfeTblStub::state();
    stub.loadFileStatus = CFE_TBL_ERR_ACCESS;
    this->component.setup();
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_TableServiceError_SIZE(1);
    ASSERT_EVENTS_TableServiceError(0, TblPrmDb_TableCall::LOAD, CFE_TBL_ERR_ACCESS);
    ASSERT_EVENTS_TableLoaded_SIZE(1);
    ASSERT_EVENTS_TableLoaded(0, TblPrmDb_TableSource::EMPTY);
    this->expectState(TblPrmDb_TableState::EMPTY);
    // The loaded image is the empty table of this build
    const TblPrmDbTable expected = CfeTblStub::emptyImage();
    ASSERT_EQ(std::memcmp(&expected, &stub.active(), sizeof expected), 0);
    ASSERT_EQ(TblPrmDb::validateTable(&stub.active()), CFE_SUCCESS);
    // It accepts sets
    this->set(ID_A, 0x11, 4);
    this->expectValue(ID_A, 0x11, 4);
    // A file image that fails validation also falls back
    TblPrmDbTester other;
    CfeTblStub::State& otherStub = CfeTblStub::state();
    otherStub.loadFileStatus = CFE_SUCCESS;
    otherStub.file = CfeTblStub::emptyImage();
    otherStub.file.idSize = 2;
    other.component.setup();
    ASSERT_EQ(other.eventHistory_TableServiceError->at(0).status, CFE_STATUS_VALIDATION_FAILURE);
    other.expectState(TblPrmDb_TableState::EMPTY);
    CfeTblStub::reset();
}

void TblPrmDbTester::testTickErrorThrottle() {
    this->setupEmpty();
    CfeTblStub::State& stub = CfeTblStub::state();
    // Three identical errors: one event
    stub.getStatusStatus = CFE_TBL_ERR_NO_ACCESS;
    for (U32 i = 0; i < 3; i++) {
        this->tick();
    }
    ASSERT_EVENTS_TableServiceError_SIZE(1);
    ASSERT_EVENTS_TableServiceError(0, TblPrmDb_TableCall::GET_STATUS, CFE_TBL_ERR_NO_ACCESS);
    // A different error: a new event
    stub.getStatusStatus = CFE_TBL_ERR_INVALID_HANDLE;
    this->tick();
    this->tick();
    ASSERT_EVENTS_TableServiceError_SIZE(2);
    ASSERT_EVENTS_TableServiceError(1, TblPrmDb_TableCall::GET_STATUS, CFE_TBL_ERR_INVALID_HANDLE);
    // The error ends, then recurs: a new event
    stub.getStatusStatus = CFE_SUCCESS;
    this->tick();
    ASSERT_EVENTS_TableServiceError_SIZE(2);
    stub.getStatusStatus = CFE_TBL_ERR_INVALID_HANDLE;
    this->tick();
    ASSERT_EVENTS_TableServiceError_SIZE(3);
    stub.getStatusStatus = CFE_SUCCESS;

    // Each tick call is throttled separately: validate
    stub.validateStatus = CFE_TBL_ERR_NO_ACCESS;
    stub.validationPending = true;
    this->tick();
    this->tick();
    ASSERT_EVENTS_TableServiceError_SIZE(4);
    ASSERT_EVENTS_TableServiceError(3, TblPrmDb_TableCall::VALIDATE, CFE_TBL_ERR_NO_ACCESS);
    stub.validateStatus = CFE_SUCCESS;
    stub.validationPending = false;

    // Release, update and get-address errors in one tick: one event each, once
    stub.staged = CfeTblStub::emptyImage();
    stub.updatePending = true;
    stub.releaseStatus = CFE_TBL_ERR_NO_ACCESS;
    stub.updateStatus = CFE_TBL_ERR_NO_ACCESS;
    stub.getAddressStatus = CFE_TBL_ERR_NO_ACCESS;
    this->tick();
    ASSERT_EVENTS_TableServiceError_SIZE(7);
    ASSERT_EVENTS_TableServiceError(4, TblPrmDb_TableCall::RELEASE_ADDRESS, CFE_TBL_ERR_NO_ACCESS);
    ASSERT_EVENTS_TableServiceError(5, TblPrmDb_TableCall::UPDATE, CFE_TBL_ERR_NO_ACCESS);
    ASSERT_EVENTS_TableServiceError(6, TblPrmDb_TableCall::TICK_GET_ADDRESS, CFE_TBL_ERR_NO_ACCESS);
    this->expectState(TblPrmDb_TableState::NOT_LOADED);
    this->tick();
    ASSERT_EVENTS_TableServiceError_SIZE(7);
    // One more than the events here: setup reported the absent table file
    ASSERT_TLM_TableServiceErrorCount(6, 8);
    // Information statuses of the update are not errors
    stub.releaseStatus = CFE_SUCCESS;
    stub.getAddressStatus = CFE_TBL_INFO_UPDATED;
    stub.updateStatus = CFE_TBL_INFO_TABLE_LOCKED;
    this->tick();
    stub.updateStatus = CFE_TBL_INFO_NO_UPDATE_PENDING;
    this->tick();
    ASSERT_EVENTS_TableServiceError_SIZE(7);
    ASSERT_EVENTS_TableUpdated_SIZE(0);
    this->expectState(TblPrmDb_TableState::EMPTY);
}

void TblPrmDbTester::testNotCritical() {
    CfeTblStub::state().registerStatus = CFE_TBL_WARN_NOT_CRITICAL;
    this->component.setup();
    ASSERT_EVENTS_TableNotCritical_SIZE(1);
    ASSERT_EVENTS_TableLoaded_SIZE(1);
    this->expectState(TblPrmDb_TableState::EMPTY);
    this->set(ID_A, 0x11, 4);
    this->expectValue(ID_A, 0x11, 4);
}

void TblPrmDbTester::testConcurrentGetSet() {
    this->setupEmpty();
    this->set(ID_A, 1, SLOT_VALUE_SIZE);
    std::atomic<bool> stop(false);
    std::atomic<U32> torn(0);
    std::atomic<U32> invalid(0);
    std::atomic<U32> gets(0);
    // A value is whole when it has the full size and every byte is equal
    auto getter = [this, &stop, &torn, &invalid, &gets]() {
        while (!stop.load()) {
            Fw::ParamBuffer val;
            if (this->invoke_to_getPrm(0, ID_A, val) != Fw::ParamValid::VALID) {
                invalid++;
                continue;
            }
            bool whole = (val.getSize() == SLOT_VALUE_SIZE);
            for (FwSizeType i = 1; whole && (i < SLOT_VALUE_SIZE); i++) {
                whole = (val.getBuffAddr()[i] == val.getBuffAddr()[0]);
            }
            if (!whole) {
                torn++;
            }
            gets++;
        }
    };
    std::thread first(getter);
    std::thread second(getter);
    CfeTblStub::State& stub = CfeTblStub::state();
    for (U32 i = 0; i < 20000; i++) {
        const U8 fill = static_cast<U8>(i % 251);
        if ((i % 100) == 99) {
            // Activation of a table holding the parameter with another value
            TblPrmDbTable image = CfeTblStub::emptyImage();
            putSlot(image, 0, ID_A, fill, SLOT_VALUE_SIZE);
            this->stageActivation(image);
            this->tick();
            // Keep the event and telemetry histories within their capacity
            this->clearHistory();
        } else {
            this->set(ID_A, fill, SLOT_VALUE_SIZE);
        }
    }
    stop.store(true);
    first.join();
    second.join();
    ASSERT_EQ(torn.load(), 0U);
    ASSERT_EQ(invalid.load(), 0U);
    ASSERT_GT(gets.load(), 0U);
    ASSERT_FALSE(stub.updateWithAddressHeld);
    ASSERT_EQ(stub.updateCount, 200U);
}

void TblPrmDbTester::testEventCounters() {
    // TableNotLoaded, before a table is loaded
    this->set(ID_A, 0x11, 4);
    this->set(ID_A, 0x11, 4);
    ASSERT_TLM_TableNotLoadedCount_SIZE(2);
    ASSERT_TLM_TableNotLoadedCount(0, 1);
    ASSERT_TLM_TableNotLoadedCount(1, 2);
    ASSERT_TLM_SIZE(2);
    this->setupEmpty();
    CfeTblStub::State& stub = CfeTblStub::state();
    // ValueTooLarge
    this->set(ID_A, 0x11, SLOT_VALUE_SIZE + 1);
    this->set(ID_A, 0x11, SLOT_VALUE_SIZE + 2);
    ASSERT_TLM_ValueTooLargeCount_SIZE(2);
    ASSERT_TLM_ValueTooLargeCount(1, 2);
    ASSERT_TLM_SIZE(2);
    // TableFull
    for (U32 i = 0; i < SLOT_CAPACITY + 2; i++) {
        this->set(ID_A + i, 0x11, 1);
    }
    ASSERT_TLM_TableFullCount_SIZE(2);
    ASSERT_TLM_TableFullCount(1, 2);
    ASSERT_TLM_SIZE(4);
    // TableServiceError: continues from the one of the failed file load in setup
    stub.modifiedStatus = CFE_TBL_ERR_NO_ACCESS;
    this->set(ID_A, 0x11, 1);
    this->set(ID_A, 0x11, 1);
    ASSERT_TLM_TableServiceErrorCount_SIZE(2);
    ASSERT_TLM_TableServiceErrorCount(0, 2);
    ASSERT_TLM_TableServiceErrorCount(1, 3);
    ASSERT_TLM_SIZE(6);
    // TableUpdated
    this->stageActivation(CfeTblStub::emptyImage());
    this->tick();
    this->stageActivation(CfeTblStub::emptyImage());
    this->tick();
    ASSERT_TLM_TableUpdatedCount_SIZE(2);
    ASSERT_TLM_TableUpdatedCount(1, 2);
    // Each counter channel is one per event of its kind
    ASSERT_EVENTS_ValueTooLarge_SIZE(2);
    ASSERT_EVENTS_TableFull_SIZE(2);
    ASSERT_EVENTS_TableServiceError_SIZE(2);
    ASSERT_EVENTS_TableUpdated_SIZE(2);
    // A counter stops at its maximum
    this->component.m_tableFullCount = 0xFFFFFFFE;
    this->stageActivation(CfeTblStub::emptyImage());
    this->tick();
    for (U32 i = 0; i < SLOT_CAPACITY + 2; i++) {
        this->set(ID_A + i, 0x11, 1);
    }
    // The channel updates on change, so the second event at the maximum writes
    // nothing
    ASSERT_EVENTS_TableFull_SIZE(4);
    ASSERT_TLM_TableFullCount_SIZE(3);
    ASSERT_TLM_TableFullCount(2, 0xFFFFFFFF);
    ASSERT_EQ(this->component.m_tableFullCount, 0xFFFFFFFFU);
}

void TblPrmDbTester::testPing() {
    this->invoke_to_pingIn(0, 0xCAFE1234);
    ASSERT_EQ(this->component.doDispatch(), Fw::QueuedComponentBase::MSG_DISPATCH_OK);
    this->invoke_to_pingIn(0, 7);
    ASSERT_EQ(this->component.doDispatch(), Fw::QueuedComponentBase::MSG_DISPATCH_OK);
    ASSERT_from_pingOut_SIZE(2);
    ASSERT_from_pingOut(0, 0xCAFE1234);
    ASSERT_from_pingOut(1, 7);
}

void TblPrmDbTester::testStateTransitions() {
    CfeTblStub::State& stub = CfeTblStub::state();
    this->component.setup();
    ASSERT_TLM_TableState_SIZE(1);
    ASSERT_TLM_TableState(0, TblPrmDb_TableState::EMPTY);
    // No change: not written again
    this->tick();
    this->set(ID_A, 0x11, 4);
    this->tick();
    ASSERT_TLM_TableState_SIZE(1);
    // Activation
    this->stageActivation(CfeTblStub::emptyImage());
    this->tick();
    ASSERT_TLM_TableState_SIZE(2);
    ASSERT_TLM_TableState(1, TblPrmDb_TableState::FROM_GROUND);
    // The address is lost on an activation, then obtained by a later tick
    this->stageActivation(CfeTblStub::emptyImage());
    stub.getAddressStatus = CFE_TBL_ERR_NO_ACCESS;
    this->tick();
    ASSERT_TLM_TableState_SIZE(3);
    ASSERT_TLM_TableState(2, TblPrmDb_TableState::NOT_LOADED);
    Fw::ParamBuffer val;
    ASSERT_EQ(this->get(ID_A, val), Fw::ParamValid::INVALID);
    this->tick();
    ASSERT_TLM_TableState_SIZE(3);
    stub.getAddressStatus = CFE_SUCCESS;
    this->tick();
    ASSERT_TLM_TableState_SIZE(4);
    ASSERT_TLM_TableState(3, TblPrmDb_TableState::FROM_GROUND);
}

void TblPrmDbTester::testActivationFailureKeepsTable() {
    this->setupEmpty();
    this->set(ID_A, 0x11, 4);
    CfeTblStub::State& stub = CfeTblStub::state();
    TblPrmDbTable image = CfeTblStub::emptyImage();
    putSlot(image, 0, ID_A, 0x99, 4);
    this->stageActivation(image);
    stub.updateStatus = CFE_TBL_ERR_NO_ACCESS;
    this->tick();
    this->tick();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableServiceError(0, TblPrmDb_TableCall::UPDATE, CFE_TBL_ERR_NO_ACCESS);
    ASSERT_EVENTS_TableUpdated_SIZE(0);
    ASSERT_TLM_TableState_SIZE(0);
    ASSERT_EQ(stub.addressHeld, 1U);
    // The served address is the active buffer, not the one a load or update left
    ASSERT_EQ(this->component.m_table, &stub.active());
    this->expectValue(ID_A, 0x11, 4);
    // The activation succeeds on a later tick
    stub.updateStatus = CFE_SUCCESS;
    this->tick();
    ASSERT_EVENTS_TableUpdated_SIZE(1);
    this->expectValue(ID_A, 0x99, 4);
}

void TblPrmDbTester::testTickAddressLost() {
    this->setupEmpty();
    this->set(ID_A, 0x11, 4);
    this->clearHistory();
    CfeTblStub::State& stub = CfeTblStub::state();
    TblPrmDbTable image = CfeTblStub::emptyImage();
    putSlot(image, 0, ID_A, 0x22, 4);
    this->stageActivation(image);
    stub.getAddressStatus = CFE_TBL_ERR_NO_ACCESS;
    this->tick();
    ASSERT_EVENTS_TableServiceError_SIZE(1);
    ASSERT_EVENTS_TableServiceError(0, TblPrmDb_TableCall::TICK_GET_ADDRESS, CFE_TBL_ERR_NO_ACCESS);
    this->expectState(TblPrmDb_TableState::NOT_LOADED);
    Fw::ParamBuffer val;
    ASSERT_EQ(this->get(ID_A, val), Fw::ParamValid::INVALID);
    ASSERT_EQ(val.getBuffAddr()[0], MARKER);
    const U32 modifiedCount = stub.modifiedCount;
    this->set(ID_B, 0x33, 4);
    ASSERT_EVENTS_TableNotLoaded_SIZE(1);
    ASSERT_EVENTS_TableNotLoaded(0, ID_B);
    ASSERT_EQ(stub.modifiedCount, modifiedCount);
    ASSERT_EQ(stub.active().numUsed, 1U);
    // The next tick obtains the address: the activated table is served
    stub.getAddressStatus = CFE_SUCCESS;
    this->tick();
    this->expectState(TblPrmDb_TableState::FROM_GROUND);
    this->expectValue(ID_A, 0x22, 4);
    this->set(ID_B, 0x33, 4);
    ASSERT_EVENTS_TableNotLoaded_SIZE(1);
    this->expectValue(ID_B, 0x33, 4);
}

void TblPrmDbTester::testSetupBothLoadsFail() {
    CfeTblStub::State& stub = CfeTblStub::state();
    stub.loadAddressStatus = CFE_TBL_ERR_NO_ACCESS;
    this->component.setup();
    ASSERT_EVENTS_TableLoaded_SIZE(0);
    ASSERT_TLM_TableState_SIZE(1);
    this->expectState(TblPrmDb_TableState::NOT_LOADED);
    // Ticks do not obtain an address while no valid table exists
    this->tick();
    this->tick();
    ASSERT_EQ(stub.getAddressCount, 0U);
    ASSERT_TLM_TableState_SIZE(1);
    Fw::ParamBuffer val;
    ASSERT_EQ(this->get(ID_A, val), Fw::ParamValid::INVALID);
    this->set(ID_A, 0x11, 4);
    ASSERT_EVENTS_TableNotLoaded_SIZE(1);
    // A ground activation is served
    TblPrmDbTable image = CfeTblStub::emptyImage();
    putSlot(image, 0, ID_A, 0x22, 4);
    this->stageActivation(image);
    this->tick();
    ASSERT_EQ(stub.releaseCount, 0U);
    ASSERT_EVENTS_TableUpdated_SIZE(1);
    this->expectState(TblPrmDb_TableState::FROM_GROUND);
    this->expectValue(ID_A, 0x22, 4);
    ASSERT_EVENTS_TableLoaded_SIZE(0);
}

void TblPrmDbTester::testGetCorruptCounts() {
    this->setupEmpty();
    this->set(ID_A, 0x11, 4);
    this->set(ID_B, 0x22, 4);
    CfeTblStub::State& stub = CfeTblStub::state();
    Fw::ParamBuffer val;
    // A slot size above the slot value size: the slot is absent data
    stub.active().slots[0].size = SLOT_VALUE_SIZE + 1;
    ASSERT_EQ(this->get(ID_A, val), Fw::ParamValid::INVALID);
    ASSERT_EQ(val.getSize(), 1U);
    ASSERT_EQ(val.getBuffAddr()[0], MARKER);
    this->expectValue(ID_B, 0x22, 4);
    // A set repairs the slot
    this->set(ID_A, 0x12, 4);
    this->expectValue(ID_A, 0x12, 4);
    // A used count above the capacity: gets and sets stop at the capacity
    stub.active().numUsed = 0xFFFFFFFF;
    this->expectValue(ID_B, 0x22, 4);
    ASSERT_EQ(this->get(ID_ABSENT, val), Fw::ParamValid::INVALID);
    this->set(ID_ABSENT, 0x33, 4);
    ASSERT_EVENTS_TableFull_SIZE(1);
    ASSERT_EQ(stub.active().numUsed, 0xFFFFFFFFU);
    this->set(ID_B, 0x23, 4);
    this->expectValue(ID_B, 0x23, 4);
}

void TblPrmDbTester::testUpdateInfoStatuses() {
    this->setupEmpty();
    this->set(ID_A, 0x11, 4);
    CfeTblStub::State& stub = CfeTblStub::state();
    const CFE_Status_t statuses[2] = {CFE_TBL_INFO_NO_UPDATE_PENDING, CFE_TBL_INFO_TABLE_LOCKED};
    for (const CFE_Status_t status : statuses) {
        TblPrmDbTable image = CfeTblStub::emptyImage();
        putSlot(image, 0, ID_A, 0x99, 4);
        this->stageActivation(image);
        stub.updateStatus = status;
        this->tick();
        ASSERT_EVENTS_SIZE(0);
        ASSERT_TLM_SIZE(0);
        ASSERT_EQ(stub.addressHeld, 1U);
        // The served address is the active buffer, not the one a load or update left
        ASSERT_EQ(this->component.m_table, &stub.active());
        this->expectValue(ID_A, 0x11, 4);
    }
    // CFE_TBL_INFO_UPDATED from the address call is not an error either
    stub.updateStatus = CFE_SUCCESS;
    stub.getAddressStatus = CFE_TBL_INFO_UPDATED;
    this->tick();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableUpdated_SIZE(1);
    this->expectValue(ID_A, 0x99, 4);
}

void TblPrmDbTester::testSaveFileWritesTableFile() {
    this->setupEmpty();
    this->set(ID_A, 0x11, 4);
    this->set(ID_B, 0x22, SLOT_VALUE_SIZE);
    CfeTblStub::Files& files = CfeTblStub::files();
    CfeTblStub::State& stub = CfeTblStub::state();
    // Sets and ticks write no file
    this->tick();
    ASSERT_EQ(files.openCount, 0U);
    ASSERT_TRUE(files.contents.empty());
    this->clearHistory();
    const TblPrmDbTable before = stub.active();
    const U32 modifiedCount = stub.modifiedCount;

    this->saveFile(Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableFileSaved_SIZE(1);
    ASSERT_EVENTS_TableFileSaved(0, sizeof(TblPrmDbTable));
    ASSERT_TLM_SIZE(0);
    // Only the table file is left, and it is the cFE table file of the table
    ASSERT_EQ(files.contents.size(), 1U);
    ASSERT_EQ(files.contents.count(TABLE_FILE), 1U);
    const std::vector<U8> expected = expectedTableFile();
    ASSERT_EQ(expected.size(), FILE_HEADER_SIZE + TABLE_HEADER_SIZE + sizeof(TblPrmDbTable));
    const std::vector<U8>& file = files.contents.at(TABLE_FILE);
    ASSERT_EQ(file.size(), expected.size());
    for (size_t i = 0; i < expected.size(); i++) {
        ASSERT_EQ(file[i], expected[i]) << "byte " << i;
    }
    ASSERT_EQ(files.openCount, 1U);
    ASSERT_EQ(files.closeCount, 1U);
    ASSERT_EQ(files.removeCount, 0U);
    // The save changes neither the table nor its Critical Data Store copy
    ASSERT_EQ(std::memcmp(&stub.active(), &before, sizeof before), 0);
    ASSERT_EQ(stub.modifiedCount, modifiedCount);
    this->expectValue(ID_A, 0x11, 4);
}

void TblPrmDbTester::testSaveFileReplacesPrevious() {
    this->setupEmpty();
    this->set(ID_A, 0x11, 4);
    CfeTblStub::Files& files = CfeTblStub::files();
    this->saveFile(Fw::CmdResponse::OK);
    const std::vector<U8> first = files.contents.at(TABLE_FILE);

    // The table is written to the temporary file: a write that fails there
    // leaves the first table file
    this->set(ID_A, 0x44, 4);
    this->clearHistory();
    files.writeFailCall = files.writeCount + 3;
    files.writeFailStatus = 100;
    this->saveFile(Fw::CmdResponse::EXECUTION_ERROR);
    this->expectSaveFailed(TblPrmDb_SaveStage::TABLE_DATA, 100, first);
    ASSERT_EQ(files.removeCount, 1U);

    // The next save replaces the table file with the changed table
    this->clearHistory();
    this->saveFile(Fw::CmdResponse::OK);
    ASSERT_EVENTS_TableFileSaved_SIZE(1);
    ASSERT_EQ(files.contents.size(), 1U);
    ASSERT_NE(files.contents.at(TABLE_FILE), first);
    ASSERT_EQ(files.contents.at(TABLE_FILE), expectedTableFile());
}

void TblPrmDbTester::testSaveFileFailures() {
    // No table loaded: no file call is made
    {
        TblPrmDbTester tester;
        CfeTblStub::state().loadAddressStatus = CFE_TBL_ERR_NO_ACCESS;
        tester.component.setup();
        tester.clearHistory();
        tester.saveFile(Fw::CmdResponse::EXECUTION_ERROR);
        ASSERT_EQ(tester.eventsSize, 1U);
        ASSERT_EQ(tester.eventHistory_TableFileSaveFailed->size(), 1U);
        ASSERT_EQ(tester.eventHistory_TableFileSaveFailed->at(0).stage, TblPrmDb_SaveStage::NO_TABLE);
        ASSERT_EQ(tester.eventHistory_TableFileSaveFailed->at(0).status, 0);
        ASSERT_EQ(CfeTblStub::files().openCount, 0U);
        ASSERT_TRUE(CfeTblStub::files().contents.empty());
    }

    struct Failure {
        TblPrmDb_SaveStage::T stage;             //!< Step expected in the event
        I32 status;                              //!< Status expected in the event
        void (*force)(CfeTblStub::Files&, I32);  //!< Makes the step return the status
        bool opens;                              //!< The temporary file is opened
    };
    const I32 shortHeader = static_cast<I32>(TABLE_HEADER_SIZE) - 1;
    const I32 shortTable = static_cast<I32>(sizeof(TblPrmDbTable)) - 1;
    const Failure failures[] = {
        {TblPrmDb_SaveStage::APP_NAME, CFE_ES_ERR_RESOURCEID_NOT_VALID,
         [](CfeTblStub::Files& f, I32 status) { f.getAppIdStatus = status; }, false},
        {TblPrmDb_SaveStage::APP_NAME, CFE_ES_ERR_RESOURCEID_NOT_VALID,
         [](CfeTblStub::Files& f, I32 status) { f.getAppNameStatus = status; }, false},
        {TblPrmDb_SaveStage::OPEN, OS_ERROR, [](CfeTblStub::Files& f, I32 status) { f.openStatus = status; }, false},
        {TblPrmDb_SaveStage::FILE_HEADER, CFE_TBL_ERR_ACCESS,
         [](CfeTblStub::Files& f, I32 status) { f.writeHeaderStatus = status; }, true},
        // A short write of the cFE file header
        {TblPrmDb_SaveStage::FILE_HEADER, 10,
         [](CfeTblStub::Files& f, I32 status) {
             f.writeFailCall = f.writeCount + 1;
             f.writeFailStatus = status;
         },
         true},
        {TblPrmDb_SaveStage::TABLE_HEADER, OS_ERROR,
         [](CfeTblStub::Files& f, I32 status) {
             f.writeFailCall = f.writeCount + 2;
             f.writeFailStatus = status;
         },
         true},
        {TblPrmDb_SaveStage::TABLE_HEADER, shortHeader,
         [](CfeTblStub::Files& f, I32 status) {
             f.writeFailCall = f.writeCount + 2;
             f.writeFailStatus = status;
         },
         true},
        {TblPrmDb_SaveStage::TABLE_DATA, OS_ERROR,
         [](CfeTblStub::Files& f, I32 status) {
             f.writeFailCall = f.writeCount + 3;
             f.writeFailStatus = status;
         },
         true},
        {TblPrmDb_SaveStage::TABLE_DATA, shortTable,
         [](CfeTblStub::Files& f, I32 status) {
             f.writeFailCall = f.writeCount + 3;
             f.writeFailStatus = status;
         },
         true},
        {TblPrmDb_SaveStage::CLOSE, OS_ERROR, [](CfeTblStub::Files& f, I32 status) { f.closeStatus = status; }, true},
        {TblPrmDb_SaveStage::RENAME, OS_ERROR, [](CfeTblStub::Files& f, I32 status) { f.renameStatus = status; }, true},
    };
    for (const Failure& failure : failures) {
        TblPrmDbTester tester;
        tester.setupEmpty();
        tester.set(ID_A, 0x11, 4);
        tester.saveFile(Fw::CmdResponse::OK);
        CfeTblStub::Files& files = CfeTblStub::files();
        const std::vector<U8> previous = files.contents.at(TABLE_FILE);
        tester.set(ID_A, 0x55, 4);
        tester.clearHistory();

        failure.force(files, failure.status);
        tester.saveFile(Fw::CmdResponse::EXECUTION_ERROR);
        tester.expectSaveFailed(failure.stage, failure.status, previous);
        ASSERT_EQ(files.openCount, failure.opens ? 2U : 1U) << "stage " << failure.stage;
        // The table is still served
        tester.expectValue(ID_A, 0x55, 4);
    }
}

}  // namespace FPrimeCfs
