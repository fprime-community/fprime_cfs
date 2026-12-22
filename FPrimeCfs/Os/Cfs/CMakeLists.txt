####
# F Prime CMakeLists.txt:
#
# Registers the cFS implementations of the F Prime Os services:
#
#   Os_Task_Cfs               Os::Task on cFE ES child tasks
#   Os_File_Cfs               Os::File, Os::FileSystem and Os::Directory on the OSAL file system
#   Os_Mutex_Cfs              Os::Mutex and Os::ConditionVariable on OSAL mutexes and condition variables
#   Os_CountingSemaphore_Cfs  Os::CountingSemaphore on OSAL counting semaphores
#   Os_RawTime_Cfs            Os::RawTime on the OSAL monotonic clock
#   Os_Console_Cfs            Os::Console on OS_printf
#
# Each service is selected at compile time for the whole build. The configuration module of this library
# (config/FPrimeCfsConfig) chooses all six, so a project need not list them. To replace one, choose another
# implementation of the same service in the project's configuration module, which is registered later and wins:
#
#     register_fprime_config(... CHOOSES_IMPLEMENTATIONS Os_File_MyProject ...)
#
# An implementation already chosen earlier in the build (the platform's Os_File_Posix) cannot be chosen again:
# F Prime drops the repeated choice without a message.
#
####

# Helpers shared by the OSAL-backed implementations
register_fprime_module(
    Os_Cfs_Shared
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/Osal.cpp"
  HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/Osal.hpp"
  DEPENDS
    Fw_Types
)

register_os_implementation("Task" Cfs Fw_Logger)
register_os_implementation("File;FileSystem;Directory" Cfs Os_Cfs_Shared)
register_os_implementation("Mutex;ConditionVariable" Cfs Os_Cfs_Shared)
register_os_implementation("CountingSemaphore" Cfs Os_Cfs_Shared)
register_os_implementation("RawTime" Cfs Os_Cfs_Shared)
register_os_implementation("Console" Cfs Os_Cfs_Shared)

set(OS_CFS_IMPLEMENTATION_MODULES
    Os_Cfs_Shared
    Os_Task_Cfs_Implementation
    Os_File_Cfs_Implementation
    Os_Mutex_Cfs_Implementation
    Os_CountingSemaphore_Cfs_Implementation
    Os_RawTime_Cfs_Implementation
    Os_Console_Cfs_Implementation
)
foreach (OS_CFS_MODULE IN LISTS OS_CFS_IMPLEMENTATION_MODULES)
    if (TARGET core_api)
        # Building within a cFS mission build: use the real cFE core API, which includes OSAL
        target_link_libraries("${OS_CFS_MODULE}" PUBLIC core_api)
    else()
        # Standalone (unit test) build: use the cFE and OSAL stub headers in test/ut/stubs
        target_include_directories("${OS_CFS_MODULE}" PUBLIC "${CMAKE_CURRENT_LIST_DIR}/test/ut/stubs")
    endif()
endforeach()

### Unit Tests ###
register_fprime_ut(
    FPrimeCfs_Os_Cfs_Task_ut_exe
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfsTaskTestMain.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/stubs/CfeEsStubs.cpp"
  DEPENDS
    Fw_Types
    Fw_Time
    Fw_Logger
    Os
    Os_Task_Cfs_Implementation
)

register_fprime_ut(
    FPrimeCfs_Os_Cfs_Osal_ut_exe
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfsOsalTestMain.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfsFileTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfsFileSystemTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfsFileScenarioTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfsDirectoryTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfsSyncTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfsRawTimeTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfsConsoleTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/stubs/OsalStubs.cpp"
  DEPENDS
    Fw_Types
    Fw_Time
    Os
    Os_Cfs_Shared
    Os_File_Cfs_Implementation
    Os_Mutex_Cfs_Implementation
    Os_CountingSemaphore_Cfs_Implementation
    Os_RawTime_Cfs_Implementation
    Os_Console_Cfs_Implementation
)
# The suite runs in about a second; a hang is a failure
if (TARGET FPrimeCfs_Os_Cfs_Osal_ut_exe)
    # The file services scenario, also run on the real OSAL by the reference deployment
    target_compile_definitions(FPrimeCfs_Os_Cfs_Osal_ut_exe PRIVATE
        OSAL_FILE_SCENARIO="${CMAKE_CURRENT_LIST_DIR}/test/osal-file-scenario.txt")
endif()
if (TEST FPrimeCfs_Os_Cfs_Osal_ut_exe)
    set_tests_properties(FPrimeCfs_Os_Cfs_Osal_ut_exe PROPERTIES TIMEOUT 300)
endif()
