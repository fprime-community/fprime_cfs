# F Prime Os Services on the cFS OSAL

## 1. Introduction

This module provides F Prime `Os` interface implementations backed by the cFS
Operating System Abstraction Layer (OSAL). With them selected, F Prime files,
directories and file system calls resolve through the OSAL virtual file
systems (for example `/cf` and `/ram`), and F Prime mutexes, condition
variables and counting semaphores are OSAL objects that OSAL creates, names
and tracks. Raw time comes from the OSAL monotonic clock, console output goes
through the OSAL console. Each implementation is registered and selected at
compile time in the same way as the existing cFE ES task implementation
(section 4.1).

Exclusions:

| Item | Reason |
|---|---|
| `Os::Queue` on `OS_Queue*` | `OS_QueuePut` has no message priority and never blocks; OSAL reports no message count or high-water mark. The F Prime queue contract needs all four. F Prime queues keep the generic priority queue, whose mutex and two condition variables are OSAL objects under this module. |
| `Os::Cpu` | OSAL has no CPU usage call. |
| `Os::Memory` | `OS_HeapGetInfo` supplies free bytes only (and is not implemented on the POSIX OSAL); `Os::Memory::getUsage` must return used and total bytes. An OSAL-backed implementation could only ever return `ERROR`. |
| Calls on a closed file or directory; `pend` with a different mutex | Handled by the F Prime common `Os` layer before the implementation is called. |

Idiosyncrasies (behavior that differs from other F Prime `Os` implementations):

| Item | Behavior | Reason |
|---|---|---|
| `Os::File::open` with `OPEN_SYNC_WRITE` | Returns `NOT_SUPPORTED`; no file is opened or created (REQ-OSCFS-059). | OSAL has no synchronous-write flag. |
| `Os::File::flush` | Returns `OP_OK` without forcing data to the device (REQ-OSCFS-005). | OSAL has no file sync call. |
| Failed path call whose cause OSAL does not report | The implementation probes the path with `OS_stat`. A probe result that matches a probe row of Tables 1 to 3 selects that status; otherwise the generic error is returned. | The POSIX OSAL returns plain `OS_ERROR` for most path failures. |
| `DOESNT_EXIST` | Returned when `OS_stat` returns `OS_ERROR` for the path of a failed read-only file open, directory open, remove or rename, and from `getPathType`. On the POSIX OSAL that also covers a path below an unsearchable directory, a path through a file, and an I/O error, where core F Prime returns `NO_PERMISSION`, `NOT_DIR` or another status. A failed open in a creating mode returns `OTHER_ERROR` instead. | The POSIX `OS_stat` returns plain `OS_ERROR` for every `stat` failure. |
| `Os::FileSystem` working-directory calls | Return `NOT_SUPPORTED` (REQ-OSCFS-011). | OSAL has no working directory. |
| `pend` when the caller does not hold the mutex | Never reported as `ERROR_MUTEX_NOT_HELD`. On the POSIX OSAL the release fails and `pend` returns `ERROR_OTHER` (REQ-OSCFS-048); an OSAL port whose `OS_MutSemGive` does not fail for a non-owner waits instead. | OSAL does not expose mutex ownership. |
| `pend` with the mutex taken more than once | The POSIX OSAL mutex is recursive. `pend` releases one level, so the task waits while still holding the mutex and no other task can change the awaited state. The caller must hold the mutex exactly once. | OSAL does not expose the recursion depth. |
| Priority inheritance across `pend` and `notify` | The OSAL condition variable's own lock has no priority inheritance, unlike OSAL mutexes. A low-priority task preempted inside `notify` can delay a higher-priority task entering or leaving `pend`. | POSIX OSAL `OS_CondVarCreate` creates its lock with default attributes. |
| OSAL ports without condition variables | `Os_Mutex_Cfs` needs an OSAL port that implements `OS_CondVar*`: at the section 3 OSAL revision the POSIX, QNX and VxWorks RTP ports. The RTEMS and VxWorks kernel ports return `OS_ERR_NOT_IMPLEMENTED`, so every `Os::ConditionVariable`, and with it every F Prime queue, asserts at construction (REQ-OSCFS-027). Mutex and condition variable are one implementation and cannot be chosen separately. | Read from the OSAL build lists; not built for those ports. |
| `pend` and the OSAL condition variable's own lock | An OSAL condition variable waits on a lock private to it, not on the caller's mutex. `pend` bridges the two (section 4.4). A `pend` that returns `ERROR_OTHER` may return without holding the caller's mutex. | `OS_CondVarWait` takes no mutex argument. |
| Copies of an open `Os::File` | Share one OSAL handle and one position; closing one copy, or letting it go out of scope, closes the OSAL file for all. Every other copy then returns `NOT_OPENED` without an OSAL file call, also after OSAL issues the same id to a later file (REQ-OSCFS-066). The check and the OSAL call are separate steps: a copy closed by one task while another task is inside a call on a second copy is not protected. `Os::Directory` cannot be copied. | OSAL cannot duplicate a handle, and reuses ids. |
| `Os::File` read and write sizes | One call transfers at most `0x7FFFFFFE` bytes; larger sizes return `BAD_SIZE` (REQ-OSCFS-060). | OSAL returns the byte count in an `int32` and rejects sizes of `UINT32_MAX / 2` or more. |
| Files of 2 GiB or more | `seek`, `position` and `size` are correct only below 2 GiB; beyond it they return a wrong value or an error. `seek` and `preallocate` arguments outside that range return `BAD_SIZE`. | `OS_lseek` returns the offset in an `int32`. |
| `OPEN_APPEND` | The file is opened and positioned at its end once. A later `seek`, or another writer extending the file, means writes no longer go to the end. | OSAL has no append flag. |
| `Os::File::preallocate` on the POSIX OSAL | May return `OP_OK` without reserving space, for any failure of the host allocation (full device, file system without support, bad descriptor). | `OS_FileAllocate` at the section 3 OSAL revision treats every `posix_fallocate` result of zero or more as success, and that call reports failure as a positive number. |
| `Os::FileSystem::rename` returning `EXDEV_ERROR` | Decided by comparing the host mount points OSAL maps the two virtual mount points to (`OS_FS_GetPhysDriveName`), not devices. A rename between two mount points that fails for another reason (for example a missing destination directory) also returns `EXDEV_ERROR`; `moveFile` then tries copy and delete. When the cause is on the destination side the copy fails as well; when it is on the source side (for example a source directory that cannot be written) the copy can succeed and the delete fail, leaving the file at both paths with a failure status. Two virtual mount points mapped to one host directory never return it. | OSAL does not report the cause of a failed rename. |
| `Os::Directory::read` errors | An OSAL read error is reported as `NO_MORE_FILES`. | The POSIX OSAL returns `OS_ERROR` both at the end of the directory and on error. |
| `Os::FileSystem::getFreeSpace` on the POSIX OSAL | Totals may differ from core F Prime where the file system's block size and fragment size differ. | OSAL reports `f_bsize`; core F Prime uses `f_frsize`. |
| `removeDirectory` on a directory that is not empty | Returns `OTHER_ERROR`, not `NOT_EMPTY`. | The POSIX OSAL returns plain `OS_ERROR`, and `OS_stat` cannot tell whether a directory is empty. |
| `Os::File::open` failing with `OS_ERROR` on a path that exists, or in a creating mode | Returns `OTHER_ERROR`, never `NO_PERMISSION` or `NO_SPACE`. | The POSIX OSAL returns plain `OS_ERROR` and the probe cannot tell them apart. |
| `Os::RawTime` | Monotonic time since an arbitrary epoch, stored as U32 seconds and U32 nanoseconds; the `RawTimeSource` argument is ignored. `now` returns `OP_OVERFLOW` beyond U32 seconds (REQ-OSCFS-055), about 136 years of monotonic time. `getTimeInterval` truncates to microseconds. | OSAL has one monotonic clock. |
| `Os::Console` output | Written through `OS_printf`: asynchronous, dropped when the OSAL console buffer is full, and absent when OSAL printf is disabled. Long messages are split into pieces of `OS_BUFFER_SIZE - 1` characters, which other tasks' output may interleave. Output stops at the first null character within `size`; core F Prime writes all `size` characters. | `OS_printf` behavior. |
| Mutex, condition variable or counting semaphore constructed before OSAL initialization | Not supported; construction asserts under REQ-OSCFS-021, 027 and 050. A cFS application loaded by cFE ES is constructed after OSAL initialization. An application linked statically into the cFE core (`STATIC_APPLIST`) constructs its global objects before `OS_API_Init` and is therefore not supported. The same holds for a unit-test executable, which must initialize OSAL before any such object is constructed. Provisional, pending testing. | The OSAL object is created in the constructor. |
| OSAL object limits | The deployment's OSAL configuration must allow the objects of Table 5; a shortfall asserts under REQ-OSCFS-021, 027 and 050. The OSAL defaults (20 mutexes, 4 condition variables) are too small for an F Prime topology (section 4.6). | OSAL object tables are fixed size. |
| Destroying a mutex, condition variable or counting semaphore | The OSAL delete status is ignored. If OSAL refuses the delete (for example a mutex still held), the OSAL table entry stays in use; repeated occurrences exhaust the table and a later construction asserts. | At process exit OSAL may already be shut down. |

"F Prime contract" below means the behavior documented in the named `Os`
header at the F Prime revision of section 3.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| REQ-OSCFS-001 | `Os::File::open` shall open or create the file at an OSAL virtual path through OSAL. | Unit Test |
| REQ-OSCFS-002 | `Os::File::open` shall produce the Table 4 outcome for each mode, overwrite type and prior file state. | Unit Test |
| REQ-OSCFS-003 | `Os::File` read, write, seek, position and size shall meet the `Os/File.hpp` F Prime contract on an OSAL file, within the limits of REQ-OSCFS-060. | Unit Test |
| REQ-OSCFS-004 | `Os::File::preallocate` shall reserve the requested range through OSAL. | Unit Test |
| REQ-OSCFS-005 | `Os::File::flush` shall return `OP_OK`. | Unit Test |
| REQ-OSCFS-006 | `Os::File::close` shall release the OSAL file handle. | Unit Test |
| REQ-OSCFS-007 | Each failed OSAL file call shall return the `Os::File::Status` listed in Table 1. | Unit Test |
| REQ-OSCFS-008 | `Os::FileSystem::removeFile` shall remove the file through OSAL. | Unit Test |
| REQ-OSCFS-009 | `Os::FileSystem::getFreeSpace` shall report total and free bytes of the OSAL volume holding the path. | Unit Test |
| REQ-OSCFS-010 | `Os::FileSystem::getPathType` shall report file, directory or not existing through OSAL. | Unit Test |
| REQ-OSCFS-011 | `Os::FileSystem` working-directory calls shall return `NOT_SUPPORTED`. | Unit Test |
| REQ-OSCFS-012 | Each failed OSAL file system call shall return the `Os::FileSystem::Status` listed in Table 2. | Unit Test |
| REQ-OSCFS-013 | `Os::Directory::open` shall open the directory through OSAL, creating it when the mode requests. | Unit Test |
| REQ-OSCFS-014 | `Os::Directory::read` shall return the next entry name, excluding `.` and `..`. | Unit Test |
| REQ-OSCFS-015 | `Os::Directory::rewind` shall restart reading at the first entry. | Unit Test |
| REQ-OSCFS-016 | `Os::Directory::close` shall release the OSAL directory handle. | Unit Test |
| REQ-OSCFS-017 | Each failed OSAL directory call shall return the `Os::Directory::Status` listed in Table 3. | Unit Test |
| REQ-OSCFS-019 | Each `Os::Mutex` shall own one OSAL mutex with a name unique among OSAL mutexes. | Unit Test |
| REQ-OSCFS-020 | `Os::Mutex::take` and `release` shall lock and unlock the OSAL mutex. | Unit Test |
| REQ-OSCFS-021 | `Os::Mutex` shall assert when OSAL cannot create the mutex. | Unit Test |
| REQ-OSCFS-022 | `Os::Mutex` take and release shall return `ERROR_OTHER` when the OSAL call fails. | Unit Test |
| REQ-OSCFS-023 | Each `Os::ConditionVariable` shall own one OSAL condition variable with a name unique among OSAL condition variables. | Unit Test |
| REQ-OSCFS-024 | `pend` shall release the mutex, block until notified or woken spuriously, and return holding the mutex. | Unit Test |
| REQ-OSCFS-025 | A notification sent by a task that took the mutex after `pend` released it shall wake the pending task. | Unit Test |
| REQ-OSCFS-026 | `notify` shall wake exactly one of several pending tasks. | Unit Test |
| REQ-OSCFS-027 | `Os::ConditionVariable` shall assert when OSAL cannot create the condition variable. | Unit Test |
| REQ-OSCFS-028 | Each `Os::CountingSemaphore` shall own one OSAL counting semaphore with a name unique among OSAL counting semaphores and the requested initial count. | Unit Test |
| REQ-OSCFS-029 | `Os::CountingSemaphore` wait, timed wait, try-wait and post shall meet the `Os/CountingSemaphore.hpp` F Prime contract on the OSAL semaphore count. | Unit Test |
| REQ-OSCFS-030 | An expired timed wait and a try-wait at count zero shall each return `ERROR_TIMEOUT`. | Unit Test |
| REQ-OSCFS-031 | Destroying a mutex, condition variable or counting semaphore shall delete its OSAL object. | Unit Test |
| REQ-OSCFS-032 | `Os::RawTime::now` shall capture the current time from the OSAL monotonic clock. | Unit Test |
| REQ-OSCFS-033 | `Os::RawTime::getTimeInterval` shall return the absolute difference between two captured times. | Unit Test |
| REQ-OSCFS-034 | `Os::RawTime` shall serialize and deserialize a captured time without loss. | Unit Test |
| REQ-OSCFS-035 | `Os::RawTime::now` shall return `OTHER_ERROR` when the OSAL clock read fails. | Unit Test |
| REQ-OSCFS-036 | `Os::Console::writeMessage` shall write the message verbatim, including `%`, to the OSAL console, up to `size` characters or the first null character, and nothing for a null message. | Unit Test |
| REQ-OSCFS-038 | With every implementation of section 4.1 selected, the reference deployment shall pass its integration test suite (commands, events and telemetry through the GDS). | Integration Test |
| REQ-OSCFS-040 | `Os::FileSystem::removeDirectory` shall remove the directory through OSAL. | Unit Test |
| REQ-OSCFS-041 | `Os::FileSystem::rename` shall rename the path through OSAL. | Unit Test |
| REQ-OSCFS-042 | `Os::FileSystem::rename` shall return `EXDEV_ERROR` when the OSAL rename fails with `OS_ERROR`, the source exists, and OSAL maps the two paths to different host mount points. | Unit Test |
| REQ-OSCFS-043 | `Os::File::open` of a path that does not exist, in a mode that does not create, shall return `DOESNT_EXIST`. | Unit Test |
| REQ-OSCFS-044 | `Os::Directory::read` shall return `NO_MORE_FILES` when no entry remains. | Unit Test |
| REQ-OSCFS-045 | `Os::Directory::open` with `CREATE_EXCLUSIVE` shall return `ALREADY_EXISTS` when the path exists, as a directory or as a file. | Unit Test |
| REQ-OSCFS-046 | `Os::Directory::open` in a mode other than `CREATE_EXCLUSIVE` shall return `NOT_DIR` when the path is a file. | Unit Test |
| REQ-OSCFS-047 | `notifyAll` shall wake every pending task. | Unit Test |
| REQ-OSCFS-048 | `pend` shall return `ERROR_OTHER` when an OSAL call fails. | Unit Test |
| REQ-OSCFS-049 | `notify` and `notifyAll` shall assert when the OSAL call fails. | Unit Test |
| REQ-OSCFS-050 | `Os::CountingSemaphore` shall assert when OSAL cannot create the semaphore. | Unit Test |
| REQ-OSCFS-051 | `Os::CountingSemaphore` wait, timed wait, try-wait and post shall return `ERROR_OTHER` when the OSAL call fails. | Unit Test |
| REQ-OSCFS-052 | A timed wait shall round the interval up to whole milliseconds. | Unit Test |
| REQ-OSCFS-053 | A timed wait interval beyond the OSAL millisecond range shall return `ERROR_INVALID`. | Unit Test |
| REQ-OSCFS-055 | `Os::RawTime::now` shall return `OP_OVERFLOW`, keeping the previously captured time, when the OSAL clock value is negative, does not fit the stored U32 seconds, or has a nanosecond part of one second or more. | Unit Test |
| REQ-OSCFS-056 | `Os::RawTime` deserialization from a buffer shorter than 8 bytes shall return `Fw::FW_DESERIALIZE_BUFFER_EMPTY`. | Unit Test |
| REQ-OSCFS-057 | A console message longer than the OSAL print buffer shall be written in consecutive pieces. | Unit Test |
| REQ-OSCFS-059 | `Os::File::open` with `OPEN_SYNC_WRITE` shall return `NOT_SUPPORTED` without opening or creating a file. | Unit Test |
| REQ-OSCFS-060 | `Os::File` read and write of more than `0x7FFFFFFE` bytes, and seek or preallocate beyond the `int32` offset range, shall return `BAD_SIZE` without calling OSAL. | Unit Test |
| REQ-OSCFS-061 | When OSAL reports a generated object name as taken, construction shall retry with further names, up to one more attempt than the OSAL table for that object type holds. | Unit Test |
| REQ-OSCFS-062 | A failed `Os::File` position or size shall leave the result zero, and a failed `Os::FileSystem::getFreeSpace` shall leave its outputs unchanged. | Unit Test |
| REQ-OSCFS-063 | `Os::Directory::read` shall truncate an entry name to the caller's buffer and terminate it. | Unit Test |
| REQ-OSCFS-064 | `Os::RawTime::getTimeInterval` shall return `OP_OK` with the interval truncated to whole microseconds. | Unit Test |
| REQ-OSCFS-065 | `Os::RawTime` deserialization of a nanosecond part of one second or more shall return `Fw::FW_DESERIALIZE_FORMAT_ERROR`, keeping the previous time. | Unit Test |
| REQ-OSCFS-066 | After an `Os::File` is closed, every copy of it shall return `NOT_OPENED` from read, write, seek, preallocate, position and size without an OSAL file call, including after OSAL issues the same id to another file, and closing such a copy shall not close that other file. `NOT_OPENED` takes precedence over the `BAD_SIZE` of REQ-OSCFS-060. The same shall hold for a handle whose OSAL file was closed outside `Os::File`, once another `Os::File` occupies its OSAL table slot. | Unit Test |

Ids 018, 037, 054 and 058 were retired during requirements review and are not reused. Ids 060 and 061 were reused after the `Os::Memory` requirements that held them were removed before any implementation. REQ-OSCFS-039 (a file written to `/cf` appears in the cFS non-volatile directory) was retired: the reference topology has no component that writes a file, so it has no integration evidence; the path mapping is OSAL's own.

The POSIX OSAL reports most failures as plain `OS_ERROR` (missing file, no
space, no permission). Where a table row says "probe", the implementation asks
OSAL for the state of the path (`OS_stat`). A status other than the generic
error is returned only when the probe result matches a probe row of Tables 1
to 3. "Path missing (probe)" means `OS_stat` returned `OS_ERROR`; a probe that
fails with any other status explains nothing and gives the generic error.

**Table 1: OSAL file call result to `Os::File::Status`**

| OSAL result | Status |
|---|---|
| `OS_ERROR` from open in `OPEN_READ`, path missing (probe) | `DOESNT_EXIST` |
| `OS_ERROR` from open in a creating mode, path missing (probe) | `OTHER_ERROR` |
| `OS_ERROR` from open, path exists (probe) | `OTHER_ERROR` |
| `OS_ERR_NO_FREE_IDS` | `NO_MORE_RESOURCES` |
| `OS_FS_ERR_PATH_TOO_LONG`, `OS_FS_ERR_NAME_TOO_LONG`, `OS_FS_ERR_PATH_INVALID` | `INVALID_ARGUMENT` |
| `OS_ERR_INVALID_ID` | `NOT_OPENED` |
| `OS_INVALID_POINTER`, `OS_ERR_INVALID_SIZE`, `OS_ERR_INVALID_ARGUMENT` | `INVALID_ARGUMENT` |
| `OS_ERR_OPERATION_NOT_SUPPORTED`, `OS_ERR_NOT_IMPLEMENTED` | `NOT_SUPPORTED` |
| `OS_ERR_OUTPUT_TOO_LARGE` | `NO_SPACE` |
| a write call accepts zero bytes with no error | `NO_SPACE` |
| a write to a full volume on the POSIX OSAL (`OS_ERROR`, at once or after a short count) | `OTHER_ERROR`, with the bytes written (zero when the first call fails) |
| seek to an absolute offset, OSAL reports another position | `OTHER_ERROR` |
| `OPEN_CREATE` with `NO_OVERWRITE`, path exists as file or directory (probe before the OSAL call) | `FILE_EXISTS` |
| any other negative result | `OTHER_ERROR` |

**Table 2: OSAL file system call result to `Os::FileSystem::Status`**

| OSAL result | Status |
|---|---|
| `OS_ERROR` from remove or rename, path (rename: source) missing (probe); `OS_ERROR` from `OS_stat` in `getPathType` | `DOESNT_EXIST` |
| `OS_ERROR` from rename, source exists (probe), OSAL maps source and destination to different host mount points | `EXDEV_ERROR` |
| `OS_ERROR` from `removeDirectory`, path is a directory (probe) | `OTHER_ERROR` |
| `OS_ERROR` from `removeDirectory`, path is a file (probe) | `NOT_DIR` |
| `removeFile`, path is a directory (probe before the OSAL call, and again after `OS_ERROR`) | `IS_DIR` |
| `OS_ERR_NAME_NOT_FOUND` from `getFreeSpace` | `INVALID_PATH` |
| `getFreeSpace`, OSAL reports a block size of zero | `OTHER_ERROR` |
| `getFreeSpace`, byte count does not fit `FwSizeType` | `OVERFLOW_ERROR` |
| `OS_FS_ERR_PATH_TOO_LONG`, `OS_FS_ERR_NAME_TOO_LONG`, `OS_FS_ERR_PATH_INVALID` | `INVALID_PATH` |
| `OS_INVALID_POINTER` | `INVALID_PATH` |
| `OS_ERR_OPERATION_NOT_SUPPORTED`, `OS_ERR_NOT_IMPLEMENTED` | `NOT_SUPPORTED` |
| any other negative result | `OTHER_ERROR` |

**Table 3: OSAL directory call result to `Os::Directory::Status`**

| OSAL result | Status |
|---|---|
| `OS_ERROR` from open without create, path missing (probe) | `DOESNT_EXIST` |
| `OS_ERROR` from create, path missing (probe) | `OTHER_ERROR` |
| `OS_ERROR` from open, path is a file (probe) | `NOT_DIR` |
| `CREATE_EXCLUSIVE`, path exists as directory or file (probe before the OSAL call) | `ALREADY_EXISTS` |
| `OS_ERROR` from create with `CREATE_IF_MISSING`, path is a directory (probe) | not a failure; the directory is opened |
| `OS_ERROR` from read (end of directory or read error) | `NO_MORE_FILES` |
| `OS_ERR_NO_FREE_IDS` | `FILE_LIMIT` |
| `OS_ERR_INVALID_ID` | `BAD_DESCRIPTOR` |
| `OS_FS_ERR_PATH_TOO_LONG`, `OS_FS_ERR_NAME_TOO_LONG`, `OS_FS_ERR_PATH_INVALID` | `OTHER_ERROR` |
| `OS_ERR_OPERATION_NOT_SUPPORTED`, `OS_ERR_NOT_IMPLEMENTED` | `NOT_SUPPORTED` |
| any other negative result | `OTHER_ERROR` |

**Table 4: `Os::File::open` outcomes**

| Mode | Overwrite | File exists | Status | Content after open | Position |
|---|---|---|---|---|---|
| `OPEN_READ` | any | yes | `OP_OK` | unchanged | 0 |
| `OPEN_READ` | any | no | `DOESNT_EXIST` | not created | - |
| `OPEN_CREATE` | `OVERWRITE` | yes | `OP_OK` | empty | 0 |
| `OPEN_CREATE` | `NO_OVERWRITE` | yes | `FILE_EXISTS` | unchanged | - |
| `OPEN_CREATE` | any | no | `OP_OK` | empty, created | 0 |
| `OPEN_WRITE` | any | yes | `OP_OK` | unchanged | 0 |
| `OPEN_WRITE` | any | no | `OP_OK` | empty, created | 0 |
| `OPEN_SYNC_WRITE` | any | yes | `NOT_SUPPORTED` | unchanged | - |
| `OPEN_SYNC_WRITE` | any | no | `NOT_SUPPORTED` | not created | - |
| `OPEN_APPEND` | any | yes | `OP_OK` | unchanged | end of file |
| `OPEN_APPEND` | any | no | `OP_OK` | empty, created | 0 |

A directory at the path gives `FILE_EXISTS` for `OPEN_CREATE` with
`NO_OVERWRITE`, `NOT_SUPPORTED` for `OPEN_SYNC_WRITE` and `OTHER_ERROR` for the
other creating and writing modes. `OPEN_READ` returns `OP_OK` on the POSIX
OSAL, and every read of the handle then fails with `OTHER_ERROR`.

**Table 5: OSAL objects used**

| F Prime object | OSAL objects |
|---|---|
| `Os::Mutex` | 1 mutex |
| `Os::ConditionVariable` | 1 condition variable |
| `Os::CountingSemaphore` | 1 counting semaphore |
| `Os::Queue` (generic priority queue) | 1 mutex, 2 condition variables |
| `Os::Task` (each active component, plus the one F Prime creates for the task that first calls `Os::Task::getSingleton`) | 1 mutex |
| F Prime framework (static: task registry, queue registry) | 2 mutexes |
| Autocoded component base with guarded ports or with parameters, telemetry or time access that the autocoder protects | 1 mutex each, in addition to mutexes declared in component source |
| open `Os::File` | 1 open file |
| open `Os::Directory` | 1 open directory |

Minimum OSAL configuration: `OSAL_CONFIG_MAX_CONDVARS` at least 2 x queues +
condition variables; `OSAL_CONFIG_MAX_MUTEXES` at least 2 + tasks + queues +
mutexes; `OSAL_CONFIG_MAX_COUNT_SEMAPHORES`, `OSAL_CONFIG_MAX_NUM_OPEN_FILES`
and `OSAL_CONFIG_MAX_NUM_OPEN_DIRS` at least the counting semaphores, open
files and open directories in use at once. Count mutexes in the running system, not
in source: in the reference deployment 14 of the 27 F Prime mutexes are plain
`Os::Mutex` members, 11 of them in autocoded component bases. The counts hold
for the F Prime revision of section 3.

## 3. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| NASA OSAL API (`osal/src/os/inc/osapi-*.h`) | nasa/osal commit `d2d877a6` (reference pin) | Standard | OSAL calls, return codes, name and path limits |
| F Prime `Os` interfaces (`Os/*.hpp`) | nasa/fprime commit `6d76adb952` (reference pin, the revision this library builds against) | Standard | interface contracts and status enumerations |

## 4. Design

### 4.1 Structure and selection

Each service is a class `Os::Cfs::<Service>::Cfs<Service>` that implements the
matching `Os::<Service>Interface`. `selection/<Service>Selection.hpp` names it
`Os::Selected::<Service>`; F Prime installs that header as
`config/<Service>Selection.hpp` when the implementation is chosen, so the
choice is made at compile time with no virtual dispatch through a delegate.

| CMake implementation | Services | F Prime alternative |
|---|---|---|
| `Os_File_Cfs` | `File`, `FileSystem`, `Directory` | `Os_File_Posix` |
| `Os_Mutex_Cfs` | `Mutex`, `ConditionVariable` | `Os_Mutex_Posix` |
| `Os_CountingSemaphore_Cfs` | `CountingSemaphore` | `Os_CountingSemaphore_Posix` |
| `Os_RawTime_Cfs` | `RawTime` | `Os_RawTime_Posix` |
| `Os_Console_Cfs` | `Console` | `Os_Console_Posix` |

The configuration module of this library (`config/FPrimeCfsConfig`) chooses
all five and `Os_Task_Cfs`, so a project using the library gets them without
listing them. A project replaces one by choosing another implementation of
the same services in its own configuration module: project configuration is
registered after library configuration and the last choice wins. The
replacement must be an implementation not chosen earlier in the build, such
as a project's own or `Os_File_Stub`. Choosing the platform's implementation
again (`Os_File_Posix` on Linux) is silently ignored, because F Prime removes
a repeated choice and keeps the first.

The groups follow F Prime's own (`Os_File_Posix`, `Os_Mutex_Posix`). Each is
registered separately; only the combination of all five, with `Os_Task_Cfs`,
has been run. `Os::Queue` stays on `Os_Generic_PriorityQueue`.

The implementation headers include no OSAL header, because they are visible to
every module that uses the `Os` layer. OSAL object ids are stored as `U32`
(`OS_ObjectIdToInteger`), and only the `.cpp` files include `osapi.h`, through
`Osal.hpp`. `Os_Cfs_Shared` (`Osal.cpp`) holds the two helpers shared by the
services: the `OS_stat` path probe and the OSAL object name generator.

In a cFS mission build the modules link `core_api` for the OSAL headers. In a
standalone unit-test build they compile against the stub headers in
`test/ut/stubs`.

### 4.2 Files, directories and file system

- OSAL status codes map through one `map_status` function per service
  (Tables 1 to 3). Only `OS_ERROR`, which carries no cause, leads to a probe.
- The probe (`probePath`) calls `OS_stat` once and yields `MISSING`
  (`OS_ERROR`), `FILE`, `DIRECTORY` or `UNKNOWN` (any other failure). `UNKNOWN`
  always leads to the generic error.
- Exclusive creation (`OPEN_CREATE` with `NO_OVERWRITE`, `CREATE_EXCLUSIVE`)
  and `removeFile` probe before the OSAL call, because `OS_OpenCreate` and the
  POSIX `OS_mkdir` have no exclusive mode, and the POSIX `OS_remove` also
  removes an empty directory. The check and the call are not atomic; two tasks
  creating the same path exclusively may both succeed.
- `OPEN_APPEND` opens and then seeks to the end; if the seek fails the file is
  closed and the seek status returned.
- `read` with `WAIT`, and `write` with either wait type, repeat a short
  transfer until the size is met, the end of file is reached or a call fails;
  the loop is bounded by the requested size because each pass must transfer
  at least one byte. A write
  that makes no progress returns `NO_SPACE`.
- `size` seeks to the end and restores the position.
- A file handle holds the OSAL id and the use count of the OSAL open-file
  table slot the id maps to (`OS_ObjectIdToArrayIndex`). `open` advances the
  slot's count and records it; `close` advances it again by compare-and-swap
  and calls `OS_close` only when it did. Every other operation first compares the
  handle's count with the slot's, so a copy of a closed handle is rejected
  even when OSAL has issued its id again, and a handle whose OSAL file was
  closed outside `Os::File` (for example by `OS_CloseAllFiles`) is rejected
  once another `Os::File` is opened in its slot; until then OSAL rejects its
  id, unless OSAL has issued that exact id again (about 65535 opens later) to
  a file opened outside `Os::File`, which the handle would then act on. The counts are one `U32` per `OS_MAX_NUM_OPEN_FILES` slot in each loaded
  image of this library; a handle is only compared with the counts of its own
  image.
- `rename` reports `EXDEV_ERROR` only after the OSAL rename fails with
  `OS_ERROR`, the probe finds the source (a missing source is `DOESNT_EXIST`,
  a failed probe the generic error), and `OS_FS_GetPhysDriveName` succeeds for
  both paths with different results. That call returns the host mount point
  of the OSAL virtual mount point prefixing the path. `Os::FileSystem::moveFile` then falls back to copy and delete.
- `getFreeSpace` multiplies `OS_statvfs_t` block counts by the block size and
  returns `OVERFLOW_ERROR` rather than wrap.
- `Os::Directory::read` skips `.` and `..` with a bounded number of OSAL reads
  per call.

### 4.3 Mutex and counting semaphore

The constructor creates the OSAL object and asserts on failure; the destructor
deletes it and ignores the status, since at process exit OSAL may already be
shut down. Names are `FpMut_`, `FpCnd_` or `FpSem_` followed by eight hex
digits from one process-wide atomic counter, which fits `OS_MAX_API_NAME`
(20). If OSAL reports the name taken (another image of this library in the
same process, whose counter also starts at zero), creation is tried again with
the next name. The attempts are bounded by the OSAL table size for the object
type plus one: at most that many names can be taken, so a free one is among
them unless the table is full, which asserts.

OSAL mutexes are recursive on the POSIX OSAL. Nothing in this module relies
on it, and `pend` requires the mutex to be held exactly once (section 4.4).
`tryWait` is `OS_CountSemTimedWait` with a zero timeout.

### 4.4 Condition variable

An OSAL condition variable carries its own lock: `OS_CondVarWait` must be
called with that lock held, releases it while waiting and holds it again on
return. F Prime's `pend(mutex)` instead names the caller's mutex. `pend` is:

1. `OS_CondVarLock` (caller still holds `mutex`)
2. `mutex.release()`
3. `OS_CondVarWait`
4. `OS_CondVarUnlock`
5. `mutex.take()`

`notify` and `notifyAll` are `OS_CondVarLock`, signal or broadcast,
`OS_CondVarUnlock`.

The argument below assumes that the awaited state is changed only while
holding `mutex`, that the waiter holds `mutex` exactly once, and that the OSAL
port implements condition variables with an atomic wait.

No wakeup is lost: a notifier that changes the awaited state under `mutex`
can only do so after step 2, when the waiter already holds the internal lock;
its `notify` then blocks on that lock until the waiter is inside
`OS_CondVarWait`. This holds whether the notifier calls `notify` while holding
`mutex` or after releasing it. The lock order is always `mutex` then internal lock (the
waiter drops the internal lock in step 4 before step 5), so a notifier that
calls `notify` while holding `mutex` cannot deadlock with a waiter.

Spurious wakeups are possible, as with any condition variable; F Prime callers
re-check their predicate.

### 4.5 Raw time and console

`now` reads `OS_GetMonotonicTime` and stores whole seconds and nanoseconds.
The serialized form is the two `U32` values, 8 bytes, whatever
`FW_RAW_TIME_SERIALIZATION_MAX_SIZE` is configured to (at least 8).
`getTimeInterval` subtracts the earlier from the later time; with U32 seconds
stored the difference always fits `Fw::TimeInterval`, so it returns `OP_OK`.
A `RawTime` on which `now` never succeeded holds zero. `getDiffUsec` is the
F Prime default built on `getTimeInterval` and returns `OP_OVERFLOW` for
differences above about 4294 seconds, as in core F Prime.

`writeMessage` prints the message with `OS_printf("%.*s", piece, ...)`, so
`%` in the message is never interpreted and nothing is read past `size`. It
repeats for each piece of `OS_BUFFER_SIZE - 1` characters of a longer message
and stops at the first null character, where `OS_printf` would stop.

### 4.6 OSAL object limits

Table 5 gives the OSAL objects per F Prime object. These limits are shared by
every cFS application in the process, so add the F Prime need to what cFE and
the other applications use.

The reference deployment (`fprime_cfs_reference`), with every implementation
of section 4.1 selected, uses 48 OSAL mutexes (31 created by F Prime, 17 by
cFE and the other applications), 14 condition variables (all F Prime: 7
queues, one of them of the `FPrimeCfs.TblPrmDb` instance) and no F Prime
counting semaphore. These counts were read from the
OSAL object tables of a running reference deployment, where F Prime objects
are the ones named `FpMut_`, `FpCnd_` and `FpSem_`. With
the OSAL defaults of 20 mutexes and 4 condition variables it asserts while
loading the application. A deployment that selects `Os_Mutex_Cfs` must
therefore set `OSAL_CONFIG_MAX_MUTEXES` and `OSAL_CONFIG_MAX_CONDVARS` in its
`default_osconfig.cmake`. The reference needs one companion change that is
not in this repository: `fprime_cfs_reference` sets the limits to 128 and 64
in `fprime_cfs_reference_defs/default_osconfig.cmake`. REQ-OSCFS-038 is
verified with it applied.

### 4.7 Unit testing

`test/ut/stubs/OsalStubs.cpp` is an in-memory fake of the OSAL calls used,
modeled on the POSIX OSAL (for example `OS_mkdir` succeeds on an existing
directory, `OS_DirectoryRead` returns `OS_ERROR` at the end, a directory opens
read-only as a file and its reads fail, a file id is allocated before the file
is created, access modes are enforced, and a path outside `/cf` and `/ram`
returns `OS_FS_ERR_PATH_INVALID`). A file id is the stream object type and a
16 bit serial, issued again after the serial wraps, and maps to a table slot as
in OSAL. It does not model the console buffer
dropping output. Its blocking calls
give up after 10 s, so a lost wake-up fails a test instead of hanging it, and
the test has a CTest timeout. It offers
failure injection per call, object limits and call counts. The tests
instantiate the `Cfs<Service>` classes directly, because a unit-test build
selects F Prime's `Os::Ut` wrappers for `Os::<Service>`.

The real OSAL is exercised by the reference deployment. Its topology uses
mutexes, condition variables, raw time and the console, and, through
`Svc.FileManager` and the test-support component `FPrimeApp::OsalProbe`, files,
directories and the file system; it uses no counting semaphore.

The fake and the POSIX OSAL are held to the same file, directory and file
system results by one scenario file, `test/osal-file-scenario.txt`: single
`Os::File`, `Os::Directory` and `Os::FileSystem` calls, each with the result
recorded on the POSIX OSAL of the running reference deployment (`/cf` on
ext4, `/ram` on tmpfs). The integration test
`test/int/test_osal_file_services.py` of `fprime_cfs_reference` runs the file
on the running system; `test/ut/CfsFileScenarioTests.cpp` runs it on the fake,
through `Os::File`, `Os::Directory` and `Os::FileSystem` bound to the
`Cfs<Service>` classes. A difference fails the one or the other. The scenario
covers every open mode, read, write, seek, size and position, directory
creation, listing, rewind and removal, rename and move within a volume and
between `/cf` and `/ram`, copy, append, removal, sizes, path types and the
`OS_stat` probe results of Tables 1 to 3. It does not cover a full volume,
permissions, or `preallocate`.

## 5. Decisions

| Decision | Reason |
|---|---|
| Probe results that explain a failure directly (`DOESNT_EXIST`, `NOT_DIR`, `IS_DIR`, `ALREADY_EXISTS`) and `EXDEV_ERROR` from the volume comparison are returned; every other unexplained failure is the generic error. | Ruling: probe with `OS_stat`, generic error when the probe explains nothing. `EXDEV_ERROR` is kept because core F Prime `moveFile` depends on it to move between `/cf` and `/ram`. |
| `Os::Memory` excluded. | `OS_HeapGetInfo` has no used or total bytes. |
| `Os::Queue` excluded. | OSAL queues lack priority, blocking send and depth reporting. |
| Construction before OSAL initialization asserts (provisional). | The OSAL object is created in the constructor, matching the F Prime POSIX implementation; deferring creation to first use would need a lock that does not yet exist. |
| OSAL ids stored as `U32`, OSAL headers kept out of the implementation headers. | The headers are compiled into every `Os` user; OSAL's C headers use constructs that do not compile cleanly as C++ everywhere. |
| `REQ-OSCFS-055` moved from `getTimeInterval` to `now`. | With U32 seconds stored, a difference always fits `Fw::TimeInterval`; the only overflow of this implementation's own code is a clock value beyond U32 seconds (the inherited `getDiffUsec` keeps its own). |
| Console output stops at the first null character. | `OS_printf` formats a C string; splitting at nulls and writing the rest would print text the caller's string never contained as one message. |
| Name creation attempts are bounded by the OSAL table size plus one, not a small constant. | Two F Prime applications in one cFS process each count from zero; a constant bound would assert in the second one. |
| `EXDEV_ERROR` needs a source the probe finds. | Ruling: generic error when the probe explains nothing. |
| Copies of a closed `Os::File` are rejected through a use count per OSAL file slot. | F Prime's interface allows copying a file; OSAL reuses ids, so without the count a stale copy would read or write an unrelated file. Deleting the copy operations was rejected because the F Prime `Os::File` wrapper copies its implementation. |
| `preallocate` is limited to the `int32` offset range. | Positions beyond it cannot be reported by `OS_lseek`, the limit `seek` already has. |
| REQ-OSCFS-039 retired. | No component of the reference topology writes a file, so the requirement had no evidence; adding one is outside this change. |
