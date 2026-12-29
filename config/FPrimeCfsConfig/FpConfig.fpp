# ======================================================================
# \title  config/FpConfig.fpp
# \author mstarch
# \brief  FPP alias configuration file
#
# \copyright
# Copyright 2025, by the California Institute of Technology.
# ALL RIGHTS RESERVED.  United States Government Sponsorship
# acknowledged.
#
# FPrime uses FPP to define a set of type aliases for various named types
# used throughout the system. This file is used to configure those types.
#
# fprime_cfs override of the F Prime default: adds TimeBase.TB_CFS_TIME, the
# time base of FPrimeCfs.CfsSystemTime, and its epoch TimeBaseEpoch.TB_CFS_TIME.
# Otherwise identical to the default.
# ======================================================================

####
# Integer type aliases:
# Used for the project to override types supplied by the platform for things like sizes, indices, etc.
####

@ The unsigned type of larger sizes internal to the software,
@ e.g., memory buffer sizes, file sizes. Must be unsigned.
type FwSizeType = PlatformSizeType

@ The signed type of larger sizes internal to the software, used
@ for signed offsets, e.g., file seek offsets. Must be signed.
type FwSignedSizeType = PlatformSignedSizeType

@ The type of smaller indices internal to the software, used
@ for array indices, e.g., port indices. Must be signed.
type FwIndexType = PlatformIndexType

@ The type of arguments to assert functions.
type FwAssertArgType = PlatformAssertArgType

@ The type of task priorities used.
type FwTaskPriorityType = PlatformTaskPriorityType

@ The type of queue priorities used.
type FwQueuePriorityType = PlatformQueuePriorityType

@ The id type.
type FwIdType = U32

@ The type of task identifiers used.
type FwTaskIdType = PlatformTaskIdType

####
# GDS type aliases:
# Used for the project to override types shared with GDSes and other remote systems.
####

@ The type of a telemetry channel identifier
dictionary type FwChanIdType = FwIdType

@ The type of a data product identifier
type FwDpIdType = FwIdType

@ The type of a data product priority
type FwDpPriorityType = U32

@ The type of an event identifier
dictionary type FwEventIdType = FwIdType

@ The type of a command opcode
dictionary type FwOpcodeType = FwIdType

@ The type of a parameter identifier
type FwPrmIdType = FwIdType

@ The type used to serialize a size value. WARNING: must be kept in sync with FwSizeType;
@ framework components assume any in-memory size can be serialized without truncation.
dictionary type FwSizeStoreType = FwSizeType

@ The type used to serialize a time context value
dictionary type FwTimeContextStoreType = U8

@ The type of a telemetry packet identifier
type FwTlmPacketizeIdType = U16

@ The type of a trace identifier
type FwTraceIdType = U32

@ The type used to serialize a C++ enumeration constant
@ FPP enumerations are serialized according to their representation types
type FwEnumStoreType = I32

@ The type used to serialize a time base value
type FwTimeBaseStoreType = U16

@ Define enumeration for Time base types
dictionary enum TimeBase : FwTimeBaseStoreType {
    TB_NONE = 0              @< No time base has been established (Required)
    TB_PROC_TIME = 1         @< Indicates time is processor cycle time. Not tied to external time
    TB_WORKSTATION_TIME = 2  @< Time as reported on workstation where software is running. For testing. (Required)
    TB_SC_TIME = 3,          @< Time as reported by the spacecraft clock.
    TB_CFS_TIME = 5          @< cFE spacecraft time (CFE_TIME_GetTime): seconds since the cFE mission epoch (CFE_MISSION_TIME_EPOCH_*, 1980-01-01 by default). Reported by FPrimeCfs.CfsSystemTime
    TB_DONT_CARE = 0xFFFF    @< Don't care value for sequences. If FwTimeBaseStoreType is changed, value should be changed (Required)
} default TB_NONE;

@ Epochs of time bases, for ground systems: each constant is named after a TimeBase constant and
@ gives the Unix time, in whole seconds, of the instant that time base counts from
module TimeBaseEpoch {

    @ Epoch of TimeBase.TB_CFS_TIME: the cFE mission epoch (CFE_MISSION_TIME_EPOCH_*) as Unix time.
    @ 315532800 is 1980-01-01T00:00:00Z, the cFE default. A mission with another cFE epoch overrides
    @ this file; FPrimeCfs.CfsSystemTime fails to compile when the two disagree.
    dictionary constant TB_CFS_TIME = 315532800

}
