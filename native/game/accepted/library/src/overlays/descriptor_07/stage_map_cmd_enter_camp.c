#include "common/types.h"
#include "game/army_records.h"
#include "game/map_unit.h"
#include "game/runtime_unit_source.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"

extern s32 D_801F3658, D_801F0DE0;
extern u8 D_800E7AC3, D_801F3680, D_801F3674, D_801F0FE0, D_801F0FE1, D_801F0FDF;
extern s16 D_801F36D0;
extern u16 D_801F1042[];
extern s8 D_801F1039[];
extern u8 D_801F1052[];
extern s32 stage_unit_is_at_liberated_site(u8 *), stage_unit_has_fatigue_at_least_10(u8 *);
extern s32 func_0012E950(s32);
extern void func_0015DF10(u32);

static __inline__ void show_message(s32 id)
{
    D_801F0DE0 = 9;
    D_801F3680 = 8;
    D_801F36D0 = id;
    func_0015DF10(9);
    D_801F3674 = 1;
}
void stage_map_cmd_enter_camp(void)
{
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];
    u8 *selector, *map;
    LegionRecord *members;
    s32 tile;
    s32 i;

    if (stage_unit_is_at_liberated_site((u8 *)unit)) {
        if (!(unit->flags & 0x40))
            show_message(19);
        else
            show_message(20);
        return;
    }
    selector = &D_800E7AC3;
    map = *(u8 **)((u32)selector - *selector * -4 - 0x33);
    tile = map[unit->map_cell];
    if ((((u16)(tile & 0xffff) == 8) | ((u16)tile == 16)) || (u32)(tile - 17) < 2) {
        show_message(48);
        return;
    }
    if (!stage_unit_has_fatigue_at_least_10((u8 *)unit))
        goto unavailable;
    if (unit->flags & 0x40) {
        members = &g_legion_records[func_0012E968(unit)];
        for (i = 0; i < 5; ++i) {
            s32 member = ((u8 *)((u32)members + (u32)i))[2];
            if (member != 255) {
                s32 index = func_0012E950(member);
                if (i == 0)
                    func_001072B8(g_map_unit_ptrs[index]);
                g_map_unit_ptrs[index]->flags |= 0x20000;
            }
        }
    } else {
        func_001072B8(unit);
        unit->flags |= 0x20000;
    }
    D_801F0DE0 = 4;
    D_801F0FE1 = func_0012F530(unit);
    D_801F0FE0 = 0;
    D_801F0FDF = 0;
    for (i = 0; i < 8; ++i)
        if (D_801F1039[i] == unit->squad_index)
            break;
    if (i != 8) {
        D_801F1039[i] = -1;
        D_801F1042[i] = 0xFFFF;
        D_801F1052[i] = 0;
    }
    return;
unavailable:
    show_message(15);
}
