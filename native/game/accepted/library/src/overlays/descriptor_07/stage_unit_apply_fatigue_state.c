#include "common/types.h"
#include "game/army_records.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"

extern u8 D_801969BA[][11], D_800E7AC3;
extern void func_00131050(void);

void stage_unit_apply_fatigue_state(u8 *unit, s32 mode)
{
    s32 i;
    u8 *members;
    u32 flags;
    if (mode == -1)
        return;
    if (mode == 0) {
        flags = *(u32 *)unit;
        if (flags & 0x20000) {
            if ((flags & 8) && unit[4] < 30) {
                *(u32 *)(unit + 0x78) |= 0x4000;
            } else {
                func_00131050();
                *(u32 *)unit &= ~0x20000;
            }
        }
    } else if (mode == 100) {
        flags = *(u32 *)unit;
        if (!(flags & 0x21000)) {
            if ((flags & 8) && unit[4] < 30) {
                if (flags & 0x40) {
                    members = D_801969BA[func_0012E968(unit)];
                    for (i = 0; i < 5; ++i) {
                        s32 id = members[i];
                        if (id != 255) {
                            MapUnit *member = g_map_unit_ptrs[id];
                            if (member->flags & 0x20000) {
                                *(u32 *)(unit + 0x78) |= 0x2000;
                                break;
                            }
                            if (member->word_78 & 0x2000)
                                break;
                        }
                    }
                    if (i != 5)
                        return;
                } else {
                    u8 *selector = &D_800E7AC3;
                    u8 *map = *(u8 **)((u32)selector - *selector * -4 - 0x33);
                    s32 tile = map[*(s32 *)(unit + 0x14)];
                    if ((((u16)(tile & 0xFFFF) == 8) | ((u16)tile == 15)) ||
                        (((u32)(tile - 16) < 2) | ((u16)tile == 18)) || (u16)tile == 19)
                        return;
                }
                *(u32 *)(unit + 0x78) |= 0x2000;
            } else {
                func_00131050();
                if (!(*(u32 *)unit & 0x40)) {
                    *(u32 *)unit |= 0x20000;
                } else {
                    s32 member_index;
                    LegionRecord *group = &g_legion_records[func_0012E968(unit)];
                    for (member_index = 0; member_index < 5; ++member_index) {
                        s32 id = *((u8 *)((u32)group + (u32)member_index) + 2);
                        if (id != 255)
                            g_map_unit_ptrs[id]->flags |= 0x20000;
                    }
                }
            }
        }
    }
}
