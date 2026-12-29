// ======================================================================
// \title  TblPrmDbTester.hpp
// \brief  hpp file for TblPrmDb component test harness implementation class
// ======================================================================

#ifndef FPrimeCfs_TblPrmDbTester_HPP
#define FPrimeCfs_TblPrmDbTester_HPP

#include <vector>

#include "FPrimeCfs/TblPrmDb/TblPrmDb.hpp"
#include "FPrimeCfs/TblPrmDb/TblPrmDbGTestBase.hpp"
#include "stubs/CfeTblStubs.hpp"

namespace FPrimeCfs {

class TblPrmDbTester final : public TblPrmDbGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    // Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 100;

    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    // Queue depth supplied to the component instance under test
    static const FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 10;

  public:
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

    //! Construct object TblPrmDbTester
    TblPrmDbTester();

    //! Destroy object TblPrmDbTester
    ~TblPrmDbTester();

  public:
    // ----------------------------------------------------------------------
    // Tests: one per row of the SDD unit-test list
    // ----------------------------------------------------------------------

    void testGetStored();
    void testGetAbsent();
    void testSetNew();
    void testSetExisting();
    void testSetReportsModified();
    void testSetupRegistersCritical();
    void testSetupLoadsFile();
    void testSetupRecoveredValid();
    void testSetupRecoveredInvalid();
    void testValidationRules();
    void testTickNothingPending();
    void testTickValidates();
    void testTickActivates();
    void testSetTableFull();
    void testSetValueTooLarge();
    void testSetNotLoaded();
    void testGetNotLoaded();
    void testSetupErrors();
    void testModifiedError();
    void testShortFileFallsBack();
    void testEmptyTableFallback();
    void testTickErrorThrottle();
    void testNotCritical();
    void testConcurrentGetSet();
    void testEventCounters();
    void testPing();
    void testStateTransitions();
    void testActivationFailureKeepsTable();
    void testTickAddressLost();
    void testSetupBothLoadsFail();
    void testGetCorruptCounts();
    void testUpdateInfoStatuses();
    void testSaveFileWritesTableFile();
    void testSaveFileReplacesPrevious();
    void testSaveFileFailures();

  private:
    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! Connect ports
    void connectPorts();

    //! Initialize components
    void initComponents();

    //! Run setup with no table file: the component serves the empty table
    void setupEmpty();

    //! Send a set of `size` bytes, each equal to `fill`, and dispatch it
    void set(FwPrmIdType id, U8 fill, FwSizeType size);

    //! Get a parameter; the buffer starts holding one marker byte
    Fw::ParamValid get(FwPrmIdType id, Fw::ParamBuffer& val);

    //! Expect a get to return `size` bytes, each equal to `fill`
    void expectValue(FwPrmIdType id, U8 fill, FwSizeType size);

    //! Send PRM_SAVE_FILE, dispatch it and expect one response
    void saveFile(Fw::CmdResponse response);

    //! Expect one TableFileSaveFailed, the previous table file unchanged and
    //! no temporary file
    void expectSaveFailed(TblPrmDb_SaveStage stage, I32 status, const std::vector<U8>& previous);

    //! The table file a save of the active table must write
    static std::vector<U8> expectedTableFile();

    //! Send a schedule tick and dispatch it
    void tick();

    //! Put a slot in a table image
    static void putSlot(TblPrmDbTable& table, U32 index, FwPrmIdType id, U8 fill, U32 size);

    //! Stage an image as a ground load awaiting activation
    void stageActivation(const TblPrmDbTable& image);

    //! Expect the last TableState written
    void expectState(TblPrmDb_TableState state);

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! The component under test
    TblPrmDb component;
};

}  // namespace FPrimeCfs

#endif
