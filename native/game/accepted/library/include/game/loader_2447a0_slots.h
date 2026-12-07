#ifndef OB64_GAME_LOADER_2447A0_SLOTS_H
#define OB64_GAME_LOADER_2447A0_SLOTS_H

#include "common/types.h"

typedef struct {
    u32 type;
    s32 x, y;
    void *positions;
    s16 count;
    u8 pad12[2];
    s32 field14, field18;
    u8 data1C[0x44];
} Loader244Slot;

typedef struct {
    s32 type;
    Loader244Slot *target;
    s32 *values;
    s16 field0C, count;
} Loader244Link;

extern Loader244Slot D_801D7EFC[20];
extern Loader244Link D_801D867C[20];
extern void memset_00023780(void *destination, s32 size);

static inline Loader244Link *allocate_link(void)
{
    int index;
    for (index = 0; index < 20; index++) {
        if (!D_801D867C[index].type) {
            Loader244Link *link = &D_801D867C[index];
            memset_00023780(link, sizeof(*link));
            return link;
        }
    }
    return 0;
}

static inline Loader244Slot *lookup_slot(s32 index)
{
    if ((index >= 0) & ((u32)index < 20)) {
        if (D_801D7EFC[index].type) {
            return &D_801D7EFC[index];
        }
    }
    return 0;
}

#endif
