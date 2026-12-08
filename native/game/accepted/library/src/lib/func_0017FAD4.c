#include "game/battle_clash.h"
#include "game/scenario_17f9c0.h"
#include "game/texture_load_calls.h"
#include "game/character_display_records.h"
#include "game/character_record.h"
#include "game/display_list_cursor.h"

extern Panel *D_80214EA4;
extern u8 D_8018F481;
extern u8 D_801E8564[];
extern void *D_801F3654;
extern void func_000523b4(s32 fade);
extern void func_001524F4(s32 x0, s32 y0, s32 x1, s32 y1);
extern void func_0004ef34(void *text, s32 x, s32 y);

#define EMIT_PAIR(a, b) { D_800E9BA0->first = (a); D_800E9BA0->second = (b); D_800E9BA0++; }
/* The single-pass blocks below preserve the KMC schedule around cursor publication. */
#define FIXED_COORD(v) (((u32)(v) * 4) & 0xFFF)
#define RECTANGLE(x, y, right, s) { \
    COMBAT_DRAW_PAIR(0xE4000000 | (FIXED_COORD(right) << 12) | FIXED_COORD((y) + 1), \
                     (FIXED_COORD((x) + 10) << 12) | FIXED_COORD((y) - 7)); \
    COMBAT_DRAW_PAIR(0xE1000000, s); \
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400); \
}

void func_0017FAD4(Panel *panel, s32 index)
{
    s32 x, y;
    s32 unit_slot;
    s32 member;
    Panel *layer = (Panel *)((u32)(index * 2) + (u32)panel);
    if (layer->field18 != 0) {
        x = panel->field2C;
        y = panel->field30;
        EMIT_PAIR(0xE7000000, 0);
        func_000523b4(layer->field18);
        func_001524F4(panel->field2C, panel->field30 - 8, panel->field34, panel->field38);
        {
            CombatDrawCommand *sync = D_800E9BA0;
            do {
                sync->first = 0xE7000000;
            } while (0);
            sync->second = 0;
            D_800E9BA0 = sync + 1;
        }
        if (panel == D_80214EA4) {
            func_000E4BE0(0x02093576, 2, 2);
            {
                CombatDrawCommand *packet = D_800E9BA0;
                packet[0].first = 0xE7000000;
                packet[0].second = 0;
                packet[1].first = 0xE4000000 | (FIXED_COORD(x + 58) << 12) | FIXED_COORD(y + 1);
                packet[1].second = (FIXED_COORD(x + 10) << 12) | FIXED_COORD(y - 7);
                packet[2].first = 0xE1000000;
                packet[2].second = 0x500;
                packet[3].first = 0xF1000000;
                packet[3].second = 0x04000400;
                packet[4].first = 0xE7000000;
                do {
                    packet[4].second = 0;
                } while (0);
                unit_slot = g_battle_side0_source.squad_index;
                gTitleCardDisplayListCursor = packet + 1;
                gTitleCardDisplayListCursor = packet + 2;
                gTitleCardDisplayListCursor = packet + 3;
                gTitleCardDisplayListCursor = packet + 4;
                gTitleCardDisplayListCursor = packet + 5;
            }
            do {
                member = D_801971F2[unit_slot].members[0];
            } while (0);
            func_0004ef34(g_player_character_records[member].record.name, x + 10, y + 1);
        } else {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE3001001, 0);
            COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801F3654);
            COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x0753F062);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5102A00, 0x00080200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x0014C03C);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            RECTANGLE(x, y, x + 42, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
            if (D_8018F481 == 0x26 && g_battle_side1_source.squad_index == 30 && !(g_map_unit_ptrs[30]->flags & 0x01000000)) {
                func_0004ef34(D_801E8564, x + 10, y + 1);
            } else {
                func_0004ef34(g_scenario_character_records[D_801971F2[g_battle_side1_source.squad_index].members[0]].name, x + 10, y + 1);
            }
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}
