# FPrimeCfs::CfsSysLog

## 1. Introduction

`CfsSysLog` writes text to the cFE Executive Services (ES) system log, the
bounded in-memory text log that cFS keeps for low-level errors and that
operators dump with ES commands. It is a writer: it takes a message and writes
it to the system log. `CfsFatalHandler` (see 3.4) calls it to record its FATAL
trace. The text of a failed `FW_ASSERT` is not written to the system log: with
`Svc::AssertFatalAdapter` it goes to the cFS console and into a FATAL event,
whose ID `CfsFatalHandler` writes. Ordinary `Fw::Logger` and `Os::Console`
output does not go to the system log.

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
| REQ-CFSSYSLOG-019 | The build shall fail when `SYSLOG_MAX_ENTRIES_PER_MESSAGE` is less than 1. | Inspection |

The identifiers 013 to 018 and 020 to 022 are not used: they belonged to an
assert hook that was removed.

Table 1 — Constants

| Constant | Value | Meaning |
|---|---|---|
| `SYSLOG_ENTRY_TEXT_SIZE` | `CFE_MISSION_EVS_MAX_MESSAGE_LENGTH`, the cFE mission configuration constant | Bytes of message text cFE keeps in one system log entry, not counting the terminating NUL |
| `SYSLOG_MAX_ENTRIES_PER_MESSAGE` | Configurable; default `FW_FIXED_LENGTH_STRING_SIZE / CFE_MISSION_EVS_MAX_MESSAGE_LENGTH + 1`, integer division. `FW_FIXED_LENGTH_STRING_SIZE` is the F Prime configuration constant sizing `Fw::String` | Most entries written for one message; at least 1 |
| `SYSLOG_TRUNCATION_MARK` | `[trunc]` | Text ending the last entry of a message cut at `SYSLOG_MAX_ENTRIES_PER_MESSAGE` entries |

External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| cFE Application Developer API, `modules/core_api/fsw/inc/cfe_es.h` | nasa/cFE commit c5fb2b4 (`CFE_ES_WriteToSysLog`) | ICD | system log write call, return codes |
| cFE ES system log entry format, private source `modules/es/fsw/src/cfe_es_log.h` | nasa/cFE commit c5fb2b4 (`CFE_ES_MAX_SYSLOG_MSG_SIZE`) | ICD | entry text limit: timestamp, separator, `CFE_MISSION_EVS_MAX_MESSAGE_LENGTH` bytes of text, newline |
| cFE ES system log formatting, `modules/es/fsw/src/cfe_es_syslog.c` | nasa/cFE commit c5fb2b4 (`CFE_ES_SysLog_vsnprintf`) | ICD | trailing whitespace of an entry replaced by one newline |
| cFE ES command codes, `modules/es/fsw/inc/cfe_es_fcncodes.h` | nasa/cFE commit c5fb2b4 (`CFE_ES_OVER_WRITE_SYS_LOG_CC`) | ICD | overwrite and discard modes of a full system log |
| OSAL console API, `src/os/inc/osapi-printf.h` | nasa/osal commit d2d877a (`OS_printf`) | ICD | console echo of each entry, made by cFE |
| `FPrimeCfs.CfsFatalHandler` design, `FPrimeCfs/CfsFatalHandler/docs/sdd.md` | this repository | SDD | FATAL trace write, ES exit on a FATAL |

## 3. Design

`CfsSysLog` is a C++ library module, not a component: it has no FPP model, ports
or ground interface. It is a library, as `Fw::Logger` is: its caller is a
failure path that may run on any task and must not depend on a port
connection. The changes outside the module are listed in 3.4.

### 3.1 Class Diagram

```mermaid
classDiagram
    class CfsSysLog {
        +write(const CHAR* text, FwSizeType size)$ void
        +write(const Fw::ConstStringBase& message)$ void
    }
    CfsFatalHandler ..> CfsSysLog : writes FATAL trace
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

}  // namespace FPrimeCfs
```

| Function | Caller | Purpose |
|---|---|---|
| `CfsSysLog::write(text, size)` | Any cFE task | Write a bounded character buffer |
| `CfsSysLog::write(message)` | `CfsFatalHandler`, any cFE task | Write an `Fw::String` or other F Prime string |

Both `write` functions return nothing: the cFE status is discarded
(REQ-CFSSYSLOG-007, REQ-CFSSYSLOG-008) and a caller in a failure path has no use
for it.

### 3.3 State

`CfsSysLog` has no state; each call builds its entries in a buffer on the
caller's stack, and cFE serializes the writes to the log.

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

Changes outside the module:

| File | Change |
|---|---|
| `FPrimeCfs/CMakeLists.txt` | Adds the `CfsSysLog` module directory |
| `config/FPrimeCfsConfig/CMakeLists.txt` | Registers `CfsSysLogCfg.hpp` as a configuration header |
| `.github/workflows/ci.yml` | Runs the integration tests of `fprime_cfs_reference` at its `devel` branch. They include `test/int/cfs_syslog_integration_test.py` from the reference revision that adds `test/int/test_cfs_syslog.py`; until that revision is on `devel` no workflow of this repository runs the test |
| `README.md` | Lists the library |
| `.gitignore` | Ignores Python bytecode caches |

The module links the cFE `core_api` target when it exists; otherwise, in the
F Prime unit-test build, it compiles against the stub `cfe.h` of its
`test/ut/stubs` directory.

`FPrimeCfs.CfsFatalHandler`, designed in
[its SDD](../../CfsFatalHandler/docs/sdd.md), is the FATAL handler `CfsCore`
instantiates. It writes the FATAL trace through one private helper,
`writeSysLog`, whose body is the single call
`FPrimeCfs::CfsSysLog::write(message)`; its module depends on
`FPrimeCfs_CfsSysLog`. The FATAL trace write and the ES exit of the diagram in
section 5 are that component's requirements, not this module's.

### 3.5 Behavior

`CfsSysLog::write` measures the message with `Fw::StringUtils::string_length`,
bounded by `size`. In a loop of at most `SYSLOG_MAX_ENTRIES_PER_MESSAGE` passes
it copies the next `SYSLOG_ENTRY_TEXT_SIZE` bytes into a NUL-terminated stack
buffer and calls `CFE_ES_WriteToSysLog("%s", entry)`. When the message is longer
than all the entries hold, the last entry takes `SYSLOG_ENTRY_TEXT_SIZE` minus
the mark length bytes of text, then the mark.

Stack use: one entry buffer (`SYSLOG_ENTRY_TEXT_SIZE` + 1, 123 bytes) in the
module's own frame; inside the cFE call, `CFE_ES_WriteToSysLog` and its
`OS_printf` echo add their own entry-sized buffers (about 320 bytes at cFE
c5fb2b4 and OSAL d2d877a) and the `vsnprintf` frames.

### 3.6 Test Seams

The unit tests link a stub `CFE_ES_WriteToSysLog` that records its calls and
returns the status the test sets. Concurrent writers are host threads with
distinct stub task IDs.

## 4. Ground Interface

None. The system log is read with the cFE ES system log commands.

## 5. Example Uses

A failed assertion, with `FPrimeCfs.CfsFatalHandler` (section 3.4) as the
FATAL handler of `CfsCore`:

```mermaid
sequenceDiagram
    participant C as Component task
    participant A as Svc AssertFatalAdapter
    participant E as Svc EventManager
    participant F as CfsFatalHandler
    participant W as CfsSysLog
    participant ES as cFE ES
    C->>A: FW_ASSERT fails, reportAssert
    A->>A: assert text to the console (Fw::Logger)
    A->>E: FATAL event with the assert text
    E->>F: FatalAnnounce, on the component task
    F->>W: write(FATAL trace)
    W->>ES: CFE_ES_WriteToSysLog
    F->>ES: CFE_ES_ExitApp, does not return
```

## 6. Idiosyncrasies

| Topic | Behavior |
|---|---|
| Dropped spaces | cFE strips whitespace from the end of every entry, so a message split right after a space reads in the log without that space. |
| Interleaving | Entries of messages written at the same time by different tasks may interleave; each entry stays whole. |
| Console echo | cFE echoes every system log entry to the cFS console, so every message shows there as well. |
| Full log | In discard mode, the cFE default after a processor reset, a full log keeps only what still fits: the leading part of one entry, without the mark, and no later entry. Nothing reports the loss; the text still shows on the cFS console. In overwrite mode cFE writes over the oldest entries. Clear the log or select overwrite mode to keep new text. |
| Embedded NUL | Text after the first NUL byte of a message is not written. |
| Assert text | The text of a failed `FW_ASSERT` (file, line, arguments) is not in the system log. `Svc::AssertFatalAdapter` logs it to the cFS console and sends it in a FATAL event; the system log holds the ID of that event, written by `CfsFatalHandler`. |
| Blocking | `CFE_ES_WriteToSysLog` takes the ES shared-data lock, and the console echo takes the OSAL console lock. A write made while the calling task holds one of them does not complete. |
| Entry size | cFE has no public constant for the text of one system log entry; `CFE_MISSION_EVS_MAX_MESSAGE_LENGTH` is what its private `cfe_es_log.h` leaves for text at c5fb2b4. A cFE that leaves less cuts each entry's end without the mark. |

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
makes `FPrimeCfs.CfsFatalHandler` write its trace through the writer and stop
the application; the test sends the dump command after ES reports the end of
that exit, so the dump also shows that cFS keeps running. No requirement of
this module is verified by integration test; the tests show the writer
against the real cFE.

| Test | Shows |
|---|---|
| `test_fatal_id_in_system_log_dump` | The entry written through the writer is in the ES system log dump and echoed once to the console: the `CfsFatalHandler` trace with the ID of the assertion's FATAL event |
| `test_assert_text_on_console_and_in_fatal_event` | The assertion text is on the cFS console and in the `AF_ASSERT_1` FATAL event with the commanded argument |
| `test_assert_text_not_in_system_log` | `Fw::Logger` output adds no system log entry: the assertion text is not in the dump and the only FATAL text is the `CfsFatalHandler` trace |
| `test_assert_stops_only_application` | The FATAL trace and the ES exit request are in the dump in that order, nothing from the FATAL handler follows the exit request, no other assertion is on the console, and the cFS process keeps its process ID |
