####
# fprime_cfs library configuration overrides.
#
# Overrides the fprime default ComCfg.fpp to add the cFS command function code
# to ComCfg.FrameContext so it can be carried through the framer chain to
# FPrimeCfs.CfsCmdFramer. Projects overriding ComCfg.fpp themselves must
# carry this field forward.
#
# Overrides the fprime default FpConfig.fpp to add TimeBase.TB_CFS_TIME, the time base
# FPrimeCfs.CfsSystemTime reports: cFE spacecraft time, in seconds since the cFE mission
# epoch. Projects overriding FpConfig.fpp themselves must carry this constant forward.
#
# Adds CfsSysLogCfg.hpp, the configuration of FPrimeCfs/CfsSysLog.
#
# Chooses the cFS implementations of the F Prime Os services (FPrimeCfs/Os/Cfs), so a project using this library
# runs on cFE ES child tasks and OSAL without listing them. A project replaces a choice by choosing another
# implementation of the same service in its own configuration module: the last choice wins. The other
# implementation must not have been chosen earlier in the build: F Prime drops a repeated choice, so choosing the
# platform's own again (e.g. Os_File_Posix on Linux) is silently ignored.
#
# Chosen in a cFS mission build only. The standalone (unit test) build of this library has no cFE or OSAL to link
# and keeps the implementations of its platform.
####
set(FPRIME_CFS_OS_CHOICES)
if (TARGET core_api)
    set(FPRIME_CFS_OS_CHOICES
        CHOOSES_IMPLEMENTATIONS
            Os_Task_Cfs
            Os_File_Cfs
            Os_Mutex_Cfs
            Os_CountingSemaphore_Cfs
            Os_RawTime_Cfs
            Os_Console_Cfs
    )
endif()
register_fprime_config(
    CONFIGURATION_OVERRIDES
        "${CMAKE_CURRENT_LIST_DIR}/ComCfg.fpp"
        "${CMAKE_CURRENT_LIST_DIR}/FpConfig.fpp"
    HEADERS
        "${CMAKE_CURRENT_LIST_DIR}/CfsSysLogCfg.hpp"
    INTERFACE
    ${FPRIME_CFS_OS_CHOICES}
)
