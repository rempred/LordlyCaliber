#include "common/types.h"
#include "game/class_comparison.h"

/* Compare two class IDs, including the retail groups of equivalent IDs. */
u8 class_ids_are_equivalent(u8 primary_class_id, u8 secondary_class_id)
{
    if (primary_class_id == secondary_class_id) {
        return 1;
    }
    if ((u8)(secondary_class_id - 0x51) < 3 && (u8)(primary_class_id - 0x51) < 3) {
        return 1;
    }
    if ((u8)(secondary_class_id - 0x54) < 2 && (u8)(primary_class_id - 0x54) < 2) {
        return 1;
    }
    if ((u8)(secondary_class_id - 0x56) < 2 && (u8)(primary_class_id - 0x56) < 2) {
        return 1;
    }
    if ((u8)(secondary_class_id - 0x5F) < 2 && (u8)(primary_class_id - 0x5F) < 2) {
        return 1;
    }
    if ((u8)(secondary_class_id - 0x63) < 2 && (u8)(primary_class_id - 0x63) < 2) {
        return 1;
    }
    return 0;
}
