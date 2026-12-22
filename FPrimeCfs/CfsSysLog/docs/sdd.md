# FPrimeCfs::CfsSysLog

## 1. Introduction

`CfsSysLog` puts the text of F Prime failures into the cFE Executive Services
(ES) system log, the bounded in-memory text log that cFS keeps for low-level
errors and that operators dump with ES commands. It has two parts. The writer
takes a message and writes it to the system log; `CfsFatalHandler`
(see 3.4) calls it to record its FATAL trace. The assert hook is an `Fw::AssertHook` that writes the
text of each failed `FW_ASSERT` through the writer, except one raised by a
task already handling an assertion, and then lets the hook registered before
it, normally `Svc::AssertFatalAdapter`, handle the assertion. With no earlier hook it stops the hosting cFS application through
`CFE_ES_ExitApp`, as `CfsFatalHandler` does; the cFS process and the other
applications keep running. A core task is a task ES attributes to a cFE core
application; every other task, including one ES does not know, is non-core.
Ordinary `Fw::Logger` and `Os::Console` output does not go to the
system log.

cFE timestamps each entry and echoes it to the cFS console. cFE limits the
text of one entry, so a longer message is split across several entries, up to
a configurable number per message. A message too long for that many entries
is cut: its last entry ends with the mark `[trunc]` and the text beyond is
dropped. A message that fits exactly is written whole, with no mark. A message
ends at its given size or at its first NUL byte. When the system log is full,
cFE either overwrites from the start of the log or keeps what fits and
discards the rest, according to the ES system log mode; the writer does not
retry and never waits on a full log.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| REQ-CFSSYSLOG-001 | The writer shall write each non-empty message to the cFE ES system log. | Unit Test |
| REQ-CFSSYSLOG-002 | The writer shall write message text verbatim, without interpreting format specifiers in it. | Unit Test |
| REQ-CFSSYSLOG-003 | The writer shall end a message at its given size or first NUL, whichever is first. | Unit Test |
| REQ-CFSSYSLOG-004 | The writer shall write an uncut message as the fewest entries concatenating to it. | Unit Test |
| REQ-CFSSYSLOG-005 | Each entry shall hold at most `SYSLOG_ENTRY_TEXT_SIZE` bytes, `SYSLOG_TRUNCATION_MARK` included. | Unit Test |
| REQ-CFSSYSLOG-006 | The writer shall write no entry for a null, zero-size or NUL-leading message. | Unit Test |
| REQ-CFSSYSLOG-007 | The writer shall write each entry exactly once, whatever status cFE returns. | Unit Test |
| REQ-CFSSYSLOG-008 | The writer shall return without asserting or waiting when cFE returns an error status. | Unit Test |
| REQ-CFSSYSLOG-009 | The writer shall write each task's entries unaltered and in order when tasks write concurrently. | Unit Test |
| REQ-CFSSYSLOG-010 | The writer shall write exactly `SYSLOG_MAX_ENTRIES_PER_MESSAGE` entries for a message exceeding them. | Unit Test |
| REQ-CFSSYSLOG-011 | The writer shall fill a cut message's entries with its leading bytes, then `SYSLOG_TRUNCATION_MARK`. | Unit Test |
| REQ-CFSSYSLOG-012 | The writer shall take entry size, entry count and mark only from Table 1 constants. | Inspection |
| REQ-CFSSYSLOG-013 | The assert hook shall write each outermost failed assertion's `Fw::formatAssertMessage` text through the writer. | Unit Test |
| REQ-CFSSYSLOG-014 | The assert hook shall forward every report and action to the earlier hook, writing first. | Unit Test |
| REQ-CFSSYSLOG-015 | With no earlier hook, the assert hook shall request ES exit (`CFE_ES_ExitApp`) with status `CFE_ES_RunStatus_APP_ERROR`. | Unit Test |
| REQ-CFSSYSLOG-016 | The registered assert hook shall put each outermost assertion's text in the ES system log dump. | Integration Test |
| REQ-CFSSYSLOG-017 | The `CfsCore` subtopology shall register the assert hook after `Svc::AssertFatalAdapter` registers its own. | Integration Test |
| REQ-CFSSYSLOG-018 | The assert hook shall skip writing an assertion raised by the task already handling one. | Unit Test |
| REQ-CFSSYSLOG-019 | The build shall fail when `SYSLOG_MAX_ENTRIES_PER_MESSAGE` is less than 1. | Inspection |
| REQ-CFSSYSLOG-020 | If ES exit returns, the assert hook shall write `ASSERT_EXIT_RETURNED_TEXT` through the writer. | Unit Test |
| REQ-CFSSYSLOG-021 | After a returned ES exit, the assert hook shall delay a non-core task `ASSERT_HOLD_DELAY_MS` endlessly. | Unit Test |
| REQ-CFSSYSLOG-022 | After a returned ES exit on a core task, the assert hook shall return. | Unit Test |

Table 1 — Constants

| Constant | Value | Meaning |
|---|---|---|
| `SYSLOG_ENTRY_TEXT_SIZE` | `CFE_MISSION_EVS_MAX_MESSAGE_LENGTH`, the cFE mission configuration constant | Bytes of message text cFE keeps in one system log entry, not counting the terminating NUL |
| `SYSLOG_MAX_ENTRIES_PER_MESSAGE` | Configurable; default `FW_FIXED_LENGTH_STRING_SIZE / CFE_MISSION_EVS_MAX_MESSAGE_LENGTH + 1`, integer division. `FW_FIXED_LENGTH_STRING_SIZE` is the F Prime configuration constant sizing `Fw::String` | Most entries written for one message; at least 1 |
| `SYSLOG_TRUNCATION_MARK` | `[trunc]` | Text ending the last entry of a message cut at `SYSLOG_MAX_ENTRIES_PER_MESSAGE` entries |
| `ASSERT_HOLD_DELAY_MS` | 500 | Delay, in milliseconds, of each hold-loop pass after a returned ES exit |
| `ASSERT_EXIT_RETURNED_TEXT` | `CfsSysLog: CFE_ES_ExitApp returned` | Text written when ES exit returns |

External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| cFE Application Developer API, `modules/core_api/fsw/inc/cfe_es.h` | nasa/cFE commit c5fb2b4 (`CFE_ES_WriteToSysLog`, `CFE_ES_ExitApp`, `CFE_ES_GetAppID`, `CFE_ES_GetAppInfo`) | ICD | system log write call, return codes, application exit, application type |
| cFE ES system log entry format, private source `modules/es/fsw/src/cfe_es_log.h` | nasa/cFE commit c5fb2b4 (`CFE_ES_MAX_SYSLOG_MSG_SIZE`) | ICD | entry text limit: timestamp, separator, `CFE_MISSION_EVS_MAX_MESSAGE_LENGTH` bytes of text, newline |
| cFE ES system log formatting, `modules/es/fsw/src/cfe_es_syslog.c` | nasa/cFE commit c5fb2b4 (`CFE_ES_SysLog_vsnprintf`) | ICD | trailing whitespace of an entry replaced by one newline |
| cFE ES command codes, `modules/es/fsw/inc/cfe_es_fcncodes.h` | nasa/cFE commit c5fb2b4 (`CFE_ES_OVER_WRITE_SYS_LOG_CC`) | ICD | overwrite and discard modes of a full system log |
| F Prime assertion API, `Fw/Types/Assert.hpp`, `Fw/Types/assert_hook.hpp` | nasa/fprime commit 6d76adb (`Fw::AssertHook`, `Fw::formatAssertMessage`) | ICD | assert hook registration, assert text format |
| OSAL task API, `src/os/inc/osapi-task.h` | nasa/osal commit d2d877a (`OS_TaskDelay`, `OS_TaskGetId`) | ICD | task delay, calling task ID |
| OSAL console API, `src/os/inc/osapi-printf.h` | nasa/osal commit d2d877a (`OS_printf`) | ICD | console echo of each entry, made by cFE |
| OSAL ID map API, `src/os/inc/osapi-idmap.h`, `osconfig.h` | nasa/osal commit d2d877a (`OS_ObjectIdToArrayIndex`, `OS_MAX_TASKS`) | ICD | index of a task ID, below `OS_MAX_TASKS`; error status for a non-task ID |
| `FPrimeCfs.CfsFatalHandler` design, `FPrimeCfs/CfsFatalHandler/docs/sdd.md` | this repository | SDD | FATAL trace write, ES exit on a FATAL |

## 3. Design

`CfsSysLog` is a C++ library module, not a component: it has no FPP model, ports
or ground interface. It is a library, as `Fw::Logger` is: `Fw::SwAssert` calls
the hook from any task, before ports are connected and while a port call may
itself be failing, so the path cannot go through a port. The changes outside
the module are listed in 3.4.

### 3.1 Class Diagram

```mermaid
classDiagram
    class CfsSysLog {
        +write(const CHAR* text, FwSizeType size)$ void
        +write(const Fw::ConstStringBase& message)$ void
    }
    class CfsSysLogAssertHook {
        +install()$ void
        +reportAssert(file, lineNo, numArgs, arg1..arg6) void
        +printAssert(msg) void
        +doAssert() void
        -m_earlier : Fw::AssertHook*
        -m_handling : bool[OS_MAX_TASKS]
        -m_registered : bool
        -s_hook : CfsSysLogAssertHook$
    }
    class AssertHook["Fw::AssertHook"]
    AssertHook <|-- CfsSysLogAssertHook
    CfsSysLogAssertHook ..> CfsSysLog : writes assert text
    CfsSysLogAssertHook --> AssertHook : forwards to earlier hook
    CfsFatalHandler ..> CfsSysLog : writes FATAL trace
    CfsCore ..> CfsSysLogAssertHook : install()
```

### 3.2 Interface

```cpp
namespace FPrimeCfs {

class CfsSysLog {
  public:
    //! Write a message: at most size bytes of text, ending at the first NUL
    static void write(const CHAR* text, FwSizeType size);
    //! Write an F Prime string
    static void write(const Fw::ConstStringBase& message);
};

class CfsSysLogAssertHook final : public Fw::AssertHook {
  public:
    //! Register the module's single hook in front of the hook registered now
    static void install();
    void reportAssert(FILE_NAME_ARG file, FwSizeType lineNo, FwSizeType numArgs,
                      FwAssertArgType arg1, FwAssertArgType arg2, FwAssertArgType arg3,
                      FwAssertArgType arg4, FwAssertArgType arg5, FwAssertArgType arg6) override;
    void printAssert(const CHAR* msg) override;
    void doAssert() override;
};

}  // namespace FPrimeCfs
```

| Function | Caller | Purpose |
|---|---|---|
| `CfsSysLog::write(text, size)` | `CfsSysLogAssertHook`, any cFE task | Write a bounded character buffer |
| `CfsSysLog::write(message)` | `CfsFatalHandler`, any cFE task | Write an `Fw::String` or other F Prime string |
| `CfsSysLogAssertHook::install()` | `CfsCore` subtopology | Register the hook once, after `Svc::AssertFatalAdapter` |
| `reportAssert`, `doAssert` | `Fw::SwAssert` | Write the assert text, then forward or stop the application |
| `printAssert` | Base `Fw::AssertHook::reportAssert` | Write the formatted text |

Both `write` functions return nothing: the cFE status is discarded
(REQ-CFSSYSLOG-007, REQ-CFSSYSLOG-008) and a caller in a failure path has no use
for it.

### 3.3 State

`CfsSysLog` has no state; each call builds its entries in a buffer on the
caller's stack, and cFE serializes the writes to the log.

| Member of `CfsSysLogAssertHook` | Values | Meaning |
|---|---|---|
| `m_earlier` | `nullptr` or a hook | Hook registered when `install()` ran; receives every report and action. `nullptr`: the hook stops the application itself |
| `m_handling[OS_MAX_TASKS]` | `false`, `true` per OSAL task | `true` while that task's outermost assertion is inside `reportAssert`. Index from `OS_ObjectIdToArrayIndex(OS_OBJECT_TYPE_OS_TASK, OS_TaskGetId(), &index)` |
| `m_registered` | `false`, `true` | `true` once `install()` has registered the hook, so a repeated `install()` does not register it again |
| `s_hook` (static) | one object | The module's only hook, the one `install()` registers |


Each task reads and writes only its own element, so the array needs no lock
and two tasks asserting at once do not disturb each other. The module holds one
`CfsSysLogAssertHook` object with static storage. `install()` sets every
element to `false` on every call and registers the hook on the first call
only, so the state is clean after an application restart that does not reload
the image. `install()` runs in the `CfsCore` configuration phase, before
the topology's tasks start, so no task is asserting while it clears the array. The hook adds no lock of its own; the cFE calls it makes take cFE
locks (see Idiosyncrasies, Blocking).

### 3.4 Configuration and Setup

`config/FPrimeCfsConfig/CfsSysLogCfg.hpp`, which a project overrides as any
F Prime configuration header:

```cpp
namespace FPrimeCfs {
namespace CfsSysLogCfg {
//! Most system log entries written for one message
constexpr FwSizeType SYSLOG_MAX_ENTRIES_PER_MESSAGE =
    FW_FIXED_LENGTH_STRING_SIZE / CFE_MISSION_EVS_MAX_MESSAGE_LENGTH + 1;
}  // namespace CfsSysLogCfg
}  // namespace FPrimeCfs
```

`SYSLOG_ENTRY_TEXT_SIZE` and `SYSLOG_TRUNCATION_MARK` are fixed in
`CfsSysLog.hpp`. Two `static_assert`s fail the build when
`SYSLOG_MAX_ENTRIES_PER_MESSAGE` is less than 1 or the mark is longer than one
entry.

`CfsCore` registers the hook in the configuration phase of its
`Svc.AssertFatalAdapter` instance, which runs after every component
constructor:

```fpp
instance fatalAdapter: Svc.AssertFatalAdapter base id CfsCoreConfig.BASE_ID + 0x05000 \
{
    phase Fpp.ToCpp.Phases.configComponents """
    FPrimeCfs::CfsSysLogAssertHook::install();
    """
}
```

Changes outside the module:

| File | Change |
|---|---|
| `FPrimeCfs/CMakeLists.txt` | Adds the `CfsSysLog` module directory |
| `FPrimeCfs/Subtopologies/CfsCore/CfsCore.fpp` | The phase code above |
| `FPrimeCfs/Subtopologies/CfsCore/SubtopologyTopologyDefs.hpp` | Includes `FPrimeCfs/CfsSysLog/CfsSysLogAssertHook.hpp` |
| `FPrimeCfs/Subtopologies/CfsCore/CMakeLists.txt` | Depends on `FPrimeCfs_CfsSysLog` |
| `config/FPrimeCfsConfig/CMakeLists.txt` | Registers `CfsSysLogCfg.hpp` as a configuration header |
| `.github/workflows/ci.yml` | Runs the integration tests of `fprime_cfs_reference` at its `devel` branch. They include `test/int/cfs_syslog_integration_test.py` from the reference revision that adds `test/int/test_cfs_syslog.py`; until that revision is on `devel` no workflow of this repository runs the test |
| `README.md` | Lists the library |
| `FPrimeCfs/Subtopologies/CfsCore/docs/sdd.md` | States that `fatalAdapter` installs the hook |
| `.gitignore` | Ignores Python bytecode caches |

The module links the cFE `core_api` target when it exists; otherwise, in the
F Prime unit-test build, it compiles against the stub `cfe.h` of its
`test/ut/stubs` directory.

`FPrimeCfs.CfsFatalHandler`, designed in
[its SDD](../../CfsFatalHandler/docs/sdd.md), is the FATAL handler `CfsCore`
instantiates. It writes the FATAL trace through one private helper,
`writeSysLog`, whose body is the single call
`FPrimeCfs::CfsSysLog::write(message)`; its module depends on
`FPrimeCfs_CfsSysLog`. The FATAL trace write and the ES exit of the first
diagram in section 5 are that component's requirements, not this module's.

### 3.5 Behavior

`CfsSysLog::write` measures the message with `Fw::StringUtils::string_length`,
bounded by `size`. In a loop of at most `SYSLOG_MAX_ENTRIES_PER_MESSAGE` passes
it copies the next `SYSLOG_ENTRY_TEXT_SIZE` bytes into a NUL-terminated stack
buffer and calls `CFE_ES_WriteToSysLog("%s", entry)`. When the message is longer
than all the entries hold, the last entry takes `SYSLOG_ENTRY_TEXT_SIZE` minus
the mark length bytes of text, then the mark.

`reportAssert` decides whether the assertion is nested: the calling task's
`m_handling` element is `true`. If it is not nested, it sets the element and
calls the base `Fw::AssertHook::reportAssert`, which formats the text with
`Fw::formatAssertMessage` into its stack buffer of `FW_ASSERT_TEXT_SIZE` bytes
and passes it to `printAssert`; the hook's `printAssert` calls
`CfsSysLog::write(msg, FW_ASSERT_TEXT_SIZE)`, so it reads at most
`FW_ASSERT_TEXT_SIZE` bytes or to the first NUL and writes nothing for a null
`msg`. The base returns, releasing the buffer, before the hook calls
`m_earlier->reportAssert` with the same arguments. The outermost
`reportAssert`, and only it, sets the element back to `false` before
returning. A task with no OSAL array index is never treated as nested.
`doAssert` calls `m_earlier->doAssert`.

Stack use: the outermost `reportAssert` adds one `FW_ASSERT_TEXT_SIZE` buffer
(256 bytes) and one entry buffer (`SYSLOG_ENTRY_TEXT_SIZE` + 1, 123 bytes),
both released before the earlier hook runs. These are the module's own
frames; inside the cFE call, `CFE_ES_WriteToSysLog` and its `OS_printf` echo add
their own entry-sized buffers (about 320 bytes at cFE c5fb2b4 and OSAL d2d877a)
and the `vsnprintf` frames. Log use: assert text of the full
`FW_ASSERT_TEXT_SIZE` takes 3 entries, about 330 of the reference's 3072 log
bytes with the cFE timestamps.

With no earlier hook, `reportAssert` only writes, and `doAssert` calls
`CFE_ES_ExitApp(CFE_ES_RunStatus_APP_ERROR)`. ES does not return from that call
on a task of an external application. If it returns, `doAssert` writes
`ASSERT_EXIT_RETURNED_TEXT` through the writer and asks ES for the calling
task's application (`CFE_ES_GetAppID`, `CFE_ES_GetAppInfo`). When ES reports an
application of type `CFE_ES_AppType_CORE`, the task is a core task: `doAssert`
returns. Otherwise, including when ES cannot name the
application, it delays the task with `OS_TaskDelay(ASSERT_HOLD_DELAY_MS)` in a
loop that never ends. ES stops the application of the calling task; that is
the hosting application because F Prime tasks are its main task and child
tasks. A task ES does not know is held because F Prime code
never runs past a failed assertion; only the core-task return is ruled.

### 3.6 Test Seams

The unit tests link stub `CFE_ES_WriteToSysLog`, `CFE_ES_ExitApp`,
`CFE_ES_GetAppID`, `CFE_ES_GetAppInfo`, `OS_TaskGetId`,
`OS_ObjectIdToArrayIndex` and `OS_TaskDelay` that record their calls and return
values the test sets. The `OS_TaskDelay` stub ends the hold loop by exiting the
test thread after a set number of calls. Concurrent writers are host threads
with distinct stub task IDs. Each test deregisters the hook and calls
`install()` again through a test-only reset, which also clears `m_earlier`.

## 4. Ground Interface

None. The system log is read with the cFE ES system log commands.

## 5. Example Uses

Forwarded assertion, with `FPrimeCfs.CfsFatalHandler` (section 3.4) as the
FATAL handler of `CfsCore`:

```mermaid
sequenceDiagram
    participant C as Component task
    participant H as CfsSysLogAssertHook
    participant W as CfsSysLog
    participant ES as cFE ES
    participant A as Svc AssertFatalAdapter
    participant E as Svc EventManager
    participant F as CfsFatalHandler
    C->>H: FW_ASSERT fails, reportAssert
    H->>W: write(assert text)
    W->>ES: CFE_ES_WriteToSysLog, once per entry
    H->>A: reportAssert
    A->>E: FATAL event
    E->>F: FatalAnnounce, on the component task
    F->>W: write(FATAL trace)
    W->>ES: CFE_ES_WriteToSysLog
    F->>ES: CFE_ES_ExitApp, does not return
```

With no earlier hook:

```mermaid
sequenceDiagram
    participant C as Component task
    participant H as CfsSysLogAssertHook
    participant W as CfsSysLog
    participant ES as cFE ES
    C->>H: FW_ASSERT fails, reportAssert
    H->>W: write(assert text)
    W->>ES: CFE_ES_WriteToSysLog, once per entry
    C->>H: doAssert
    H->>ES: CFE_ES_ExitApp(APP_ERROR), does not return on an application task
```

## 6. Idiosyncrasies

| Topic | Behavior |
|---|---|
| Dropped spaces | cFE strips whitespace from the end of every entry, so a message split right after a space reads in the log without that space. |
| Interleaving | Entries of messages written at the same time by different tasks may interleave; each entry stays whole. |
| Console echo | cFE echoes every system log entry to the cFS console, so assert text shows there as well. |
| Full log | In discard mode, the cFE default after a processor reset, a full log keeps only what still fits: the leading part of one entry, without the mark, and no later entry. Nothing reports the loss; the text still shows on the cFS console. In overwrite mode cFE writes over the oldest entries. Clear the log or select overwrite mode to keep new assert text. |
| Registration order | `Svc::AssertFatalAdapter` registers its hook when constructed and does not call the hook before it, so the assert hook is registered after it. |
| Nested assertion | An assertion raised by a task while its earlier assertion is inside `reportAssert` is nested: forwarded but not written. Every other assertion is outermost. |
| Entry cap and assert text | The default `SYSLOG_MAX_ENTRIES_PER_MESSAGE` is sized from `FW_FIXED_LENGTH_STRING_SIZE`, not from `FW_ASSERT_TEXT_SIZE`. A project that raises `FW_ASSERT_TEXT_SIZE` above the capacity (3 x 122 bytes by default) gets long assert text cut with the mark unless it also raises the cap. |
| Reused task slot | `m_handling` is indexed by OSAL task slot. If a task ends while its element is `true` (its application was stopped inside the forward) and OSAL gives the slot to a new task before `install()` runs again, that task's assertions are forwarded but not written. With the application restarted, `install()` runs and clears it; the case remains for a task of another cFS application. |
| Embedded NUL | Text after the first NUL byte of a message is not written. |
| Returned ES exit, non-core task | The calling task is held and never released, with any guarded-port lock it holds. At cFE c5fb2b4 ES itself holds an external-application task and returns only for a core application or a task it does not know, so the hook's hold is reached only for a task ES does not know, on which ES exit cannot stop the application, or if a later cFE changes that. |
| Returned ES exit, core task | On a cFE core task `doAssert` returns and the code after the failed `FW_ASSERT` runs, unless `FW_ASSERTIONS_ALWAYS_ABORT` is set, which ends the cFS process. |
| FATAL handler | `CfsCore` instantiates `FPrimeCfs.CfsFatalHandler` (section 3.4), so a forwarded assertion's FATAL stops only the hosting application, after its text is in the system log. A project that puts `Svc.FatalHandler` in its place ends the whole cFS process instead. |
| Forwarded assertion | With `Svc::AssertFatalAdapter` as the earlier hook, the FATAL handler runs on the asserting task inside `reportAssert`. Where its ES exit does not return, `doAssert` is not reached and the task's `m_handling` element stays `true` until `install()` runs again. When no FATAL reaches the handler (adapter `Log` port not yet connected, more than `FW_ASSERT_COUNT_MAX` assertions in progress, `FatalAnnounce` not connected) or the handler returns, `doAssert` returns and the task runs on past the failed `FW_ASSERT`. In the first two cases the adapter calls C `assert(false)`, which ends the cFS process unless `NDEBUG` is defined. This is core F Prime behavior with that adapter. |
| Assertions before registration | An assertion raised before `CfsCore` runs its configuration phase (`configComponents`), such as one in a component `init`, in connecting components or in command registration, is not written to the system log. |
| Blocking | `CFE_ES_WriteToSysLog`, `CFE_ES_ExitApp`, `CFE_ES_GetAppID` and `CFE_ES_GetAppInfo` take the ES shared-data lock, and the console echo takes the OSAL console lock. An assertion raised while the calling task holds one of them does not complete. |
| Entry size | cFE has no public constant for the text of one system log entry; `CFE_MISSION_EVS_MAX_MESSAGE_LENGTH` is what its private `cfe_es_log.h` leaves for text at c5fb2b4. A cFE that leaves less cuts each entry's end without the mark. |
| Repeated assertions | Every outermost assertion is written, with no rate limit. Assertions that return and repeat fill the log, and in overwrite mode erase the first one. |
| Other application's task | ES exit stops the application of the calling task. An assertion raised in F Prime code called on another cFS application's task stops that application. |
| Task without OSAL index | An assertion on a task OSAL does not know is always written, nested or not. |
| Assert text on the console | The assert text shows twice on the cFS console: the `Svc::AssertFatalAdapter` log line and cFE's echo of the system log entry. |

## 7. Tests

Unit tests, `test/ut/CfsSysLogTestMain.cpp`, against the stubs of 3.6:

| Test | Requirements |
|---|---|
| `WritesMessage`, `WritesFwString` | 001 |
| `WritesFormatSpecifiersVerbatim` | 002 |
| `EndsAtSizeBeforeNul`, `EndsAtNulBeforeSize`, `EndsAtSizeWithoutNul` | 003 |
| `EntryBoundaries`, `UncutMessageIsFewestEntries` | 004, 005 |
| `ExactFitHasNoMark` | 004, 011 |
| `NoEntryForEmptyMessages` | 006 |
| `EachEntryOnceWhateverTheStatus` | 007, 008 |
| `ConcurrentWritersKeepEntriesWholeAndOrdered` | 009 |
| `CutMessageEndsWithMark` | 005, 010, 011 |
| `HookWritesAssertText`, `FwAssertReachesHook`, `TaskWithoutIndexIsWritten` | 013 |
| `HookForwardsAfterWriting` | 014 |
| `NoEarlierHookExitsAppAndHoldsNonCoreTask`, `UnknownTaskIsHeld` | 015, 020, 021 |
| `NoEarlierHookReturnsOnCoreTask` | 015, 020, 022 |
| `NestedAssertionIsForwardedNotWritten`, `SiblingNestedAssertionsAreNotWritten`, `OtherTasksAssertionIsWrittenWhileOneIsHandled` | 018 |
| `InstallRegistersOnceAndClearsState` | design 3.3 |

REQ-CFSSYSLOG-012 and REQ-CFSSYSLOG-019 are verified by inspection of
`CfsSysLog.hpp` and `CfsSysLogCfg.hpp`.

Integration tests, `test/int/cfs_syslog_integration_test.py`, run against a
running cFS system hosting an F Prime application that includes `CfsCore`,
on the stock F Prime GDS integration test API (`fprime_test_api`). They need a
command that fails an `FW_ASSERT` with one `U32` argument:
`FPrimeApp.fatalTrigger.TRIGGER_ASSERT` of the `fprime_cfs_reference`
deployment, whose `test/int/test_cfs_syslog.py` runs these tests and starts
the application again afterwards. The test commands the assertion, sends the
ES `WRITE_SYSLOG` command through CI_LAB and reads the dump file and the cFS
console output, neither of which the test API sees. The assertion's FATAL
makes `FPrimeCfs.CfsFatalHandler` stop the application; the test sends the
dump command after ES reports the end of that exit, so the dump also shows
that cFS keeps running.

| Test | Requirements |
|---|---|
| `test_assert_text_in_system_log_dump` | 016 |
| `test_hook_forwards_to_assert_fatal_adapter` | 017; shown by behavior: the system log entry (the hook was the registered one), and the adapter's console line and `AF_ASSERT_1` FATAL event with the commanded argument (the hook forwarded). The test does not read the hook pointers of the process |
| `test_logger_output_not_in_system_log` | none; `Fw::Logger` output adds no system log entry: the only FATAL text is the `CfsFatalHandler` trace |
| `test_assert_stops_only_application` | none; assertion text, exactly one FATAL trace and the ES exit request are in the dump in that order, nothing from the FATAL handler follows the exit request, no other assertion is on the console, and the cFS process keeps its process ID |
