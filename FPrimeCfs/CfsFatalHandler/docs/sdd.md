# FPrimeCfs::CfsFatalHandler

## 1. Introduction

`CfsFatalHandler` is the FATAL event handler for an F Prime application hosted as a cFS
application. When a FATAL event is announced, it stops the hosting cFS application through cFE
Executive Services (ES). The cFS process, the cFE core services and every other cFS application
keep running.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| REQ-CfsFatalHandler-001 | On each FATAL announcement, the component shall request ES exit with status `CFE_ES_RunStatus_APP_ERROR`. | Unit Test |
| REQ-CfsFatalHandler-002 | The component shall write the FATAL ID to the ES system log before ES exit. | Unit Test |
| REQ-CfsFatalHandler-003 | After a FATAL announcement, the cFS process and every other cFS application shall keep running. | Integration Test (process and `raw_commander`); Inspection (other applications: the component calls no API that acts on another application) |
| REQ-CfsFatalHandler-004 | A FATAL from any task of the hosting application shall result in ES deleting that application. | Integration Test (child task); Inspection (main task: `CFE_ES_ExitApp` resolves the application from any of its tasks, `CFE_ES_ExitApp` in `cfe_es_api.c` calls `CFE_ES_GetAppRecordByContext` of `cfe_es_resource.c`) |
| REQ-CfsFatalHandler-005 | If ES exit returns, the component shall write the failure to the ES system log. | Unit Test |
| REQ-CfsFatalHandler-006 | If ES exit returns on a hosting-application task, the component shall delay that task `CFS_FATAL_HANDLER_HOLD_DELAY_MS` repeatedly, never returning. | Unit Test |
| REQ-CfsFatalHandler-007 | The `CfsCore` subtopology shall route FATAL announcements to `CfsFatalHandler`. | Integration Test |
| REQ-CfsFatalHandler-008 | The component shall delay the calling task `CFS_FATAL_HANDLER_EXIT_DELAY_MS` before requesting ES exit. | Unit Test |
| REQ-CfsFatalHandler-009 | If ES exit returns on any other task, the component shall return to the caller. | Unit Test |

| Constant | Value | Meaning |
|---|---|---|
| `CFS_FATAL_HANDLER_EXIT_DELAY_MS` | 1000 | Delay, in milliseconds, between the FATAL ID trace and the ES exit request; matches `Svc.FatalHandler` |
| `CFS_FATAL_HANDLER_HOLD_DELAY_MS` | 500 | Delay, in milliseconds, of each hold-loop pass after a returned ES exit; equals the delay of the hold loop inside `CFE_ES_ExitApp` |

### External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| cFE Application Developer's Guide and `cfe_es.h` API | cFE `c5fb2b4d` (v7.0 line, as pinned by `fprime_cfs_reference`) | Other | `CFE_ES_ExitApp`, `CFE_ES_WriteToSysLog`, run-status values |

## 3. Design

### Component Diagram

![Component FPrimeCfs.CfsFatalHandler](img/CfsFatalHandler.svg)

### Ports

| Name | Kind | Type | Purpose |
|---|---|---|---|
| `FatalReceive` | sync input | `Svc.FatalEvent` | Receives the FATAL announcement |

The port is `sync` so that the handler runs on the task that announced the FATAL.

### State

The component has no member variables and no modes.

### Configuration and Setup

Delay before the ES exit request, and delay of each hold-loop pass after a returned ES exit. Both
are fixed design constants of the component model, not deployment configuration:

```fpp
constant CFS_FATAL_HANDLER_EXIT_DELAY_MS = 1000
constant CFS_FATAL_HANDLER_HOLD_DELAY_MS = 500
```

Topology instance, in `CfsCoreConfig/CfsCoreFatalHandlerConfig.fpp`:

```fpp
instance fatalHandler: FPrimeCfs.CfsFatalHandler base id CfsCoreConfig.BASE_ID + 0x07000
```

The component stops the application only on a task that cFE ES can resolve to an application. The
deployment must therefore select the `Os_Task_Cfs` implementation of `Os::Task`
(`FPrimeCfs/Os/Cfs`), which creates F Prime tasks as ES child tasks. With any other `Os::Task`
implementation, a FATAL on an F Prime task writes the two system-log lines and returns, and the
application keeps running.

The delays call OSAL `OS_TaskDelay` directly, not `Os::Task::delay`: no assertion may be raised from
the FATAL handler.

### Port Handlers

#### FatalReceive

Every call is admitted. It writes the FATAL event ID to the ES system log, ignoring the write
status, delays the calling task `CFS_FATAL_HANDLER_EXIT_DELAY_MS` with `OS_TaskDelay`, then calls
`CFE_ES_ExitApp(CFE_ES_RunStatus_APP_ERROR)`. If that call returns, it writes the failure to the ES
system log and asks ES for the application of the calling task (`CFE_ES_GetAppID`,
`CFE_ES_GetAppInfo`):

- type `CFE_ES_AppType_EXTERNAL`: the caller is a task of an external application, taken to be the
  hosting one; it is delayed
  `CFS_FATAL_HANDLER_HOLD_DELAY_MS` with `OS_TaskDelay` in a loop that never ends;
- any other type, or a failed lookup: the handler returns.

The two system-log lines are fixed text, with the FATAL event ID in lowercase hexadecimal without
leading zeros:

| Line | Text |
|---|---|
| FATAL trace | `CfsFatalHandler: FATAL 0x<ID> handled; requesting ES exit` |
| Exit failure | `CfsFatalHandler: FATAL 0x<ID>: CFE_ES_ExitApp returned` |

The status of `OS_TaskDelay` is ignored: a failed delay does not stop the exit request.

### Shared helpers

Both system-log writes go through one private helper, `writeSysLog`, whose body is
the single call `FPrimeCfs::CfsSysLog::write(message)`, the shared `fprime_cfs`
system-log writer ([CfsSysLog](../../CfsSysLog/docs/sdd.md)). The writer calls
`CFE_ES_WriteToSysLog` and discards its status: a failed write has no other place
to be reported and must not stop the exit. The handler and `writeSysLog` raise no
assertion and emit no event.

## 4. Ground Interface

The component has no commands, parameters, telemetry channels or events.

## 5. Example Uses

```mermaid
sequenceDiagram
    participant C as Component task
    participant E as Svc.EventManager
    participant F as CfsFatalHandler
    participant ES as cFE ES
    C->>E: FATAL event
    E->>E: queue event for downlink
    E->>F: FatalAnnounce(id)
    F->>ES: CFE_ES_WriteToSysLog(FATAL id)
    F->>F: OS_TaskDelay(CFS_FATAL_HANDLER_EXIT_DELAY_MS)
    F->>ES: CFE_ES_ExitApp(APP_ERROR)
    Note over F,ES: the call does not return for a task of the hosting application
    ES->>ES: delete the tasks of the application
```

## 6. Idiosyncrasies

| Topic | `Svc.FatalHandler` or documented behavior | `CfsFatalHandler` |
|---|---|---|
| Scope of the stop | `raise(SIGABRT)` and `exit(1)` end the cFS process | Only the hosting application ends |
| Core file | `raise(SIGABRT)` leaves a core file | None is written |
| FATAL ID trace | `Svc.FatalHandler` logs the ID with `Fw::Logger` | Written to the ES system log; separate from the FATAL event that `Svc.EventManager` queues, whose downlink within the exit delay is not assured |
| Calling task | cFE ES guide: the main task leaves its `CFE_ES_RunLoop` loop, cleans up, then calls `CFE_ES_ExitApp` | Called directly on the announcing task, main or child, with no clean-up first |
| Topology teardown | A normal shutdown runs `teardownTopology` on the main task before `CFE_ES_ExitApp` | The handler does not run it; the hosting application may start it on the main task when `CFE_ES_RunLoop` returns false, before ES deletes any task, and again from its task delete handler, after ES has deleted the child tasks and the main task |
| Returned ES exit | `CFE_ES_ExitApp` does not return for a task of an external application | Defensive path that cFE `c5fb2b4d` cannot reach; shown by unit test against a stub only. If it returns on a task of the hosting application, that task is held and never released, with any guarded-port lock it holds and, if it is a rate-group task, that rate group. The status of the hold delay is ignored, as in the hold loop of `CFE_ES_ExitApp`: if `OS_TaskDelay` fails, the hold is a busy loop at the priority of that task |
| FATAL on a task of another application | `Svc.FatalHandler` never returns to the announcing task | `CFE_ES_ExitApp` returns for a cFE core task, for example the ES background task running the hosting application's task delete handler; the handler then returns so that ES keeps running, and the hosting application is not stopped by that FATAL; the same holds for a task ES cannot resolve. By inspection of cFE `c5fb2b4d`: that core task is delayed 1000 ms, ES writes "Cannot Exit CORE Application" and returns (`cfe_es_api.c`), and the run status it set has no effect, as the ES application scan acts on external applications only (`cfe_es_apps.c`). This needs `FW_ASSERTIONS_ALWAYS_ABORT` off (the default); with it on, an assert on such a task ends the cFS process |
| `Os::Task` implementation | `Svc.FatalHandler` ends the process from any thread | Stops the application only when F Prime tasks are ES child tasks (`Os_Task_Cfs`); see Configuration and Setup |
| Recovery | The process ends | The application stays deleted. Restarting cFS brings it back, and so does the ES start-application command (`CFE_ES_START_APP_CC`); the ES restart-application command is rejected, the application record being deleted |

| Failure | Owner |
|---|---|
| ES never deletes the stopped application | cFE ES |
| Other tasks of the application run until ES deletes them | cFE ES |
| Code that continues after a FATAL announced on a task of another application | Hosting application |

## 7. Tests

Unit tests replace cFE and OSAL with stubs that record every call in order. The stubs leave the
handler by `longjmp`, which assumes that no object whose destructor does work is alive in the
handler at an ES or OSAL call (the `Fw::String` of the handler has a user-provided, empty destructor). Integration tests run in
the `fprime_cfs_reference` deployment (`test/int/test_fatal_handler.py`), where the
`FPrimeApp.FatalTrigger` command `TRIGGER_FATAL` raises a FATAL on the command dispatcher task.

| Test | Description | Requirements |
|---|---|---|
| `ExitRequested` | Each FATAL announcement requests ES exit once with `CFE_ES_RunStatus_APP_ERROR`. | REQ-CfsFatalHandler-001 |
| `TraceBeforeExit` | The FATAL trace line for the announced ID is written before the exit request. | REQ-CfsFatalHandler-002 |
| `ExitDelay` | The calling task is delayed 1000 ms once, between the trace and the exit request. | REQ-CfsFatalHandler-008 |
| `SysLogWriteFails` | A failed system-log write does not prevent the delay or the exit request. | REQ-CfsFatalHandler-001, REQ-CfsFatalHandler-008 |
| `ExitDelayFails` | A failed delay does not prevent the exit request. | REQ-CfsFatalHandler-001 |
| `ReturnedExitLogged` | Every returned ES exit writes the exit-failure line once, before any hold delay or return. | REQ-CfsFatalHandler-005 |
| `ReturnedExitHostingTask` | A returned exit on an external-application task repeats the 500 ms hold delay without returning, also when the delay fails. | REQ-CfsFatalHandler-006 |
| `ReturnedExitCoreTask` | A returned exit on a task of a core application returns to the caller. | REQ-CfsFatalHandler-009 |
| `ReturnedExitUnknownTask` | A returned exit on a task ES cannot resolve, or of an unknown type, returns to the caller. | REQ-CfsFatalHandler-009 |
| `test_fatal_stops_application` | A commanded FATAL on a child task makes ES delete the hosting application, with one FATAL trace line. | REQ-CfsFatalHandler-004, REQ-CfsFatalHandler-007; supporting, against cFE, for REQ-CfsFatalHandler-001, -002 and -008 |
| `test_fatal_event_reaches_ground` | The FATAL event reaches the ground before ES deletes the application. | None: purpose of the exit delay, not assured by design; reported as an expected failure, not an error, when the event is missing |
| `test_cfs_survives_fatal` | After the FATAL the cFS process and the `raw_commander` application still run. | REQ-CfsFatalHandler-003 |

Observed in the reference deployment (`FPrimeApp.fatalTrigger.TRIGGER_FATAL`, 4 runs): ES logged
`Application FPRIME_APP called CFE_ES_ExitApp` 1.0 s after the FATAL trace and
`Exit Application FPRIME_APP Completed.` within 2 s more; the FATAL event reached the ground; the cFS
process kept its process ID and `RAW_COMMANDER` kept sending. The FATAL event is not mirrored to EVS:
the handler runs inside the event's `Log` port call and does not return, so the text port that feeds
`FPrimeCfs.EvsMirror` is never called for it.

Observed in the CfsSysLog integration test (assertion commanded with `FPrimeApp.fatalTrigger.TRIGGER_ASSERT`
on the command dispatcher task): the same sequence as for the commanded FATAL, with the assertion text
on the cFS console and in the FATAL event but not in the system log, and no second assertion or FATAL
during the ES clean-up.

Observed once, with an assertion injected by a debugger into a task waiting on its queue (not a test of
this repository): a second FATAL was announced during the ES clean-up by that task, whose ES task record
was already deleted. `CFE_ES_ExitApp` returned for it after its 1000 ms delay, the handler wrote the
returned-exit line and returned (the unresolved-task case of section 6), and the clean-up completed. No
`FW_ASSERT` of flight code can be at that point of a queue wait.

Observed in the ES restart integration test of the reference deployment (`test/int/test_es_restart.py`):
after the exit ES has no record of the application, so `CFE_ES_RESTART_APP_CC` is rejected
(`GetAppIDByName failed. RC = 0xC4000002`) and `CFE_ES_START_APP_CC` loads and starts it again. Four
FATAL and start cycles left the number of OSAL objects of every type unchanged. A start is a new load of
the application only when the deployment is built without `STB_GNU_UNIQUE` symbols (`-fno-gnu-unique`,
set by this library's `CMakeLists.txt`): with them the dynamic loader keeps the shared object mapped and
the started application finds the static objects of the previous run still constructed.

Not shown by any test: a FATAL on the main task of the hosting application; the effect on ES of
`CFE_ES_ExitApp` returning on a core task (inspection, section 6); the liveness of each cFS application other than
`raw_commander` after the FATAL; the hold of REQ-CfsFatalHandler-006 against cFE (unit test with
a stub only, as cFE `c5fb2b4d` does not return from `CFE_ES_ExitApp` on an external-application
task).
