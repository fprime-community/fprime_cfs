// ======================================================================
// \title  TblPrmDbTable.hpp
// \brief  Layout of the cFE Table Services table that holds the parameters
// ======================================================================

#ifndef FPrimeCfs_TblPrmDbTable_HPP
#define FPrimeCfs_TblPrmDbTable_HPP

#include <cstddef>

#include "FPrimeCfs/TblPrmDb/config/TblPrmDbConfig/FppConstantsAc.hpp"
#include "Fw/FPrimeBasicTypes.hpp"
#include "config/FppConstantsAc.hpp"

namespace FPrimeCfs {

namespace TblPrmDbLayout {

//! Number of parameter slots in the table
constexpr U32 SLOT_CAPACITY = TBL_PRM_DB_SLOT_CAPACITY;

//! Largest serialized parameter value, in bytes, a slot holds
constexpr U32 SLOT_VALUE_SIZE = TBL_PRM_DB_SLOT_VALUE_SIZE;

//! Alignment of a slot in bytes
constexpr U32 SLOT_ALIGNMENT = 4;

//! Bytes of a slot's value field: the value size padded to the slot alignment
constexpr U32 SLOT_VALUE_STORAGE = ((SLOT_VALUE_SIZE + SLOT_ALIGNMENT - 1) / SLOT_ALIGNMENT) * SLOT_ALIGNMENT;

static_assert(SLOT_CAPACITY >= 1, "TBL_PRM_DB_SLOT_CAPACITY must be at least 1");
static_assert(SLOT_VALUE_SIZE >= 1, "TBL_PRM_DB_SLOT_VALUE_SIZE must be at least 1");
static_assert(SLOT_VALUE_SIZE <= FW_PARAM_BUFFER_MAX_SIZE,
              "TBL_PRM_DB_SLOT_VALUE_SIZE must not exceed FW_PARAM_BUFFER_MAX_SIZE");

}  // namespace TblPrmDbLayout

//! One parameter slot
struct TblPrmDbSlot {
    FwPrmIdType id;                                //!< Parameter ID
    U32 size;                                      //!< Size of the serialized value in bytes
    U8 value[TblPrmDbLayout::SLOT_VALUE_STORAGE];  //!< Serialized value, then
                                                   //!< padding to the slot
                                                   //!< alignment
};

//! The parameter table
struct TblPrmDbTable {
    U32 slotCapacity;                                   //!< SLOT_CAPACITY of the build that wrote the table
    U32 slotValueSize;                                  //!< SLOT_VALUE_SIZE of that build
    U32 idSize;                                         //!< Size of FwPrmIdType in bytes in that build
    U32 numUsed;                                        //!< Number of used slots: slots 0 to numUsed - 1
    TblPrmDbSlot slots[TblPrmDbLayout::SLOT_CAPACITY];  //!< Parameter slots
};

static_assert(sizeof(FwPrmIdType) == sizeof(U32), "TblPrmDb supports only a 4-byte FwPrmIdType");
static_assert(offsetof(TblPrmDbSlot, size) == sizeof(FwPrmIdType), "TblPrmDbSlot has padding after id");
static_assert(offsetof(TblPrmDbSlot, value) == sizeof(FwPrmIdType) + sizeof(U32),
              "TblPrmDbSlot has padding after size");
static_assert(sizeof(TblPrmDbSlot) == sizeof(FwPrmIdType) + sizeof(U32) + TblPrmDbLayout::SLOT_VALUE_STORAGE,
              "TblPrmDbSlot has trailing padding");
static_assert(offsetof(TblPrmDbTable, slots) == 4 * sizeof(U32), "TblPrmDbTable has padding before slots");
static_assert(sizeof(TblPrmDbTable) == 4 * sizeof(U32) + TblPrmDbLayout::SLOT_CAPACITY * sizeof(TblPrmDbSlot),
              "TblPrmDbTable has trailing padding");

}  // namespace FPrimeCfs

#endif
