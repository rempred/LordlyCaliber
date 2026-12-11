#include "game/scenario_188b60.h"
#include "game/stage_map_command_data.h"
#include "game/unit_record_lookup.h"

extern u8 D_8021B598[], D_8021B59E, D_8021B5B8, D_8021B5B9, D_8021B5C8[];
extern s16 D_8021B5E6, D_8021B5EC;
extern s32 D_8021B5A0, D_8021B5B4, D_801F3658, D_801F3618, D_801F0DE0;
extern u8 D_801F0FDF, D_801F0FE0, D_801F0FE1, D_801969BA[][11];
extern u16 *D_800C4C4C, *D_800C4BDC, *D_801F0CA0;
extern s32 func_0012F530(void *unit);
extern void func_0015DF10(u32 sound);
struct ShopCategoryRow;
extern void func_0015EF40(struct ShopCategoryRow *row);
extern void func_00054e24(s32 a, u16 kind, s16 x, s16 y, s16 w, s16 h,
                          s16 x2, s16 y2, s16 w2, s16 h2);

static __inline__ s32 unit_location(MapUnit *unit)
{
    if (!(unit->flags & 0x40)) return unit->location;
    return g_map_unit_ptrs[D_801969BA[func_0012E968(unit)][0]]->location;
}

void func_0018EBB8(void)
{
    s32 flags, index, location;
    u16 buttons;
    MapUnit *unit, *other;
    s32 slot, previous;
    if (D_8021B5A0 == -100) {
        D_801F0DE0 = 4;
        D_801F0FE1 = func_0012F530(*(MapUnit **)((u32)g_map_unit_ptrs + D_801F3658 * 4));
        D_801F0FDF = 5;
        D_801F0FE0 = 4;
        unit = *(MapUnit **)((u32)g_map_unit_ptrs + D_801F3658 * 4);
        location = unit_location(unit);
        if ((D_801951B0[location].flags & 0x100) || (D_801951B0[location].flags & 0x200)) {
            u8 *count = &D_801F0FE0;
            (*count)++;
        }
        /* KMC barrier: preserves saved-register allocation between flags and index. */
        do {
            flags = 0;
        } while (0);
        for (index = 0; index < 30; index++) {
            other = g_map_unit_ptrs[index];
            if (unit->squad_index != index && (other->flags & 1) && (other->flags & 0x12) == 0x10 &&
                unit_location(other) == location) {
                u8 found = flags | 1;
                flags = found;
                if ((unit->flags & 0x80) &&
                    (!(other->flags & 0x40) || func_0012E968(other) == func_0012E968(unit))) {
                    /* KMC barrier: preserves saved-register allocation between flags and index. */
                    do {
                        flags = found | 4;
                    } while (0);
                }
            }
        }
        if (!(flags & 4)) {
            D_801F0FDF = 0;
            D_801F0FE0 = 4;
        }
        return;
    }
    if ((*D_800C4BDC & D_801F0CA0[3]) && !func_0005526c(0x300) && D_8021B5B8 == 255) {
        func_00054e24(0x31059, 0x200, 152, 112, 168, 128, 24, 100, 296, 140);
        func_0015DF10(16);
        return;
    }
    if (!func_0005526c(0x300)) {
        previous = slot = D_8021B59E;
        if (D_8021B5B8 == 255) {
            if (!D_8021B5B9) {
                s32 member;
                s16 *last_row = &D_8021B5EC;
                if (*last_row >= 0) {
                    func_0015EF40((struct ShopCategoryRow *)(last_row - 3));
                    member = D_8021B5C8[last_row[-3]];
                } else {
                    buttons = *D_800C4C4C;
                    if (buttons & 0x800) {
                        slot = slot - 2 < 0 ? 0 : slot - 2;
                    } else if (buttons & 0x400) {
                        if (slot) {
                            s32 before = slot;
                            s32 next = before + 2;
                            if (next < 5) before = next;
                            slot = before;
                        } else {
                            slot = 1;
                        }
                    } else if (buttons & 0x200) {
                        if (slot == 0) slot = 1;
                        else if ((slot & 1) == 0) slot--;
                    } else if (buttons & 0x100) {
                        if (slot == 0) slot = 2;
                        else slot += slot & 1;
                    }
                    D_8021B59E = slot;
                    if (slot != previous) func_0015DF10(2);
                    {
                        s32 offset = D_8021B5B4 * 11;
                        u8 *members = (u8 *)D_801969BA + offset;
                        member = members[slot];
                    }
                }
                D_801F3618 = member;
            }
            {
                u16 *actions = D_801F0CA0;
                u16 mask = *D_800C4BDC;
                if (mask & actions[0]) D_8021B5A0 = 1;
                else if (mask & actions[1]) D_8021B5A0 = -1;
            }
        }
        func_0018C4CC();
    }
}
