#include "game/battle_clash.h"
#include "game/battle_roster_types.h"

u8 *battle_find_side_legion_desc(s32 side);
static __inline__ u8 *battle_get_active_side_legion_desc(s32 side) {
    BattleSideSource *descriptor = &g_battle_side0_source + 1;
    if (!side) {
        descriptor--;
    }
    if (descriptor->flags & 1) {
        return battle_find_side_legion_desc(side);
    }
    return ((void *)0);
}
static __inline__ u8 func_00224860(s32 side) {
    u8 *legion = battle_get_active_side_legion_desc(side);
    if (legion) {
        return legion[8];
    }
    return 0xFF;
}

typedef struct {
    s32 field00, x, y, z;
    u8 pad10[0xC];
    s16 x1, y1, z1;
    u8 pad22[6];
    s16 x2, y2, z2;
} ChildPosition;
typedef struct { s32 x, z; } FormationOffset;
extern FormationOffset D_801E5E20[];
extern u32 func_00022e60(void);

void func_00224AE0(BattleRosterRecord *actor)
{
    u8 count = ((u8 *)actor)[0xA6];
    s32 pattern = func_00224860(((u8 *)actor)[0xA7]);
    int base, i;
    if (!((u8 *)actor)[0xA7]) {
        switch (pattern) {
        case 5: pattern = 7; break;
        case 6: pattern = 8; break;
        case 7: pattern = 5; break;
        case 8: pattern = 6; break;
        }
    }
    base = pattern * 6 + (((u8 *)actor)[0xA8] & 1) * 3;
    for (i = 0; i < count; i++) {
        FormationOffset *offset = &D_801E5E20[base + i];
        ChildPosition *first = actor->primary_children[i];
        ChildPosition *second = actor->secondary_children[i];
        int jitter = 0;
        if ((base == 0) | (base == 24)) {
            jitter = (s32)func_00022e60() % 15;
        }
        first->x1 = first->x2 = second->x1 = second->x2 = actor->world_x + offset->x + jitter;
        first->z1 = first->z2 = second->z1 = second->z2 = actor->world_z + offset->z;
        first->y1 = first->y2 = second->y1 = second->y2 = *(s16 *)&actor->world_y_bytes[2];
        first->x = second->x = actor->world_x + offset->x * 30;
        first->z = second->z = actor->world_z + offset->z * 30;
        first->y = second->y = *(s32 *)actor->world_y_bytes;
    }
}
