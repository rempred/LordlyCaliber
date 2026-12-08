#include "game/map_unit.h"
#include "game/ovl09_draw.h"
#include "game/scenario_loader_1a4c10.h"
#include "game/scenario_loader_draw.h"
#include "game/class_field_lookups.h"
#include "game/character_record.h"
#include "game/unit_record_lookup.h"

extern u8 D_80213648[];
extern CharacterRecord56 g_player_character_records[];
extern s32 D_801F3658, D_801ED5B0;
extern u8 D_80219621[9], D_802195E0[];
extern u16 g_player_soldier_hp_table[], D_80190F82;
u8 class_get_leadership(s32 primary, s32 secondary);
u8 class_get_item_capacity(s32 primary, s32 secondary);
void func_00153ADC(s32 x, s32 y, s32 element);
void func_00153F80(s32 x, s32 y, u8 alignment);
void func_001540C4(s32 x, s32 y, u8 alignment);
void func_00153CE0(s32 x, s32 y, u8 value);
void func_00153A14(s32 x, s32 y, u16 hp, u16 max_hp);
void func_00155114(s32 x, s32 y);

void func_001A838C(Panel *panel, s32 page)
{
    s32 x, y, member, slot;
    s32 primary, secondary;
    u8 formation, slots[5];
    CharacterRecord56 *character;
    MapUnit *unit;
    if (!PANEL_ALPHA(panel, page))
        return;
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    member = D_80219621[D_801ED5B0];
    if (member >= 100) {
        secondary = 1;
        primary = 1;
        character = &g_player_character_records[0];
    } else {
        character = &g_player_character_records[member];
        primary = character->record.primary_class_id;
        secondary = character->record.secondary_class_id;
    }
    if (!member) {
        func_00153ADC(x + 14, y + 18, 0);
        func_0015394C();
        func_00151F40(x + 2, y + 5, 0);
        func_00151F40(x + 88, y + 5, 1);
        func_00151F40(x + 124, y + 5, 3);
        func_00151F40(x + 198, y + 5, 2);
        func_00151F40(x + 240, y + 5, 7);
        func_001518FC(255, x + 237, y + 20);
        func_00155114(x + 168, y + 4);
        DRAW_EMPTY_PANEL(panel, page, x + 64, y);
        return;
    }
    if (secondary != 1) {
        func_00153F80(x + 32, y + 18, character->record.alignment);
        func_00153CE0(x + 2, y + 17, class_get_leadership(primary, secondary));
    }
    func_00153ADC(x + 14, y + 18, character->record.element);
    func_001520E0(D_801F36C0 + 0x420, D_801F0B90 + 0x39C8, 64, 16, 2);
    unit = g_map_unit_ptrs[D_801F3658];
    func_00151F40(x + 63, y + 1, 0x17);
    func_0015394C();
    if (member < 100) {
        func_001540C4(x + 32, y + 18, character->record.alignment);
        func_00151F40(x + 2, y + 5, 0);
        func_00151F40(x + 88, y + 5, 1);
        func_00151F40(x + 124, y + 5, 3);
        func_00153A14(x + 198, y + 5, character->record.hp, character->record.max_hp);
        func_00151318(x + 19, y + 5, character->field_34, 2);
        func_00151318(x + 103, y + 5, character->record.level, 0);
        func_00151318(x + 143, y + 5, character->experience, 0);
        func_00151318(x + 178, y + 5, class_get_item_capacity(primary, secondary), 1);
    } else {
        func_00151318(x + 8, y + 5, func_00152638(member), 1);
        func_00151F40(x + 19, y + 5, 7);
        func_00151318(x + 31, y + 5, 3, 1);
        func_00151318(x + 178, y + 5, 1, 1);
        func_00153A14(x + 198, y + 5, g_player_soldier_hp_table[member], D_80190F82);
    }
    func_001518FC(class_get_movement_type(primary, secondary) - 1, x + 237, y + 20);
    func_00155114(x + 168, y + 4);
    if (unit->flags & 0x40) {
        s32 pos;
        formation = func_0012E968(unit);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
        func_001520E0(D_801F36C0 + 0x360, D_801F0B90 + ((g_legion_records[formation].formation << 7) + 0x11C8), 16, 16, 2);
        func_00151F40(x + 42, y + 1, 0x21);
        func_001520E0(D_801F36C0 + 0x1A0, D_801F0B90 + 0x1648, 16, 4, 2);
        func_0012AE10(slots, (u8 *)&g_legion_records[formation], g_legion_records[formation].formation);
        for (slot = 0; slot < 5; slot++)
            if (slots[slot] == D_801F3658)
                break;
        pos = D_80210217[g_legion_records[formation].formation][slot];
        {
            s32 col = (pos >> 4) * 3 + 42;
            s32 row = (pos & 15) + 1;
            func_00151F40(x + col, y + row, 0x36);
        }
    }
    if (member >= 100) {
        func_0004ef34(D_802195E0, x + 54, y + 18);
        func_0004ef34((void *)class_get_name(primary, secondary), x + 148, y + 18);
    } else {
        func_0004ef34(character, x + 54, y + 18);
        func_0004ef34((void *)class_get_name(primary, secondary), x + 148, y + 18);
    }
}
