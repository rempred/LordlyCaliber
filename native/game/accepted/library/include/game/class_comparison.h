#ifndef OB64_GAME_CLASS_COMPARISON_H
#define OB64_GAME_CLASS_COMPARISON_H

#include "common/types.h"

/* Compare two class IDs, including the retail groups of equivalent IDs. */
u8 class_ids_are_equivalent(u8 primary_class_id, u8 secondary_class_id);

#endif
