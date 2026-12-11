#include "game/army_records.h"
#include "game/character_record.h"
#include "game/map_unit.h"
#include "game/scenario_loader_draw.h"
#include "game/unit_record_lookup.h"

extern u8 D_80213783, D_80213BC8, D_80213BC9;
extern u8 D_80213648[], D_80212768[], D_801F39B0[];
extern s32 D_801F3678;
extern u8 **D_801ED5C0;
extern u8 D_8018ECE4[][6];
extern s32 D_80213BCC[][2];

s32 func_00043e18(s32 primary, s32 secondary);
void func_0015239C(u32 palette);

void func_0015D964(void)
{
    s32 legion_index;
    s32 squad_slot, origin_x, origin_y;
    MapUnit *unit;
    u8 **textures;

    if (D_80213783 != D_80213BC9) {
        if (D_80213BC8 == 2) {
            D_80213BC9 = D_80213783;
            D_80213BC8 = 0;
        }
        D_80213BC8++;
    }

    unit = g_map_unit_ptrs[D_80213BC9 & 63];
    if ((unit->flags & MAP_UNIT_FLAG_LEGION_ANCHOR) && D_801ED5C0 && D_80213783) {
        legion_index = func_0012E968(unit);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
        COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
        COMBAT_DRAW_PAIR(0xE3000C00, 0);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | (u8)D_801F3678);
        COMBAT_DRAW_PAIR(0xFD500000, (u32)D_801ED5C0[0x94 / sizeof(*textures)]);
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x073FF400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5400400, 0);
        COMBAT_DRAW_PAIR(0xF2000000, 0x7C1FC);

        origin_x = 202;
        origin_y = 90;
        for (squad_slot = 1; squad_slot < 5; squad_slot++) {
            u8 *palette;

            if (g_legion_records[legion_index].squads[squad_slot] != 0xFF) {
                palette = D_80212768;
            } else {
                palette = D_801F39B0;
            }
            func_00152448((u32)palette);
            func_00151F40(origin_x + D_80213BCC[squad_slot - 1][0] + 1,
                          origin_y + D_80213BCC[squad_slot - 1][1] + 1, 0x5C);
        }

        textures = D_801ED5C0;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        for (squad_slot = 1; squad_slot < 5; squad_slot++) {
            u8 squad_index = g_legion_records[legion_index].squads[squad_slot];

            if (squad_index != 0xFF) {
                s32 primary, secondary, display_class;
                s32 input_class, fallback_class;
                s32 x, y;
                u8 tile;
                u8 *texture;
                u8 leader_index = g_squad_records[squad_index].members[0];

                x = origin_x + D_80213BCC[squad_slot - 1][0] + 8;
                y = origin_y + D_80213BCC[squad_slot - 1][1] + 14;
                primary = g_player_character_records[leader_index].record.primary_class_id;
                secondary = g_player_character_records[leader_index].record.secondary_class_id;
                display_class = primary;
                input_class = (u8)primary;
                fallback_class = (u8)secondary;
                tile = func_00043e18(input_class, fallback_class);
                if (g_class_records[input_class].related_class_id != fallback_class) {
                    primary = secondary;
                } else {
                    primary = display_class;
                }
                display_class = primary;
                texture = (D_8018ECE4[display_class][0] & 0x80) ? textures[2] : textures[0];
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                func_0015239C((u32)(texture + 512));
                COMBAT_DRAW_PAIR(0xFD500000, (u32)(texture + (tile * 384 + 1024)));
                COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x070BF400);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5480400, 0x80200);
                COMBAT_DRAW_PAIR(0xF2000000, 0x3C05C);
                func_00151F40(x, y - 24, 0x5E);
            }
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}
