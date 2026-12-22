module FPrimeCfs {

    @ Unit-test override: table name
    constant TBL_PRM_DB_TABLE_NAME = "PrmTbl"

    @ Unit-test override: table file
    constant TBL_PRM_DB_TABLE_FILE = "/cf/prm_tbl.tbl"

    @ Unit-test override: few slots, so that a full table is reached quickly
    constant TBL_PRM_DB_SLOT_CAPACITY = 4

    @ Unit-test override: a slot smaller than Fw.ParamBuffer and not a multiple
    @ of 4, so that a too-large value and the slot padding are reached
    constant TBL_PRM_DB_SLOT_VALUE_SIZE = 14
}
