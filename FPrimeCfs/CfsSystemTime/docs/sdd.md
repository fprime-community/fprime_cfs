# FPrimeCfs::CfsSystemTime

A time component backed by cFS time services. `CfsSystemTime` implements the standard `Svc.Time`
interface: each call to `timeGetPort` returns an `Fw::Time` constructed from the seconds and
subseconds reported by `CFE_TIME_GetTime`, making cFS spacecraft time available to every component
in an F Prime topology through the standard `time get` port.

The component also provides a `cfsTimeConvert` port that performs the reverse conversion: it takes
an `Fw::Time` and returns an `FPrimeCfs::CfsTime` (a mirror of `CFE_TIME_SysTime_t`), allowing
components to translate F Prime timestamps back into cFS system time — for example when populating
a cFS telemetry secondary header.

`CfsSystemTime` is a **passive** component: all conversions execute on the caller's thread.

## Time Base

Times returned by `timeGetPort` carry the time base `TimeBase::TB_CFS_TIME`: cFE spacecraft time as
`CFE_TIME_GetTime` reports it, in seconds and microseconds since the cFE mission epoch
(`CFE_MISSION_TIME_EPOCH_*`, 1980-01-01 00:00:00 by default). This is the time the cFS console and
cFE telemetry headers show. It is not Unix time, so it is not reported as
`TB_WORKSTATION_TIME`, which ground systems read as seconds since 1970.

`TB_CFS_TIME` is added to the `TimeBase` enumeration by the `FpConfig.fpp` override in
`config/FPrimeCfsConfig`. A project overriding `FpConfig.fpp` itself must carry the constant forward.

The same override defines the dictionary constant `TimeBaseEpoch.TB_CFS_TIME`: the cFE mission epoch as
Unix time in whole seconds (315532800, 1980-01-01T00:00:00Z). It tells the ground system where
`TB_CFS_TIME` counts from, so the time is downlinked, decoded, stored and logged as `TB_CFS_TIME` and the
epoch is used only to show a calendar time (see [python/README.md](../../../python/README.md)).
`CfsSystemTime.cpp` computes the epoch from `CFE_MISSION_TIME_EPOCH_*` and fails to compile when the
constant differs from it or when `CFE_MISSION_TIME_EPOCH_MICROS` is not 0. A mission with another cFE
epoch overrides `FpConfig.fpp` with its value.

`cfsTimeConvert` copies seconds and microseconds and does not check the time base: the caller passes
a `TB_CFS_TIME` time.

## Time Representation

cFS represents fractional seconds in 2^-32 second subsecond units, while `Fw::Time` uses
microseconds. Conversions use the cFE-provided `CFE_TIME_Sub2MicroSecs` and
`CFE_TIME_Micro2SubSecs` functions.

## Port Descriptions

| Kind         | Name             | Type                       | Description                                                        |
|--------------|------------------|----------------------------|--------------------------------------------------------------------|
| `sync input` | `timeGetPort`    | `Fw.Time`                  | Standard time interface: returns the current cFS time as `Fw.Time` |
| `sync input` | `cfsTimeConvert` | `FPrimeCfs.CfsTimeConvert` | Converts an `Fw.Time` back to an `FPrimeCfs.CfsTime`               |

## Usage Examples

```
# In the topology's instance definitions
instance cfsTime: FPrimeCfs.CfsSystemTime base id 0x4000

# In the topology
time connections instance cfsTime
```

## Requirements

| Name                | Description                                                                                    | Validation |
|---------------------|------------------------------------------------------------------------------------------------|------------|
| FPRIME-CFS-TIME-001 | `CfsSystemTime` shall return `Fw::Time` objects built from `CFE_TIME_GetTime` seconds/subseconds | Unit test  |
| FPRIME-CFS-TIME-003 | `CfsSystemTime` shall tag the `Fw::Time` objects it returns with time base `TB_CFS_TIME`         | Unit test  |
| FPRIME-CFS-TIME-004 | The dictionary constant `TimeBaseEpoch.TB_CFS_TIME` shall equal the cFE mission epoch as Unix seconds | Compile-time check |
| FPRIME-CFS-TIME-002 | `CfsSystemTime` shall convert `Fw::Time` objects to `FPrimeCfs::CfsTime` on `cfsTimeConvert`      | Unit test  |
