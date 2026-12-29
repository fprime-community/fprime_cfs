module FPrimeCfs {
    @ Parameter store backed by a cFE Table Services table. A replacement for
    @ Svc.PrmDb at its parameter and ping ports: connect getPrm, setPrm, pingIn
    @ and pingOut as for Svc.PrmDb, and connect run to a rate group. Loading,
    @ staging and the back-up copy are done with cFE Table Services ground
    @ commands. PRM_SAVE_FILE writes the table file loaded at a power-on start.
    active component TblPrmDb {
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --
#Types
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --

        @ Table Services call that returned an error
        enum TableCall : U8 {
            REGISTER            @< CFE_TBL_Register at setup
            LOAD                @< CFE_TBL_Load of the table file at setup
            LOAD_EMPTY          @< CFE_TBL_Load of an empty table at setup
            SETUP_GET_ADDRESS   @< CFE_TBL_GetAddress at setup
            SETUP_RELEASE_ADDRESS @< CFE_TBL_ReleaseAddress of recovered contents at setup
            RELOAD_RECOVERED    @< CFE_TBL_Load of the recovered contents at setup
            MODIFIED            @< CFE_TBL_Modified after a stored set
            GET_STATUS          @< CFE_TBL_GetStatus on a schedule tick
            VALIDATE            @< CFE_TBL_Validate on a schedule tick
            RELEASE_ADDRESS     @< CFE_TBL_ReleaseAddress on a schedule tick
            UPDATE              @< CFE_TBL_Update on a schedule tick
            TICK_GET_ADDRESS    @< CFE_TBL_GetAddress on a schedule tick
        }

        @ Step of PRM_SAVE_FILE that failed
        enum SaveStage : U8 {
            NO_TABLE        @< No table is loaded
            APP_NAME        @< CFE_ES_GetAppID or CFE_ES_GetAppName, for the name of the table
            OPEN            @< OS_OpenCreate of the temporary file
            FILE_HEADER     @< CFE_FS_WriteHeader of the cFE file header
            TABLE_HEADER    @< OS_write of the table header
            TABLE_DATA      @< OS_write of the table
            CLOSE           @< OS_close of the temporary file
            RENAME          @< OS_rename of the temporary file to the table file
        }

        @ State of the parameter table
        enum TableState : U8 {
            NOT_REGISTERED  @< Table Services has not accepted the registration
            NOT_LOADED      @< Registered; no table address is held
            RECOVERED       @< Serving the table recovered from the Critical Data Store
            FROM_FILE       @< Serving the table loaded from the table file
            EMPTY           @< Serving the empty table loaded because the table file did not load
            FROM_GROUND     @< Serving a table activated by a Table Services ground command
        }

        @ Source of the table loaded at setup
        enum TableSource : U8 {
            RECOVERED   @< Recovered from the Critical Data Store
            FROM_FILE   @< Loaded from the table file
            EMPTY       @< Empty table, loaded because the table file did not load
        }

        @ Table image validation rule (SDD Table 1)
        enum TableRule : U8 {
            V0_LAYOUT       @< Layout fields differ from the build configuration
            V1_USED_COUNT   @< Used-slot count exceeds the slot capacity
            V2_VALUE_SIZE   @< A used slot's value size exceeds the slot value size
            V3_DUPLICATE_ID @< A parameter ID appears in more than one used slot
        }

#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --
#General ports
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --

        @ Port to get parameter values
        guarded input port getPrm: Fw.PrmGet

        @ Port to update parameters
        async input port setPrm: Fw.PrmSet

        @ Schedule tick: performs pending Table Services validations and activations
        async input port run: Svc.Sched drop

        @ Ping input port
        async input port pingIn: Svc.Ping drop

        @ Ping output port
        output port pingOut: Svc.Ping

#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --
#Special ports
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --

        @ Event port
        event port logOut

        @ Text event port
        text event port logTextOut

        @ Telemetry port
        telemetry port tlmOut

        @ Time get port
        time get port timeCaller

        @ Command receive port
        command recv port cmdIn

        @ Command registration port
        command reg port cmdRegOut

        @ Command response port
        command resp port cmdResponseOut

#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --
#Commands
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --

        @ Write the active table to the table file as a cFE table file that
        @ Table Services loads at the next power-on start. Works around the
        @ cFE table dump, whose file Table Services rejects as a load file.
        async command PRM_SAVE_FILE \
            opcode 0x00

#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --
#Events
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --

        @ A ground-commanded table activation replaced the active table
        event TableUpdated() \
            severity activity high \
            format "Parameter table updated by Table Services"

        @ A set adding a parameter ID was discarded because every slot is used
        event TableFull(
            $id: FwPrmIdType @< Parameter ID of the discarded set
        ) \
            severity warning high \
            format "Parameter table full: set of parameter 0x{x} discarded"

        @ A set was discarded because its value does not fit a slot
        event ValueTooLarge(
            $id: FwPrmIdType @< Parameter ID of the discarded set
            valueSize: FwSizeType @< Serialized size of the value in bytes
        ) \
            severity warning high \
            format "Parameter 0x{x} value of {} bytes exceeds the slot value size: set discarded"

        @ A set was discarded because no table is loaded
        event TableNotLoaded(
            $id: FwPrmIdType @< Parameter ID of the discarded set
        ) \
            severity warning high \
            format "No parameter table loaded: set of parameter 0x{x} discarded"

        @ Setup loaded the parameter table
        event TableLoaded(
            source: TableSource @< Where the table contents came from
        ) \
            severity activity high \
            format "Parameter table loaded: source {}"

        @ Table Services returned an error status
        event TableServiceError(
            call: TableCall @< Call that returned the error
            status: I32 @< CFE_Status_t value returned
        ) \
            severity warning high \
            format "Table Services call {} returned status 0x{x}"

        @ PRM_SAVE_FILE wrote the table file
        event TableFileSaved(
            numBytes: U32 @< Size of the table written, in bytes
        ) \
            severity activity high \
            format "Parameter table of {} bytes saved to the table file"

        @ PRM_SAVE_FILE failed; the previous table file is unchanged
        event TableFileSaveFailed(
            stage: SaveStage @< Step that failed
            status: I32 @< Status the step returned; 0 for NO_TABLE
        ) \
            severity warning high \
            format "Parameter table file not saved: step {} returned status {}"

        @ Table Services registered the table without a critical copy
        event TableNotCritical() \
            severity warning high \
            format "Parameter table registered without a Critical Data Store copy"

        @ Table contents recovered at registration violate a validation rule
        event RecoveredTableInvalid(
            rule: TableRule @< First rule the recovered contents violate
        ) \
            severity warning high \
            format "Recovered parameter table violates rule {}: loading the table file"

#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --
#Telemetry
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --

        @ Count of TableUpdated events
        telemetry TableUpdatedCount: U32 update on change

        @ Count of TableFull events
        telemetry TableFullCount: U32 update on change

        @ Count of ValueTooLarge events
        telemetry ValueTooLargeCount: U32 update on change

        @ Count of TableNotLoaded events
        telemetry TableNotLoadedCount: U32 update on change

        @ Count of TableServiceError events
        telemetry TableServiceErrorCount: U32 update on change

        @ Current state of the parameter table, including the source of the served table
        telemetry TableState: TableState update on change
    }
}
