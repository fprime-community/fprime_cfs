# FPrimeCfs::TblPrmDb (Active Component)

## 1. Introduction

`TblPrmDb` is a parameter store for F Prime applications running as cFS apps. It serves the
same parameter get and set ports as `Svc::PrmDb`, so components connect to it unchanged, but
it keeps the parameters in a cFE Table Services table instead of a file. Loading, staging
and the back-up copy are left to cFE Table Services, and the Critical Data Store holds the
back-up copy. Of the `Svc::PrmDb` commands the component keeps `PRM_SAVE_FILE`, with the same
opcode, and removes `PRM_LOAD_FILE` (use TBL load, validate and activate; there is no merge)
and `PRM_COMMIT_STAGED` (use TBL activate).

> **`PRM_SAVE_FILE` exists to work around a cFE defect.** The stock cFS way to make the
> table survive a power-on reset is a TBL dump to `TABLE_FILE`. cFE cannot load its own dump:
> `CFE_TBL_WriteSnapshotToFile` clears only `sizeof(CFE_TBL_File_Hdr_t)` bytes of the combined
> file header, which leaves the reserved and offset fields of the table header uninitialized,
> and the loader rejects the file. Seen in cFE v7.0.1 and still present in nasa/cFE `main` at
> tag `v7.0.2-rc2-oss` (`7a319cd2`, 7 December 2026); no upstream issue was found.
> `PRM_SAVE_FILE` writes the same table file with every header field set. When cFE fixes the
> dump, a TBL dump to `TABLE_FILE` is the equivalent stock-cFS procedure and this command
> becomes a convenience.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| REQ-TblPrmDb-001 | The component shall return `VALID` and the stored value for a stored parameter ID. | Unit Test |
| REQ-TblPrmDb-002 | The component shall return `INVALID` and leave the buffer unmodified for an absent parameter ID. | Unit Test |
| REQ-TblPrmDb-003 | The component shall store a set parameter value in the active table, adding absent IDs. | Unit Test |
| REQ-TblPrmDb-004 | The component shall report each stored change to cFE Table Services as a table modification. | Unit Test |
| REQ-TblPrmDb-005 | The component shall register its parameter table as a critical table during initialization. | Unit Test |
| REQ-TblPrmDb-006 | The component shall load `TABLE_FILE` when registration recovers no table contents. | Unit Test |
| REQ-TblPrmDb-007 | The component shall load `TABLE_FILE`, emitting `RecoveredTableInvalid`, when recovered table contents violate Table 1. | Unit Test |
| REQ-TblPrmDb-008 | The component shall return a validation failure to Table Services for images violating Table 1. | Unit Test |
| REQ-TblPrmDb-009 | The component shall perform pending Table Services validations and activations on each schedule tick. | Unit Test |
| REQ-TblPrmDb-010 | The component shall serve values from a ground-activated table after its activation. | Integration Test |
| REQ-TblPrmDb-011 | The component shall emit `TableUpdated` for each ground-commanded table activation. | Unit Test |
| REQ-TblPrmDb-012 | The component shall serve, after a power-on reset, the values of a cFE table file of the table stored at `TABLE_FILE`. | Integration Test |
| REQ-TblPrmDb-013 | The component shall serve values set before a cFE processor reset after that reset. | Integration Test |
| REQ-TblPrmDb-014 | The component shall discard a set adding an ID to a full table, emitting `TableFull`. | Unit Test |
| REQ-TblPrmDb-015 | The component shall discard a set whose value exceeds `SLOT_VALUE_SIZE`, emitting `ValueTooLarge`. | Unit Test |
| REQ-TblPrmDb-016 | The component shall discard every set while no table is loaded, emitting `TableNotLoaded`. | Unit Test |
| REQ-TblPrmDb-017 | The component shall return `INVALID` for every get while no table is loaded. | Unit Test |
| REQ-TblPrmDb-018 | The component shall emit `TableServiceError` carrying each error status Table Services returns outside schedule ticks. | Unit Test |
| REQ-TblPrmDb-019 | The component shall emit one status-carrying `TableServiceError` per run of identical consecutive tick-call errors. | Unit Test |
| REQ-TblPrmDb-020 | The component shall emit `TableNotCritical` when Table Services registers the table without a critical copy. | Unit Test |
| REQ-TblPrmDb-021 | The component shall return whole prior or new values for gets concurrent with table changes. | Unit Test |
| REQ-TblPrmDb-022 | The component shall count each Table 2 event that Table 2 lists with a counter in that event's own telemetry channel. | Unit Test |
| REQ-TblPrmDb-023 | The component shall return each health ping with the key it received. | Unit Test |
| REQ-TblPrmDb-024 | The component build shall fail when the configured table exceeds the cFE double-buffered table size limit. | Inspection |
| REQ-TblPrmDb-025 | The component shall load an empty table when `TABLE_FILE` cannot be loaded. | Unit Test |
| REQ-TblPrmDb-026 | The component shall report the table state (not registered, not loaded, or the source of the served table) in telemetry on each change. | Unit Test |
| REQ-TblPrmDb-027 | The component shall emit `TableLoaded` carrying the source of the table loaded during initialization. | Unit Test |
| REQ-TblPrmDb-028 | The component shall, on `PRM_SAVE_FILE`, write the active table to `TABLE_FILE` as the cFE table file of Table 4. | Unit Test |
| REQ-TblPrmDb-029 | The component shall write `TABLE_FILE` only on `PRM_SAVE_FILE`. | Unit Test |
| REQ-TblPrmDb-030 | The component shall leave the previous `TABLE_FILE` unchanged when a `PRM_SAVE_FILE` fails. | Unit Test |
| REQ-TblPrmDb-031 | The component shall answer `PRM_SAVE_FILE` with `TableFileSaved` and an `OK` response, or with `TableFileSaveFailed` carrying the failed step and its status and an `EXECUTION_ERROR` response. | Unit Test |
| REQ-TblPrmDb-032 | The component shall serve, after a power-on reset, the values written by `PRM_SAVE_FILE`, with no ground change to the file. | Integration Test |

REQ-TblPrmDb-028 to REQ-TblPrmDb-032 exist because cFE Table Services cannot load its own table dump (section 1, section 7): they give the stock `PRM_SET`, `PRM_SAVE`, `PRM_SAVE_FILE` flow of `Svc::PrmDb` a file that survives a power-on reset.

Table 1: table image validation rules

| Rule | Check |
|---|---|
| V0 | Layout fields equal `SLOT_CAPACITY`, `SLOT_VALUE_SIZE` and the size of `FwPrmIdType`. |
| V1 | Used-slot count does not exceed `SLOT_CAPACITY`. |
| V2 | Each used slot's value size does not exceed `SLOT_VALUE_SIZE`. |
| V3 | No parameter ID appears in more than one used slot. |

Table 2: events

| Event | Severity | Counter |
|---|---|---|
| `TableUpdated` | `ACTIVITY_HI` | `TableUpdatedCount` |
| `TableFull` | `WARNING_HI` | `TableFullCount` |
| `ValueTooLarge` | `WARNING_HI` | `ValueTooLargeCount` |
| `TableNotLoaded` | `WARNING_HI` | `TableNotLoadedCount` |
| `TableServiceError` | `WARNING_HI` | `TableServiceErrorCount` |
| `TableNotCritical` | `WARNING_HI` | none: once per start |
| `RecoveredTableInvalid` | `WARNING_HI` | none: once per start |
| `TableLoaded` | `ACTIVITY_HI` | none: once per start; source is in `TableState` |
| `TableFileSaved` | `ACTIVITY_HI` | none: one per `PRM_SAVE_FILE`, whose response carries the result |
| `TableFileSaveFailed` | `WARNING_HI` | none: one per `PRM_SAVE_FILE`, whose response carries the result |

Table 3: constants

| Constant | Meaning |
|---|---|
| `TABLE_FILE` | Path of the table file loaded at initialization. `PRM_SAVE_FILE` writes this path; a TBL dump written to it is loaded only after the header correction of section 7. |
| `SLOT_CAPACITY` | Number of parameter slots in the table, set by the project. |
| `SLOT_VALUE_SIZE` | Largest serialized parameter value, in bytes, a slot holds, set by the project. |

No hardware I/O requirement applies: the component reaches storage only through cFE Table Services and, for `PRM_SAVE_FILE`, the OSAL file API. No runtime performance requirement is levied: the time of each Table Services call is set by the cFE platform and the configured table size, and is documented in section 7.

### External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| cFE Table Services API | `cfe_tbl.h`, cFE v7.0.1 (`c5fb2b4d`) | ICD | register, load, get-address, release-address, modified, get-status, validate and update calls and status codes |
| cFE File Services API | `cfe_fs.h`, cFE v7.0.1 (`c5fb2b4d`) | ICD | `CFE_FS_InitHeader`, `CFE_FS_WriteHeader` and the cFE file header written by `PRM_SAVE_FILE` |
| cFE table file header | `CFE_TBL_File_Hdr_t` and `cfe_tbl_passthru_codec.c`, cFE v7.0.1 (`c5fb2b4d`) | ICD | table header written by `PRM_SAVE_FILE` and read by the Table Services loader |
| cFE Executive Services API | `cfe_es.h`, cFE v7.0.1 (`c5fb2b4d`) | ICD | `CFE_ES_GetAppID`, `CFE_ES_GetAppName` |
| OSAL file API | `osapi-file.h`, OSAL of cFS v7.0.1 | ICD | `OS_OpenCreate`, `OS_write`, `OS_close`, `OS_rename`, `OS_remove` |
| F Prime parameter ports | `Fw/Prm/Prm.fpp`, F Prime `b9d46b64cf` | ICD | `Fw.PrmGet`, `Fw.PrmSet` |
| `Svc::PrmDb` | `Svc/PrmDb/PrmDb.fpp`, F Prime `b9d46b64cf` | Other | port interface replaced |

## 3. Design

The component is an active guarded store: `getPrm` runs in the caller's task under the component lock, and sets, pings, the housekeeping tick and `PRM_SAVE_FILE` are queued to the component's task, which makes every Table Services call after `setup` and every file call.

### 3.1. Component Diagram

```mermaid
flowchart LR
    consumers[Parameter consumers] -->|"getPrm : Fw.PrmGet (guarded)"| db[TblPrmDb]
    consumers -->|"setPrm : Fw.PrmSet (async)"| db
    rg[Rate group] -->|"run : Svc.Sched (async, drop)"| db
    health[Health] -->|"pingIn : Svc.Ping (async, drop)"| db
    db -->|"pingOut : Svc.Ping"| health
    db <-->|"CFE_TBL_* calls"| tbl[cFE Table Services]
```

Special ports: `logOut` (event), `logTextOut` (text event), `tlmOut` (telemetry), `timeCaller` (time get), `cmdIn`, `cmdRegOut` and `cmdResponseOut` (command).

### 3.2. Ports

| Name | Kind | Type | Purpose |
|---|---|---|---|
| `getPrm` | guarded input | `Fw.PrmGet` | Return a stored parameter value. |
| `setPrm` | async input, assert | `Fw.PrmSet` | Store a parameter value. |
| `run` | async input, drop | `Svc.Sched` | Perform pending Table Services work. |
| `pingIn` | async input, drop | `Svc.Ping` | Receive a health ping. |
| `pingOut` | output | `Svc.Ping` | Return the health ping. |

The component kind and the names, types and kinds of `getPrm`, `setPrm`, `pingIn` and `pingOut` are those of `Svc::PrmDb`, as are the command ports; `run` is the one added connection.

`getPrm` runs in the caller's task under the component lock. `setPrm`, `run` and `pingIn` run in the component's task, which takes the same lock, the guarded-port lock of the generated base class (`lock()` / `unLock()`), while it writes a slot and for the whole of an activation: release, update and obtain of the table address. After `setup`, every Table Services call is made from the component's task, which must be the main task or a cFE ES child task of the cFS application that called `setup` (the deployment selects `Os_Task_Cfs`); from any other task Table Services refuses the call and the component emits `TableServiceError`. The validation function is called by Table Services inside `CFE_TBL_Load` and `CFE_TBL_Validate`; it reads only the image it is passed, takes no lock and reads no component state.

### 3.3. State

| Member | Values | Meaning |
|---|---|---|
| `m_registered` | `false`, `true` | Table Services accepted the registration in `setup`. |
| `m_handle` | `CFE_TBL_Handle_t` | Handle of the registered table. |
| `m_table` | `nullptr`, address | Active table address held between ticks; `nullptr` means no table is loaded. |
| `m_contentsValid` | `false`, `true` | The active table passed Table 1. Initially `false`. Set `true` when the registration recovers contents that pass Table 1, by a load that succeeds in `setup`, or by a tick whose `CFE_TBL_Update` returns `CFE_SUCCESS`. Set `false` by `RecoveredTableInvalid`. |
| `m_source` | `TableState` | Source of the valid active table (`RECOVERED`, `FROM_FILE`, `EMPTY`, `FROM_GROUND`); set when `m_contentsValid` is set `true`. `setup` passes it to `TableLoaded` as the `TableSource` of the same name. |
| `m_tickErrorStatus[5]` | `CFE_Status_t` | Last error reported for each tick call (`GET_STATUS`, `VALIDATE`, `RELEASE_ADDRESS`, `UPDATE`, `TICK_GET_ADDRESS`), cleared when that call next returns no error. |
| `m_<Event>Count` (five) | `U32` | Count of each Table 2 event that has a channel; stops at 4294967295 and does not wrap. |

```mermaid
stateDiagram-v2
    [*] --> NotRegistered
    NotRegistered --> NotLoaded : setup registers the table
    NotLoaded --> Loaded : setup or tick obtains the address of a valid table
    Loaded --> NotLoaded : tick fails to obtain the table address
```

`Loaded` is reported in `TableState` as `RECOVERED`, `FROM_FILE`, `EMPTY` or `FROM_GROUND`. A recovered table that violates Table 1 is never served: when both loads in `setup` then fail, the component stays `NotLoaded`, and a tick obtains the address only after a ground activation.

### 3.4. Configuration and Setup

`TblPrmDbCfg.fpp`, overridden by the project, names and sizes the table:

```fpp
constant TBL_PRM_DB_TABLE_NAME = "PrmTbl"
constant TBL_PRM_DB_TABLE_FILE = "/cf/prm_tbl.tbl"
constant TBL_PRM_DB_SLOT_CAPACITY = 25
constant TBL_PRM_DB_SLOT_VALUE_SIZE = FW_PARAM_BUFFER_MAX_SIZE
```

`static_assert`s fail the build when `sizeof(TblPrmDbTable)` exceeds `CFE_PLATFORM_TBL_MAX_DBL_TABLE_SIZE` (from `cfe_platform_cfg.h`, on the application include path), `SLOT_CAPACITY` is 0, `SLOT_VALUE_SIZE` is 0 or exceeds `FW_PARAM_BUFFER_MAX_SIZE`, or `FwPrmIdType` is not 4 bytes. `setup` asserts at start-up when the table name exceeds `CFE_MISSION_TBL_MAX_NAME_LENGTH - 1` characters the file path exceeds `OS_MAX_PATH_LEN - 1` characters, or the file path followed by `.tmp` (the temporary file of `PRM_SAVE_FILE`) does; FPP string constants are not constant expressions.

| Quantity at the defaults | Bytes |
|---|---|
| Slot: `id` 4, `size` 4, `value` 506, pad 2 | 516 |
| Table: four `U32` fields and 25 slots | 12,916 |
| `CFE_PLATFORM_TBL_MAX_DBL_TABLE_SIZE` in the reference configuration | 16,384 |

The table also takes that many bytes of the Critical Data Store. At the default value size 31 slots fit; lower `SLOT_VALUE_SIZE` to hold more parameters. An application holds one `TblPrmDb` instance: the table name and file are per build, not per instance.

```fpp
instance prmDb: FPrimeCfs.TblPrmDb base id 0x0D00
```

The topology calls `prmDb.setup()` once, from a task of the cFS application, after the ports are connected, before the component's task is started, before any task that can call `getPrm` is started, and before `loadParameters()`, which completes before the component's task is started. `setup` registers the table as critical with the Table 1 validation function, loads valid recovered contents once more from the held address so that they can be dumped (section 7), loads `TABLE_FILE` unless valid contents were recovered (recovered contents whose address cannot be obtained are replaced like invalid ones, after a `TableServiceError`), loads an empty table (the layout fields of this build, `numUsed` of 0, all slots zero) from memory when that load fails, and obtains the table address. As with `Svc::PrmDb` and a missing parameter file, a start with no `TABLE_FILE` serves no parameters and accepts sets; the failed file load is reported by `TableServiceError`. `setup` emits `TableLoaded` with `m_source` when `m_contentsValid` is `true` at its end, whether or not the address was obtained.

A table file shorter than the table would leave part of the table unwritten, so `setup` treats `CFE_TBL_WARN_SHORT_FILE` and `CFE_TBL_WARN_PARTIAL_LOAD` from the file load as a failed load. The three layout fields lead the table, so a table written by a build with another slot capacity, slot value size or parameter ID size fails rule V0.

The validation function returns `CFE_SUCCESS` for a valid image and -1, -2, -3 or -4 for the first violated rule V0, V1, V2 or V3; Table Services reports the value in its validation event.

`TableServiceError` is emitted for a status of error severity (a negative `CFE_Status_t`) and, with call `LOAD`, for `CFE_TBL_WARN_SHORT_FILE` and `CFE_TBL_WARN_PARTIAL_LOAD` from the file load. Other information and warning statuses are not errors: `CFE_TBL_INFO_RECOVERED_TBL` and `CFE_TBL_WARN_NOT_CRITICAL` from the registration, and `CFE_TBL_INFO_UPDATED` from the address calls, are handled as this section and 3.5.3 describe.

Replacing `Svc::PrmDb` in a deployment:

1. Keep the instance active, with its queue size, stack size and priority, and connect `run` to a rate group without a hard deadline.
2. Replace `configure()` and `readParamFile()` with `setup()`.
3. Keep `PRM_SAVE_FILE`, connected as any command; replace `PRM_LOAD_FILE` and `PRM_COMMIT_STAGED` in sequences and procedures with the Table Services commands of section 1.
4. Select `Os_Task_Cfs`, so that the component's task is a cFE ES child task of the application.

### 3.5. Port Handlers

#### 3.5.1. getPrm

Any call is admitted. It returns `INVALID` when no table is loaded or the ID is in no used slot, and otherwise copies the slot value into the buffer and returns `VALID`. A `numUsed` above `SLOT_CAPACITY` or a `size` above `SLOT_VALUE_SIZE` read from the table is treated as absent data: the search stops at `SLOT_CAPACITY` and such a slot returns `INVALID`.

#### 3.5.2. setPrm

A call is admitted when a table is loaded, the value fits a slot, and the ID is stored or a slot is free; otherwise it emits the matching Table 2 event. It writes the slot in the active table and calls `CFE_TBL_Modified`, which recomputes the CRC of the whole table and rewrites its whole Critical Data Store copy in the component's task. When adding an ID it writes the slot before it increments `numUsed`, and it bounds `numUsed` and `size` read from the table as `getPrm` does. When `CFE_TBL_Modified` returns an error the value stays in the active table, is served, and is not in the Critical Data Store copy; the error is reported by `TableServiceError`. `CFE_TBL_Modified`, `CFE_TBL_Load` and `CFE_TBL_Update` do not return a failure to write the Critical Data Store copy: Table Services reports it in the cFE system log only.

#### 3.5.3. run

A call is admitted when the table is registered. It calls `CFE_TBL_GetStatus` and then:

1. For `CFE_TBL_INFO_VALIDATION_PENDING` it calls `CFE_TBL_Validate`, which runs the validation function on the loaded image, with the address held and without the lock.
2. For `CFE_TBL_INFO_UPDATE_PENDING` it takes the lock, sets `m_table` to `nullptr` and releases the address when one is held (a held address would keep locking the buffer the update makes inactive, and the next ground load would fail), calls `CFE_TBL_Update`, and when that returns `CFE_SUCCESS` sets `m_contentsValid` and `m_source` (`FROM_GROUND`). `CFE_TBL_INFO_NO_UPDATE_PENDING` and `CFE_TBL_INFO_TABLE_LOCKED` from that call leave the table unchanged and are not errors. It obtains the address again when `m_contentsValid` is `true`, then releases the lock.
3. Otherwise, when no address is held and `m_contentsValid` is `true`, it obtains the address under the lock.

With nothing pending a tick does not release the address, so a get during a tick is served. `TableUpdated` and the tick-call errors are emitted after the lock is released. Each step runs regardless of an earlier step's error, and each error is reported per REQ-019. A table is loaded after the tick only when an address is held.

#### 3.5.4. pingIn

Any call is admitted. It sends the received key on `pingOut`.

#### 3.5.5. PRM_SAVE_FILE

The command exists because cFE Table Services cannot load its own table dump (section 1, section 7). It is admitted when a table is loaded. It runs in the component's task, the only task that changes the table after `setup` (sets and activations), so the table it writes holds no half-written slot and it takes no lock: gets are served during the save. It is written only on this command: no set, tick or `PRM_SAVE` writes a file.

The steps, each of which is a `SaveStage` reported by `TableFileSaveFailed` with the status it returned:

| Step | Call | Fails when |
|---|---|---|
| `NO_TABLE` | none | No table is loaded; status 0. |
| `APP_NAME` | `CFE_ES_GetAppID`, `CFE_ES_GetAppName` | Either returns other than `CFE_SUCCESS`. The table is named `<application>.TABLE_NAME`, as Table Services registered it. |
| `OPEN` | `OS_OpenCreate` of `TABLE_FILE` followed by `.tmp`, created or truncated, write-only | It returns other than `OS_SUCCESS`. |
| `FILE_HEADER` | `CFE_FS_InitHeader` (description `Parameter table`, subtype `CFE_FS_SubType_TBL_IMG`), `CFE_FS_WriteHeader` | It returns other than the size of the cFE file header. |
| `TABLE_HEADER` | `OS_write` of the table header of Table 4 | It returns other than the size of the table header. |
| `TABLE_DATA` | `OS_write` of the active table | It returns other than the table size. |
| `CLOSE` | `OS_close` | It returns other than `OS_SUCCESS`. |
| `RENAME` | `OS_rename` of the temporary file to `TABLE_FILE` | It returns other than `OS_SUCCESS`. |

The table is written to the temporary file, on the same volume as `TABLE_FILE`, and the rename replaces `TABLE_FILE` only after the temporary file is complete and closed: a failed step leaves the previous `TABLE_FILE` as it was. After a failed step from `OPEN` on, the file is closed when open and the temporary file removed; the statuses of that clean-up are not reported, the failed step is. On success the command emits `TableFileSaved` with the table size and responds `OK`; on a failed step it emits `TableFileSaveFailed` and responds `EXECUTION_ERROR`. The save changes neither the table nor its Critical Data Store copy and makes no Table Services call.

## 4. Table Format

The table is one `TblPrmDbTable`, in the byte order of the flight processor. `static_assert`s on `sizeof` and `offsetof` fix the layout below. A table file is this table preceded by the cFE file header and table header, and names the table `<application>.` followed by `TABLE_NAME`.

Table 4: the table file `PRM_SAVE_FILE` writes. The numeric header fields are big-endian whatever the processor, as `CFE_FS_WriteHeader` writes them and as the cFE 7.0.1 Table Services loader (`CFE_TBL_DecodeHeadersFromFile` of the pass-through codec) reads them; the table header is written byte by byte and its field offsets are fixed by `static_assert`s on `CFE_TBL_File_Hdr_t`.

| Offset | Bytes | Field | Value |
|---|---|---|---|
| 0 | 64 | cFE file header (`CFE_FS_Header_t`) | Written by `CFE_FS_WriteHeader`: content type `cFE1`, subtype `CFE_FS_SubType_TBL_IMG` (8), length 64, spacecraft, processor and application IDs, time, description `Parameter table`. |
| 64 | 4 | `Reserved` | 0 |
| 68 | 4 | `Offset` | 0: the load starts at the first byte of the table. |
| 72 | 4 | `NumBytes` | `sizeof(TblPrmDbTable)`, big-endian. |
| 76 | `CFE_MISSION_TBL_MAX_FULL_NAME_LEN` | `TableName` | `<application>.TABLE_NAME`, zero-filled to the end of the field and of the header. |
| 76 + name field | `sizeof(TblPrmDbTable)` | Table | The active table, in the byte order of the flight processor. |


| Field | Type | Value |
|---|---|---|
| `slotCapacity` | `U32` | `SLOT_CAPACITY` of the build that wrote the table. |
| `slotValueSize` | `U32` | `SLOT_VALUE_SIZE` of that build. |
| `idSize` | `U32` | Size of `FwPrmIdType` in bytes in that build. |
| `numUsed` | `U32` | Number of used slots; slots `0` to `numUsed - 1` are used. |
| `slots` | `TblPrmDbSlot[SLOT_CAPACITY]` | Parameter slots. |

| `TblPrmDbSlot` field | Type | Value |
|---|---|---|
| `id` | `FwPrmIdType` | Parameter ID. |
| `size` | `U32` | Size of the serialized value in bytes, 0 to `SLOT_VALUE_SIZE`. |
| `value` | `U8[SLOT_VALUE_SIZE]` | Serialized value, as carried in `Fw.ParamBuffer`. |
| `pad` | `U8[0 to 3]` | Explicit padding to a multiple of 4 bytes. |

Unused slots, value bytes beyond `size` and padding are zero when written by the component and ignored when read.

## 5. Ground Interface

### 5.1. Commands

| Command | Opcode | Arguments | Action |
|---|---|---|---|
| `PRM_SAVE_FILE` | 0x00, as in `Svc::PrmDb` | none | Writes the active table to `TABLE_FILE` as a cFE table file (section 3.5.5), which `setup` loads at the next power-on start. |

`PRM_SAVE_FILE` is a workaround for the cFE table dump, whose file Table Services rejects as a load file (section 1, section 7). The table is loaded, validated, activated and dumped with the cFE Table Services commands, which this command does not change.

The flow for a parameter that must survive a power-on reset is that of `Svc::PrmDb`: `<PARAM>_PRM_SET`, `<PARAM>_PRM_SAVE`, then `PRM_SAVE_FILE`. The set of a `PRM_SAVE` is queued before the `PRM_SAVE_FILE` that follows it, so the file holds it.

### 5.2. Parameters

The component has no parameters.

### 5.3. Telemetry

| Channel | Type | Update | Meaning |
|---|---|---|---|
| `TableUpdatedCount` | `U32` | on change | Count of `TableUpdated` events. |
| `TableFullCount` | `U32` | on change | Count of `TableFull` events. |
| `ValueTooLargeCount` | `U32` | on change | Count of `ValueTooLarge` events. |
| `TableNotLoadedCount` | `U32` | on change | Count of `TableNotLoaded` events. |
| `TableServiceErrorCount` | `U32` | on change | Count of `TableServiceError` events. |
| `TableState` | `TableState` | on change | `NOT_REGISTERED`, `NOT_LOADED`, or the source of the served table: `RECOVERED`, `FROM_FILE`, `EMPTY`, `FROM_GROUND`; evaluated at the end of `setup` and of each tick (`NOT_LOADED` when no address is held), so the release inside an activation is not reported. |

### 5.4. Events

| Event | Severity | Arguments | Emitted when |
|---|---|---|---|
| `TableUpdated` | activity high | none | A ground-commanded activation replaced the active table. |
| `TableFull` | warning high | `id` | A set adding an ID found every slot used. |
| `ValueTooLarge` | warning high | `id`, `valueSize` | A set value exceeds `SLOT_VALUE_SIZE`. |
| `TableNotLoaded` | warning high | `id` | A set arrived while no table is loaded. |
| `TableServiceError` | warning high | `call`, `status` | The Table Services call `call` returned the negative `status`, or the file load returned a short-file or partial-load warning. |
| `TableLoaded` | activity high | `source` | `setup` loaded the table; `source` is `RECOVERED`, `FROM_FILE` or `EMPTY`. |
| `TableNotCritical` | warning high | none | The table registered without a Critical Data Store copy. |
| `RecoveredTableInvalid` | warning high | `rule` | Recovered contents violate the Table 1 rule `rule`. |
| `TableFileSaved` | activity high | `numBytes` | `PRM_SAVE_FILE` replaced `TABLE_FILE`; `numBytes` is the table size. |
| `TableFileSaveFailed` | warning high | `stage`, `status` | The `PRM_SAVE_FILE` step `stage` (section 3.5.5) returned `status`; the previous `TABLE_FILE` is unchanged. |

## 6. Example Uses

```mermaid
sequenceDiagram
    participant C as Component
    participant P as TblPrmDb
    participant T as cFE Table Services
    participant G as Ground
    C->>P: setPrm(id, value)
    P->>T: CFE_TBL_Modified
    Note over T: Critical Data Store copy refreshed
    G->>T: TBL LOAD, VALIDATE
    P->>T: run tick, CFE_TBL_GetStatus, CFE_TBL_Validate
    T->>P: validation function
    G->>T: TBL ACTIVATE
    P->>T: run tick, CFE_TBL_GetStatus, CFE_TBL_ReleaseAddress, CFE_TBL_Update
    T->>P: CFE_SUCCESS
    P->>T: CFE_TBL_GetAddress
    P->>G: TableUpdated event
    C->>P: getPrm(id) at the next application start
    P-->>C: VALID, activated value
```

## 7. Idiosyncrasies

| Behaviour | Consequence |
|---|---|
| Components read parameters only at start-up. | Values from a ground-activated table take effect in components after the application restarts. |
| A component's `PRM_SAVE` writes the value the component holds. | Between an activation and the application restart, a `PRM_SAVE` replaces the uploaded value of that parameter with the old one, in the table and its Critical Data Store copy. |
| An activation replaces the whole active table. | A `setPrm` made between the ground LOAD and ACTIVATE is lost at the activation. |
| Table Services copies a TBL dump of this table in its own task when the DUMP command arrives, without the component lock; only a dump-only table, which takes no loads, waits for the owner's tick. | A dump taken while a set is being stored can hold a half-written slot, which no Table 1 rule detects. Dump while no parameter save is in progress. |
| cFE 7.0.1 Table Services records no content size for a critical table it recovers from the Critical Data Store (`CFE_TBL_RestoreTableDataFromCDS`), and a TBL dump writes that many bytes: the dump of a recovered table fails with a write status of -40 and leaves a header-only file. | After a processor reset, `setup` loads the valid recovered contents once more with `CFE_TBL_Load` from the address it holds, which records the size. The table is registered double-buffered so that this load copies the held buffer into the table's other buffer; Table Services holds two buffers of the table size. When that load fails, `TableServiceError` reports call `RELOAD_RECOVERED`, the recovered contents are served, and they cannot be dumped until a table is activated from the ground. After every processor reset the Table Services registry therefore shows the table as last loaded from `Addr 0x...` at the reset time, with a file time of zero and the modified flag clear, and Table Services emits `Successfully loaded 'APP.PrmTbl' from 'Addr 0x...'`. |
| cFE 7.0.1 Table Services leaves the reserved and offset fields of the table header uninitialized in a dump file (`CFE_TBL_WriteSnapshotToFile` clears only part of the combined header). | A dump file is rejected when loaded (`CFE_TBL_ERR_PARTIAL_LOAD` or `CFE_TBL_ERR_FILE_TOO_LARGE`), and the component then starts with the empty table. **`PRM_SAVE_FILE` is the workaround**: it writes `TABLE_FILE` with both fields zero. The defect is still present in nasa/cFE `main` at tag `v7.0.2-rc2-oss` (`7a319cd2`, 7 December 2026) and no upstream issue was found. A dump is still usable: before it is stored as `TABLE_FILE`, the ground sets those two 4-byte fields, which follow the 64-byte cFE file header, to zero. When cFE initializes the whole header, a TBL dump to `TABLE_FILE` is the equivalent stock-cFS procedure and `PRM_SAVE_FILE` becomes a convenience. |
| A loaded image that fails validation stays in the Table Services working buffer. | A later TBL LOAD is refused with `Load already in progress` until ground sends TBL ABORT LOAD for the table, or a processor reset clears it. |
| `setPrm` reaches the Critical Data Store, not `TABLE_FILE`. | Set values survive a processor reset; they survive a power-on reset only after `PRM_SAVE_FILE`, or after the table is dumped to the path `TABLE_FILE` and the dump header is corrected as the row above describes. cFE turns a processor reset into a power-on reset when its processor reset count reaches the platform maximum, which clears the Critical Data Store. |
| `PRM_SAVE_FILE` writes the file in the component's task. | Queued sets, ticks and pings wait behind the file write, whose time is set by the file system and the table size; gets are served. |
| `PRM_SAVE_FILE` writes the active table, whatever its source. | After a ground activation it writes the activated table; values set and not yet stored (still queued) are not in it. |
| `PRM_SAVE_FILE` replaces `TABLE_FILE` with `OS_rename`. | The replacement is as atomic as the rename of the file system under `TABLE_FILE`. A reset between the write and the rename leaves the previous `TABLE_FILE` and a `.tmp` file beside it, which the next save overwrites. |
| The table header is written for the Table Services pass-through codec of cFE 7.0.1, the one a build without EDS uses. | A cFE build that packs table file headers with EDS was not tested with `PRM_SAVE_FILE`. |
| `TABLE_FILE` holds the table of one build. | A file written by a build with another slot capacity, slot value size or parameter ID size is refused at the next start (short file, or rule V0), and the component starts with the empty table. |
| Each stored set recomputes the table CRC and rewrites the whole Critical Data Store copy in the component's task. | The time to serve a set grows with the table size; queued sets, ticks and pings wait behind it, and `setPrm` callers do not. |
| A tick runs a pending validation or activation in the component's task. | Validation time grows with the square of `SLOT_CAPACITY` and an activation switches to the loaded buffer and rewrites the whole Critical Data Store copy; queued sets and pings wait behind it. Size the rate group and the queue for the configured capacity. |
| `getPrm` waits for the component lock. | A caller waits at most for one slot write or one activation (release, buffer switch, Critical Data Store rewrite, obtain), not for the CRC and Critical Data Store rewrite of a set, or a validation. |
| A `setPrm` that finds the queue full asserts, as in `Svc::PrmDb`; a dropped `run` tick defers pending Table Services work to the next tick, and a dropped ping is seen by the health component. | Size the queue for the largest burst of parameter saves at the configured table size. |
| A set is stored after the saving command completes, when the component's task reaches it, and a stored set emits no event. | A set is in the table and its Critical Data Store copy once the queue has drained; with no warning event, allow one rate-group period after the last `PRM_SAVE` before a dump or a commanded reset. |
| REQ-TblPrmDb-021 is verified by a threaded unit test, not a system test. | A deployment calls `getPrm` only during start-up, before any set can arrive, so a running system cannot place a get beside a set or an activation. |

| Out of scope | Owner |
|---|---|
| Loading, staging, dumping and the back-up copy of the table | cFE Table Services and its ground commands |
| Re-reading parameters into components after an activation | The deployment, by restarting the application |
| Byte-order conversion of table files | The ground table tooling |
| Building and installing an initial `TABLE_FILE` | The deployment; without one the component starts with an empty table, and the first `PRM_SAVE_FILE` creates it |

## 8. Tests

Unit tests link the component against stub implementations of the `CFE_TBL_*` calls it uses, as `FPrimeCfs/Os/Cfs/test/ut/stubs` does for Executive Services; the stubs return scripted statuses and hold the table buffer, and a stub `cfe.h` in the same directory supplies the cFE types, status codes and configuration limits the component uses. For `PRM_SAVE_FILE` the stubs also implement the Executive Services, File Services and OSAL file calls of section 3.5.5 on files held in memory, with a forced status for each call. The unit-test build sets `SLOT_VALUE_SIZE` below `FW_PARAM_BUFFER_MAX_SIZE` and `SLOT_CAPACITY` to 4 so that `ValueTooLarge` and `TableFull` can be reached. System tests (L-numbered) are defined in the plan `test/system/TblPrmDb/plan.json` of the reference deployment; REQ-TblPrmDb-024 is verified by inspection of the `static_assert`s.

| Test | Description | Requirements |
|---|---|---|
| L2-1 | Shows a table loaded, validated and activated from the ground is announced, stores a later set, and is served after the next restart. | REQ-TblPrmDb-010, REQ-TblPrmDb-011 |
| L3-1 | Shows a saved parameter value is served to its component after a cFE processor reset. | REQ-TblPrmDb-013 |
| L3-2 | Shows the latest of two saved values is served after a cFE processor reset. | REQ-TblPrmDb-013 |
| L3-3 | Shows values dumped to the table file are served after a power-on reset. | REQ-TblPrmDb-012 |
| L4-1 | Shows the last of 50 consecutive saves is served after a processor reset, with no Table Services error. | REQ-TblPrmDb-013 |
| L5-1 | Shows a ground image whose used-slot count exceeds the capacity is not activated. | REQ-TblPrmDb-008 |
| L5-2 | Shows a ground image holding one parameter ID in two used slots is not activated. | REQ-TblPrmDb-008 |
| L6-1 | Shows the component starts with an empty table when the table file is absent. | REQ-TblPrmDb-025 |
| L6-2 | Shows a truncated table file is not served and the empty table is loaded. | REQ-TblPrmDb-025 |
| L7-1 | Leaves an activated, dumped table that is served after a power-on reset. | REQ-TblPrmDb-010, REQ-TblPrmDb-011, REQ-TblPrmDb-012 |
| L8-1 | Shows a value saved with `PRM_SAVE_FILE` is served from the file after a power-on reset, with no ground change to the file. | REQ-TblPrmDb-012, REQ-TblPrmDb-032 |
| L8-2 | Shows a recovered table (after a processor reset) saved with `PRM_SAVE_FILE` is served from the file after a power-on reset. | REQ-TblPrmDb-032 |

### Unit-test list

| Test | Description | Requirements |
|---|---|---|
| GetStored | A get of a stored ID returns `VALID` and the stored bytes. | REQ-TblPrmDb-001 |
| GetAbsent | A get of an absent ID returns `INVALID` and leaves the buffer unmodified. | REQ-TblPrmDb-002 |
| SetNew | A set of an absent ID fills the first unused slot. | REQ-TblPrmDb-003 |
| SetExisting | A set of a stored ID replaces that slot's value and size. | REQ-TblPrmDb-003 |
| SetReportsModified | Each stored set makes one table-modified call; a discarded set makes none. | REQ-TblPrmDb-004 |
| SetupRegistersCritical | Setup registers the configured name and size with the critical option and validation function. | REQ-TblPrmDb-005 |
| SetupLoadsFile | Setup loads `TABLE_FILE` when nothing is recovered; state and event say `FROM_FILE`. | REQ-TblPrmDb-006, REQ-TblPrmDb-026, REQ-TblPrmDb-027 |
| SetupRecoveredValid | Valid recovered contents are served without a file load and loaded once more from their address; state and event say `RECOVERED`. | REQ-TblPrmDb-026, REQ-TblPrmDb-027 |
| SetupRecoveredInvalid | For each Table 1 rule, invalid recovered contents emit `RecoveredTableInvalid` and load the file. | REQ-TblPrmDb-007 |
| ValidationRules | The validation function returns each rule's code for its violation and success otherwise. | REQ-TblPrmDb-008 |
| TickNothingPending | A tick with nothing pending keeps the table address and serves gets. | REQ-TblPrmDb-009 |
| TickValidates | A tick with a validation pending validates the image and keeps serving the table. | REQ-TblPrmDb-009 |
| TickActivates | Each of two pending updates emits one `TableUpdated` and serves the new table as `FROM_GROUND`. | REQ-TblPrmDb-009, REQ-TblPrmDb-010, REQ-TblPrmDb-011, REQ-TblPrmDb-026 |
| SetTableFull | A set of a new ID into a full table is discarded with `TableFull`. | REQ-TblPrmDb-014 |
| SetValueTooLarge | A set larger than `SLOT_VALUE_SIZE` is discarded with `ValueTooLarge`. | REQ-TblPrmDb-015 |
| SetNotLoaded | A set with no table loaded is discarded with `TableNotLoaded`. | REQ-TblPrmDb-016 |
| GetNotLoaded | A get with no table loaded returns `INVALID`. | REQ-TblPrmDb-017 |
| SetupErrors | Each failing setup call emits `TableServiceError` with that call and status; recovered contents whose second load fails are still served. | REQ-TblPrmDb-018 |
| ModifiedError | A failing table-modified call emits `TableServiceError`; the value stays stored. | REQ-TblPrmDb-018 |
| ShortFileFallsBack | A short or partial file load is reported and the empty table is loaded. | REQ-TblPrmDb-018, REQ-TblPrmDb-025 |
| EmptyTableFallback | A failed file load loads the empty table, which then accepts sets; state says `EMPTY`. | REQ-TblPrmDb-025, REQ-TblPrmDb-026, REQ-TblPrmDb-027 |
| TickErrorThrottle | For each tick call, repeated identical errors emit one event with that status; a change emits another. | REQ-TblPrmDb-019 |
| NotCritical | A registration without a critical copy emits `TableNotCritical` and continues. | REQ-TblPrmDb-020 |
| ConcurrentGetSet | Getters in other tasks see only whole prior or new values during sets and activations. | REQ-TblPrmDb-021 |
| EventCounters | Each repeatable event increments its own counter channel by one. | REQ-TblPrmDb-022 |
| Ping | A ping is returned with the key it carried. | REQ-TblPrmDb-023 |
| StateTransitions | `TableState` is written once per change across registration failure, load and activation. | REQ-TblPrmDb-026 |
| ActivationFailureKeepsTable | A failed update is reported and the prior table is served again. | REQ-TblPrmDb-009, REQ-TblPrmDb-019 |
| TickAddressLost | A failed tick get-address reports `NOT_LOADED` and refuses gets and sets; the next tick restores service. | REQ-TblPrmDb-016, REQ-TblPrmDb-017, REQ-TblPrmDb-026 |
| SetupBothLoadsFail | With both loads failing, state is `NOT_LOADED` with no `TableLoaded`; an activation then serves. | REQ-TblPrmDb-016, REQ-TblPrmDb-017, REQ-TblPrmDb-026, REQ-TblPrmDb-027 |
| GetCorruptCounts | A used count or slot size above the limits, read from the table, is treated as absent data. | REQ-TblPrmDb-002, REQ-TblPrmDb-003 |
| UpdateInfoStatuses | Information statuses of the update leave the table served and emit no event. | REQ-TblPrmDb-009, REQ-TblPrmDb-019 |
| SaveFileWritesTableFile | `PRM_SAVE_FILE` writes the file of Table 4, compared byte for byte, emits `TableFileSaved` and responds `OK`; sets and ticks write no file; the table and its Critical Data Store copy are unchanged. | REQ-TblPrmDb-028, REQ-TblPrmDb-029, REQ-TblPrmDb-031 |
| SaveFileReplacesPrevious | The table is written to the temporary file and renamed: a save failing in the table write leaves the previous file and no temporary file, and the next save replaces the file. | REQ-TblPrmDb-030 |
| SaveFileFailures | For each step of section 3.5.5, with an error status and, for the three writes, a short write: `TableFileSaveFailed` carries the step and status, the response is `EXECUTION_ERROR`, the previous file is unchanged, no temporary file is left and the table is still served. | REQ-TblPrmDb-030, REQ-TblPrmDb-031 |

Component Development Checklist: [checklist.md](checklist.md)
