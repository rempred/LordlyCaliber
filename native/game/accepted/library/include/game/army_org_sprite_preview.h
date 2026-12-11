#ifndef OB64_GAME_ARMY_ORG_SPRITE_PREVIEW_H
#define OB64_GAME_ARMY_ORG_SPRITE_PREVIEW_H

#include "game/army_org.h"
#include "game/character_equipment.h"
#include "game/character_record.h"
#include "game/equipment_data.h"
#include "game/ovl01_sprite.h"

extern u8 D_801939D3;
void func_000c6fe8(u16 member);

typedef struct ArmyOrgSpritePreview {
    u8 reserved_0000[0x24EC];
    u16 active;
    u16 reserved_24EE;
    SpriteTable *tables[2];
} ArmyOrgSpritePreview;

#define ARMY_ORG_SPRITE_PREVIEW ((ArmyOrgSpritePreview *)g_army_org_workspace)

static inline void advance_sprite_preview(void)
{
    ArmyOrgSpritePreview *preview = ARMY_ORG_SPRITE_PREVIEW;
    SpriteTable *table;

    preview->active = !preview->active;
    table = preview->tables[preview->active];
    if (table) {
        func_000708f0(table);
        preview = ARMY_ORG_SPRITE_PREVIEW;
        preview->tables[preview->active] = 0;
    }
}

static inline u16 preview_weapon(u8 member)
{
    u16 slot0, slot1, slot2, slot3;

    slot0 = army_org_get_character_equipment(0, member, 1);
    slot1 = army_org_get_character_equipment(0, member, 2);
    slot2 = army_org_get_character_equipment(0, member, 3);
    slot3 = army_org_get_character_equipment(0, member, 4);
    return equipment_find_weapon(slot0, slot1, slot2, slot3);
}

#endif
