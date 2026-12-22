####
# Unit-test configuration of FPrimeCfs.TblPrmDb: a small table, so that the
# table-full and value-too-large paths are reachable.
####
register_fprime_config(
    CONFIGURATION_OVERRIDES
        "${CMAKE_CURRENT_LIST_DIR}/TblPrmDbCfg.fpp"
    INTERFACE
)
