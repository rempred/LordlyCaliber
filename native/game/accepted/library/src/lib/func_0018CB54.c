#include "game/army_records.h"
#include "game/scenario_188b60.h"
#include "game/stage_map_command_data.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"

extern s16 D_8021B5E6, D_8021B5EC;
extern s32 D_8021B5A8, D_8021B5B4;
extern u8 D_801969BA[][11];
extern u8 D_8021B5C8[], D_8021B598[];
extern u8 stage_legion_get_movement_type(u8 *record);

static __inline__ void reset_unit(MapUnit *unit, int set_group_flag)
{
    func_0010746C(unit);
    unit->bytes_90[2] = 0;
    unit->bytes_90[1] = 0;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->flags &= ~0x80;
    if (set_group_flag) {
        unit->flags |= 0x40;
    } else {
        unit->flags &= ~0x40;
    }
    unit->flags &= ~0x4000;
    unit->flags &= ~0x8000;
    unit->flags &= ~0x10000;
    unit->flags &= ~0x800000;
}

void func_0018CB54(void)
{
    MapUnit *unit;
    s16 selection = D_8021B5E6;
    s32 slot = D_8021B5A8;
    u8 member;
    u8 replacement;
    s32 index;
    if (selection != D_8021B5EC) {
        member = D_801969BA[D_8021B5B4][slot];
        if (member != 0xFF) {
            unit = g_map_unit_ptrs[member];
            reset_unit(unit, 0);
            unit = g_map_unit_ptrs[D_8021B5C8[selection]];
            reset_unit(unit, 1);
            member = D_801969BA[D_8021B5B4][slot];
            D_801969BA[D_8021B5B4][slot] = D_8021B5C8[selection];
            replacement = D_801969BA[D_8021B5B4][slot];
            D_8021B5C8[selection] = member;
            D_8021B598[slot] = replacement;
        } else {
            unit = g_map_unit_ptrs[D_8021B5C8[selection]];
            reset_unit(unit, 1);
            D_801969BA[D_8021B5B4][slot] = D_8021B5C8[selection];
            D_8021B598[slot] = D_801969BA[D_8021B5B4][slot];
            for (index = selection; D_8021B5C8[index] != 0xFF; index++) {
                D_8021B5C8[index] = D_8021B5C8[index + 1];
            }
        }
    } else {
        s32 group_offset = D_8021B5B4 * sizeof(D_801969BA[0]);
        u8 *group = (u8 *)D_801969BA + group_offset;
        u8 chosen = group[slot];

        unit = g_map_unit_ptrs[chosen];
        reset_unit(unit, 0);
        index = 0;
        while (D_8021B5C8[index] != 0xFF) index++;
        D_8021B5C8[index] = D_801969BA[D_8021B5B4][slot];
        D_801969BA[D_8021B5B4][slot] = 0xFF;
        D_8021B598[slot] = D_801969BA[D_8021B5B4][slot];
    }
    g_legion_records[D_8021B5B4].move_type = stage_legion_get_movement_type((u8 *)&g_legion_records[D_8021B5B4]);
    g_legion_records[D_8021B5B4].field_0A = 11 - func_0012E8EC(g_map_unit_ptrs[D_801969BA[D_8021B5B4][0]]);
}
