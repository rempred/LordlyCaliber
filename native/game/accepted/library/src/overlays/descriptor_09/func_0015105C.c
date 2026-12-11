#include "game/ovl09_draw.h"
#include "game/scenario_loader_draw.h"
#include "game/map_unit.h"

extern s32 D_80214E90;
extern u8 D_801971F2[][25], g_scenario_character_records[][52], g_player_character_records[][56];
extern void *D_8021315C[];
#include "game/unit_record_lookup.h"

void func_0015105C(Panel *panel, s32 slot)
{
    if (PANEL_ALPHA(panel, slot)) {
        s32 x = panel->field2C, y = panel->field30;
        s32 group = func_0012E968(g_map_unit_ptrs[D_80214E90]);
        CombatDrawCommand *command = g_display_list_cursor;
        command->first = 0xE7000000;
        command->second = 0;
        g_display_list_cursor = command + 1;
        func_000523b4(PANEL_ALPHA(panel, slot));
        func_0015394C();
        func_00151F40(x + 4, y + 4, 8);
        func_00151F40(x + 6, y + 18, 5);
        if (D_80214E90 < 30) {
            func_00151F40(x + 34, y + 4, 0);
            func_00151318(x + 52, y + 4, g_legion_records[group].number & 127, 1);
        }
        func_00151F40(x + 96, y + 3, 6);
        func_00151634(x + 129, y + 4, g_legion_records[group].field_0A, 2);
        func_001518FC(g_legion_records[group].move_type - 1, x + 114, y + 30);
        func_001520E0(D_801F36C0 + 0x360, D_801F0B90 + (g_legion_records[group].formation * 128 + 0x11C8), 16, 16, 2);
        func_00151F40(x + 4, y + 28, 33);
        if (g_legion_records[group].flags & 128) {
            func_0004ef34(g_scenario_character_records[D_801971F2[g_legion_records[group].squads[0]][0]], x + 44, y + 13);
        } else {
            func_0004ef34(g_player_character_records[D_801971F2[g_legion_records[group].squads[0]][0]], x + 44, y + 13);
        }
        func_0004ef34(D_8021315C[g_legion_records[group].formation], x + 22, y + 28);
    }
}
