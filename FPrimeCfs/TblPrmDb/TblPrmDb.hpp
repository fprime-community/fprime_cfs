// ======================================================================
// \title  TblPrmDb.hpp
// \brief  hpp file for TblPrmDb component implementation class
// ======================================================================

#ifndef FPrimeCfs_TblPrmDb_HPP
#define FPrimeCfs_TblPrmDb_HPP

#include "FPrimeCfs/TblPrmDb/TblPrmDbComponentAc.hpp"
#include "FPrimeCfs/TblPrmDb/TblPrmDbTable.hpp"

// Some cFE versions (e.g. draco) use compound literals in inline functions,
// which is a GCC extension when compiled as C++
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
extern "C" {
#include "cfe.h"  // for the CFE_TBL_* calls, types and status codes
}
#pragma GCC diagnostic pop

namespace FPrimeCfs {

class TblPrmDb final : public TblPrmDbComponentBase {
    friend class TblPrmDbTester;

  public:
    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct TblPrmDb object
    explicit TblPrmDb(const char* const compName  //!< The component name
    );

    //! Destroy TblPrmDb object
    ~TblPrmDb();

    TblPrmDb(const TblPrmDb&) = delete;
    TblPrmDb& operator=(const TblPrmDb&) = delete;

    //! Register the parameter table with cFE Table Services and load it
    //!
    //! Call once, from a task of the cFS application, after the ports are
    //! connected and before the component's task and any getPrm caller start.
    void setup();

    //! Table Services validation function: check a table image against the
    //! validation rules
    //!
    //! \return 0 for a valid image; -1, -2, -3 or -4 for the first violated
    //!         rule V0, V1, V2 or V3
    static int32 validateTable(void* tablePtr  //!< The table image
    );

  private:
    // ----------------------------------------------------------------------
    // Constants and types
    // ----------------------------------------------------------------------

    //! Table Services calls made on a schedule tick, in call order
    enum TickCall : U8 { TICK_GET_STATUS, TICK_VALIDATE, TICK_RELEASE, TICK_UPDATE, TICK_GET_ADDRESS, TICK_CALL_COUNT };

    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for getPrm
    Fw::ParamValid getPrm_handler(FwIndexType portNum,  //!< The port number
                                  FwPrmIdType id,       //!< Parameter ID
                                  Fw::ParamBuffer& val  //!< Buffer for the serialized value; unmodified if not found
                                  ) override;

    //! Handler implementation for pingIn
    void pingIn_handler(FwIndexType portNum,  //!< The port number
                        U32 key               //!< Value to return to pinger
                        ) override;

    //! Handler implementation for run
    void run_handler(FwIndexType portNum,  //!< The port number
                     U32 context           //!< The call order
                     ) override;

    //! Handler implementation for setPrm
    void setPrm_handler(FwIndexType portNum,  //!< The port number
                        FwPrmIdType id,       //!< Parameter ID
                        Fw::ParamBuffer& val  //!< Buffer containing the serialized value
                        ) override;

    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------

    //! Handler implementation for command PRM_SAVE_FILE
    void PRM_SAVE_FILE_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                  U32 cmdSeq            //!< The command sequence number
                                  ) override;

    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! Write the active table as a cFE table file to the temporary file and
    //! rename it to the table file
    //! \return true when the table file was replaced
    bool saveTableFile(TblPrmDb_SaveStage& stage,  //!< The step that failed, when one did
                       I32& status                 //!< The status that step returned
    );

    //! Write the cFE file header, the table header and the active table to an
    //! open file
    //! \return true when all three were written
    bool writeTableFile(osal_id_t file,             //!< The open file
                        const char* tableName,      //!< Name of the table: application, '.', table
                        TblPrmDb_SaveStage& stage,  //!< The step that failed, when one did
                        I32& status                 //!< The status that step returned
    );

    //! Find the first validation rule a table image violates
    //! \return true when a rule is violated
    static bool findViolation(const TblPrmDbTable& table,  //!< The table image
                              TblPrmDb_TableRule& rule     //!< The first violated rule, when one is
    );

    //! Find the used slot holding a parameter ID in the active table
    //! \return the slot index, or SLOT_CAPACITY when the ID is in no used slot
    U32 findSlot(FwPrmIdType id  //!< Parameter ID
    ) const;

    //! Load the table file, or the empty table when the file does not load
    void loadTable();

    //! Obtain the recovered contents and serve them when they pass the rules
    //! \return true when the recovered contents are served
    bool serveRecovered();

    //! Load the recovered contents held in m_table as a new table image, so
    //! that Table Services can dump them
    void reloadRecovered();

    //! Obtain the address of the active table
    //! \return the Table Services status
    CFE_Status_t obtainAddress();

    //! Count and emit TableServiceError
    void reportError(TblPrmDb_TableCall call,  //!< Call that returned the error
                     CFE_Status_t status       //!< Status returned
    );

    //! Record the status of a tick call, reporting it when it is an error
    //! that differs from the last one reported for that call
    void recordTickStatus(TickCall call,       //!< The tick call
                          CFE_Status_t status  //!< Status returned
    );

    //! Evaluate the table state and write it to the TableState channel
    void updateState();

    //! Add one to a counter that stops at its maximum
    static void increment(U32& counter  //!< The counter
    );

    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! Table Services accepted the registration
    bool m_registered = false;

    //! Handle of the registered table
    CFE_TBL_Handle_t m_handle = CFE_TBL_BAD_TABLE_HANDLE;

    //! Address of the active table; nullptr when no table is loaded
    TblPrmDbTable* m_table = nullptr;

    //! The active table passed the validation rules
    bool m_contentsValid = false;

    //! Source of the valid active table
    TblPrmDb_TableState m_source = TblPrmDb_TableState::NOT_LOADED;

    //! Last error reported for each tick call; 0 when the call last returned no
    //! error
    CFE_Status_t m_tickErrorStatus[TICK_CALL_COUNT] = {};

    //! Event counters
    U32 m_tableUpdatedCount = 0;
    U32 m_tableFullCount = 0;
    U32 m_valueTooLargeCount = 0;
    U32 m_tableNotLoadedCount = 0;
    U32 m_tableServiceErrorCount = 0;

    //! Empty table image loaded when the table file does not load
    TblPrmDbTable m_emptyTable = {};
};

}  // namespace FPrimeCfs

#endif
