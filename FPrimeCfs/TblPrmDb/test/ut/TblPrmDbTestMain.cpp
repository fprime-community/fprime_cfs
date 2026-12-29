// ======================================================================
// \title  TblPrmDbTestMain.cpp
// \brief  cpp file for TblPrmDb component test main function
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "TblPrmDbTester.hpp"

#define TBL_PRM_DB_TEST(GROUP, NAME, COMMENT_TEXT, ...)      \
    TEST(GROUP, NAME) {                                      \
        COMMENT(COMMENT_TEXT);                               \
        const char* const requirements[] = {__VA_ARGS__};    \
        for (const char* const requirement : requirements) { \
            REQUIREMENT(requirement);                        \
        }                                                    \
        FPrimeCfs::TblPrmDbTester tester;                    \
        tester.test##NAME();                                 \
    }

TBL_PRM_DB_TEST(Nominal, GetStored, "A get of a stored ID returns VALID and the stored bytes", "REQ-TblPrmDb-001")
TBL_PRM_DB_TEST(Nominal,
                GetAbsent,
                "A get of an absent ID returns INVALID and leaves the buffer unmodified",
                "REQ-TblPrmDb-002")
TBL_PRM_DB_TEST(Nominal, SetNew, "A set of an absent ID fills the first unused slot", "REQ-TblPrmDb-003")
TBL_PRM_DB_TEST(Nominal, SetExisting, "A set of a stored ID replaces that slot's value and size", "REQ-TblPrmDb-003")
TBL_PRM_DB_TEST(Nominal,
                SetReportsModified,
                "Each stored set makes one table-modified call; a discarded set makes none",
                "REQ-TblPrmDb-004")
TBL_PRM_DB_TEST(Setup,
                SetupRegistersCritical,
                "Setup registers the configured name and size as a critical "
                "table with the validation function",
                "REQ-TblPrmDb-005")
TBL_PRM_DB_TEST(Setup,
                SetupLoadsFile,
                "Setup loads the table file when nothing is recovered",
                "REQ-TblPrmDb-006",
                "REQ-TblPrmDb-026",
                "REQ-TblPrmDb-027")
TBL_PRM_DB_TEST(Setup,
                SetupRecoveredValid,
                "Valid recovered contents are served without a file load",
                "REQ-TblPrmDb-026",
                "REQ-TblPrmDb-027")
TBL_PRM_DB_TEST(Setup,
                SetupRecoveredInvalid,
                "Invalid recovered contents emit RecoveredTableInvalid and load the file",
                "REQ-TblPrmDb-007")
TBL_PRM_DB_TEST(Validation,
                ValidationRules,
                "The validation function returns each rule's code for its violation",
                "REQ-TblPrmDb-008")
TBL_PRM_DB_TEST(Tick,
                TickNothingPending,
                "A tick with nothing pending keeps the table address and serves gets",
                "REQ-TblPrmDb-009")
TBL_PRM_DB_TEST(Tick,
                TickValidates,
                "A tick with a validation pending validates the image and "
                "keeps serving the table",
                "REQ-TblPrmDb-009")
TBL_PRM_DB_TEST(Tick,
                TickActivates,
                "Each of two pending updates emits one TableUpdated and serves "
                "the new table as FROM_GROUND",
                "REQ-TblPrmDb-009",
                "REQ-TblPrmDb-010",
                "REQ-TblPrmDb-011",
                "REQ-TblPrmDb-026")
TBL_PRM_DB_TEST(OffNominal,
                SetTableFull,
                "A set of a new ID into a full table is discarded with TableFull",
                "REQ-TblPrmDb-014")
TBL_PRM_DB_TEST(OffNominal,
                SetValueTooLarge,
                "A set larger than the slot value size is discarded with ValueTooLarge",
                "REQ-TblPrmDb-015")
TBL_PRM_DB_TEST(OffNominal,
                SetNotLoaded,
                "A set with no table loaded is discarded with TableNotLoaded",
                "REQ-TblPrmDb-016")
TBL_PRM_DB_TEST(OffNominal, GetNotLoaded, "A get with no table loaded returns INVALID", "REQ-TblPrmDb-017")
TBL_PRM_DB_TEST(OffNominal,
                SetupErrors,
                "Each failing setup call emits TableServiceError with that call and status",
                "REQ-TblPrmDb-018")
TBL_PRM_DB_TEST(OffNominal,
                ModifiedError,
                "A failing table-modified call emits TableServiceError; the "
                "value stays stored",
                "REQ-TblPrmDb-018")
TBL_PRM_DB_TEST(OffNominal,
                ShortFileFallsBack,
                "A short or partial file load is reported and the empty table is loaded",
                "REQ-TblPrmDb-018",
                "REQ-TblPrmDb-025")
TBL_PRM_DB_TEST(OffNominal,
                EmptyTableFallback,
                "A failed file load loads the empty table, which then accepts sets",
                "REQ-TblPrmDb-025",
                "REQ-TblPrmDb-026",
                "REQ-TblPrmDb-027")
TBL_PRM_DB_TEST(OffNominal,
                TickErrorThrottle,
                "For each tick call, repeated identical errors emit one event "
                "with that status; a change emits another",
                "REQ-TblPrmDb-019")
TBL_PRM_DB_TEST(OffNominal,
                NotCritical,
                "A registration without a critical copy emits TableNotCritical "
                "and continues",
                "REQ-TblPrmDb-020")
TBL_PRM_DB_TEST(Concurrency,
                ConcurrentGetSet,
                "Getters in other tasks see only whole prior or new values",
                "REQ-TblPrmDb-021")
TBL_PRM_DB_TEST(Nominal,
                EventCounters,
                "Each repeatable event increments its own counter channel by one",
                "REQ-TblPrmDb-022")
TBL_PRM_DB_TEST(Nominal, Ping, "A ping is returned with the key it carried", "REQ-TblPrmDb-023")
TBL_PRM_DB_TEST(Nominal, StateTransitions, "TableState is written once per change", "REQ-TblPrmDb-026")
TBL_PRM_DB_TEST(OffNominal,
                ActivationFailureKeepsTable,
                "A failed update is reported and the prior table is served again",
                "REQ-TblPrmDb-009",
                "REQ-TblPrmDb-019")
TBL_PRM_DB_TEST(OffNominal,
                TickAddressLost,
                "A failed tick get-address reports NOT_LOADED and refuses gets "
                "and sets; the next tick restores service",
                "REQ-TblPrmDb-016",
                "REQ-TblPrmDb-017",
                "REQ-TblPrmDb-026")
TBL_PRM_DB_TEST(OffNominal,
                SetupBothLoadsFail,
                "With both loads failing the state is NOT_LOADED with no "
                "TableLoaded; an activation then serves",
                "REQ-TblPrmDb-016",
                "REQ-TblPrmDb-017",
                "REQ-TblPrmDb-026",
                "REQ-TblPrmDb-027")
TBL_PRM_DB_TEST(OffNominal,
                GetCorruptCounts,
                "A used count or slot size above the configured limits read "
                "from the table is treated as absent data",
                "REQ-TblPrmDb-002",
                "REQ-TblPrmDb-003")
TBL_PRM_DB_TEST(Tick,
                UpdateInfoStatuses,
                "Information statuses of the update leave the table served and "
                "emit no event",
                "REQ-TblPrmDb-009",
                "REQ-TblPrmDb-019")
TBL_PRM_DB_TEST(SaveFile,
                SaveFileWritesTableFile,
                "PRM_SAVE_FILE writes the cFE file header, the table header "
                "and the table, byte for byte, and only on command",
                "REQ-TblPrmDb-028",
                "REQ-TblPrmDb-029",
                "REQ-TblPrmDb-031")
TBL_PRM_DB_TEST(SaveFile,
                SaveFileReplacesPrevious,
                "A save writes a temporary file and renames it: a failed save "
                "leaves the previous table file, the next replaces it",
                "REQ-TblPrmDb-030")
TBL_PRM_DB_TEST(SaveFile,
                SaveFileFailures,
                "Each failing step emits TableFileSaveFailed with that step "
                "and status, fails the command and leaves the previous file",
                "REQ-TblPrmDb-030",
                "REQ-TblPrmDb-031")

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
