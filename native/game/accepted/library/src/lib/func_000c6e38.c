#include "game/army_org_sprite_preview.h"

void func_000c6e38(u16 member)
{
    u16 index = member;
    u8 variant;
    u8 primary, secondary;
    u16 weapon;
    SpriteTable *table;

    switch (g_player_character_records[index].record.secondary_class_id) {
    case 11: case 15: case 20: case 22: case 26: case 33: case 34:
        func_000c6fe8(member);
        break;
    default:
        advance_sprite_preview();
        variant = D_801939D3;
        primary = g_player_character_records[index].record.primary_class_id;
        secondary = g_player_character_records[index].record.secondary_class_id;
        weapon = preview_weapon((u8)index);
        table = func_000708c0(primary, secondary, variant, 1, weapon, 1);
        ARMY_ORG_SPRITE_PREVIEW->tables[ARMY_ORG_SPRITE_PREVIEW->active] = table;
        break;
    }
}
