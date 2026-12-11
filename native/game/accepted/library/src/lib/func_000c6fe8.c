#include "game/army_org_sprite_preview.h"
#include "game/battle_clash.h"

u16 func_000b86f8(u8 member);
void army_org_load_class_sprite(s32 resource_index, s32 grayscale);

#define READ_SOLDIER_PREVIEW(member_id, out_secondary, out_primary, out_weapon, out_count,   \
                             out_status)                                                     \
    do {                                                                                     \
        (out_secondary) = 1;                                                                 \
        (out_primary) = 1;                                                                   \
        (out_weapon) = 0;                                                                    \
        (out_count) = func_000b86f8((u8)(member_id));                                        \
        (out_status) =                                                                       \
            g_player_soldier_pool.status_flags[(member_id) - ARMY_ORG_SOLDIER_MEMBER_START]; \
    } while (0)

void func_000c6fe8(u16 member)
{
    u8 primary, secondary, variant;
    s32 status, grayscale;
    s32 weapon;
    s32 count;
    s32 side;
    SpriteTable *table;
    u16 equipment;

    if (member == ARMY_ORG_EMPTY_SLOT) {
        return;
    }
    advance_sprite_preview();
    variant = D_801939D3;
    side = 1;
    if (member >= ARMY_ORG_SOLDIER_MEMBER_START) {
        READ_SOLDIER_PREVIEW(member, secondary, primary, weapon, count, status);
    } else {
        primary = g_player_character_records[member].record.primary_class_id;
        secondary = g_player_character_records[member].record.secondary_class_id;
        equipment = preview_weapon((u8)member);
        status = g_player_character_records[member].record.status_flags;
        weapon = equipment;
        count = 1;
    }
    grayscale = status & CHARACTER_STATUS_PETRIFIED;
    if (grayscale) {
        table = func_00070890(primary, secondary, variant, side, weapon, count);
        status = ARMY_ORG_SPRITE_PREVIEW->active;
        ARMY_ORG_SPRITE_PREVIEW->tables[status] = table;
    } else {
        table = func_00070864(primary, secondary, variant, side, weapon, count);
        ARMY_ORG_SPRITE_PREVIEW->tables[ARMY_ORG_SPRITE_PREVIEW->active] = table;
    }

    army_org_load_class_sprite(primary, grayscale);
}
