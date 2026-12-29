/**
 * config.js:
 *
 * F´ GDS JavaScript configuration for cFS deployments. Shows times tagged with the cFS time base
 * (TimeBase.TB_CFS_TIME, reported by FPrimeCfs.CfsSystemTime) as calendar time in the GDS tables.
 * Other time bases are shown as the GDS shows them by default.
 *
 * Enabled by pointing FP_FLASK_SETTINGS at flask_settings.py of this directory.
 */

// cFE mission epoch in milliseconds of Unix time: must match CFE_MISSION_TIME_EPOCH_* of the mission
// configuration (cfe_mission_cfg.h). cFE default: 1980-01-01 00:00:00. A mission with another epoch
// uses a copy of this file with its own value.
export const CFS_EPOCH_MS = Date.UTC(1980, 0, 1, 0, 0, 0);

// Numeric values of the TimeBase enumeration (FpConfig.fpp)
const TB_WORKSTATION_TIME = 2;
const TB_CFS_TIME = 5;

/**
 * Convert an F´ time into a string for display.
 * @param time: F´ time: {base, context, seconds, microseconds}
 * @param config: GDS configuration object, for its optional dateToString function
 * @return {string} calendar time for TB_CFS_TIME and TB_WORKSTATION_TIME, seconds.microseconds otherwise
 */
export function cfsTimeToString(time, config) {
    let epoch_ms = null;
    if (time.base === TB_CFS_TIME) {
        epoch_ms = CFS_EPOCH_MS;
    } else if (time.base === TB_WORKSTATION_TIME) {
        epoch_ms = 0;
    }
    if (epoch_ms === null) {
        return time.seconds + "." + time.microseconds;
    }
    let date = new Date(epoch_ms + (time.seconds * 1000) + (time.microseconds / 1000));
    let dateFn = (config || {}).dateToString || ((date) => date.toISOString());
    return dateFn(date);
}

export function setConfig(config) {
    config.timeToStringFn = (time) => cfsTimeToString(time, config);
}
