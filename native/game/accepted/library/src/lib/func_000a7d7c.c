#include "game/army_org_class_panel_draw.h"
#include "game/character_record.h"

extern CombatDrawCommand D_06002470[], D_060025E8[], D_06002610[];
extern u8 D_8018ECE4[][6], D_80191010[];
int func_00043e18(int primary, int secondary);
extern u8 class_get_leadership(s32 primary, s32 secondary);
void func_000aa2ec(u8 kind, s32 x, s32 y);

#define ALTERNATE(id) (D_8018ECE4[id][0] & 0x80)

typedef struct {
    u8 reserved_00[0x14];
    u8 *icons;
    u8 reserved_18[8];
    u8 *large_portraits;
    u8 *small_portraits;
    u8 *alternate_portraits;
    u8 reserved_2C[0x48 - 0x2C];
    u8 *status_palettes;
    u8 *empty_hp_palettes;
} RosterImages;

#define IMAGES(menu) ((RosterImages *)(menu))

static inline void load_class_icon(u32 offset)
{
    {
        CombatDrawCommand *command = g_display_list_cursor;
        u32 address;

        command->first = 0xFD100000;
        address = (u32)(IMAGES(g_army_org_workspace)->icons + offset);
        g_display_list_cursor = command + 1;
        command->second = address;
    }
    COMBAT_DRAW_PAIR(0xF5100000, 0x07014060);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x077FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5102000, 0x00014060);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC07C);
}

static inline void draw_roster_member(s32 roster_index, u8 member, s32 x, s32 y)
{
    u8 primary, secondary, class_id, empty_hp, icon;
    s32 petrified, icon_bank;
    u8 *roster, *texture, *palette;
    if ((member != 0) & (member < PLAYER_CHARACTER_TABLE_COUNT)) {
        CharacterRecord *record = &g_player_character_records[member].record;
        primary = record->primary_class_id;
        secondary = record->secondary_class_id;
        icon = func_00043e18(primary, secondary);
        petrified = record->status_flags & CHARACTER_STATUS_PETRIFIED;
        empty_hp = record->hp == 0;
    } else {
        primary = 1;
        secondary = 1;
        icon = func_00043e18(1, 1);
        petrified = member ? D_80191010[member] & CHARACTER_STATUS_PETRIFIED : 0;
        empty_hp = 0;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    roster = g_army_org_workspace;
    if (((ArmyOrgWorkspace *)roster)->members[roster_index].kind == 3) {
        if (empty_hp) {
            palette = IMAGES(roster)->empty_hp_palettes + 0x400;
        } else if (petrified) {
            palette = IMAGES(roster)->status_palettes + 0x400;
        } else {
            palette = IMAGES(roster)->large_portraits + 0x200;
        }

        load_class_icon(0x3000);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06002470);
        func_00087dec(palette, IMAGES(g_army_org_workspace)->large_portraits + (icon * 0x380 + 0x400),
                      32, 28);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060025E8);
    } else {
        s32 primary_id = (u8)primary, secondary_id;
        class_id = secondary;
        secondary_id = (u8)class_id;
        if (g_class_records[primary_id].related_class_id == secondary_id) {
            class_id = primary;
        }
        icon_bank = 0;
        if (member) {
            icon_bank = class_get_leadership(primary_id, secondary_id) == 2 ? 2 : 1;
        }
        texture = ALTERNATE(class_id) ? IMAGES(g_army_org_workspace)->alternate_portraits
                                          : IMAGES(g_army_org_workspace)->small_portraits;
        if (empty_hp) {
            if (ALTERNATE(class_id)) {
                palette = IMAGES(g_army_org_workspace)->empty_hp_palettes + 0x200;
            } else {
                palette = IMAGES(g_army_org_workspace)->empty_hp_palettes;
            }
        } else if (petrified) {
            if (ALTERNATE(class_id)) {
                palette = IMAGES(g_army_org_workspace)->status_palettes + 0x200;
            } else {
                palette = IMAGES(g_army_org_workspace)->status_palettes;
            }
        } else {
            palette = texture + 0x200;
        }

        load_class_icon(icon_bank << 12);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06002470);
        func_00087dec(palette, texture + (icon * 0x180 + 0x400), 16, 24);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06002610);
    }
    roster = g_army_org_workspace;
    if (roster[0x1E2D] && roster[0x14D] == 1 && member == *(s16 *)(roster + 0x18A)) {
        func_000aa2ec(0, x, y);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
        COMBAT_DRAW_PAIR(0xE3000C00, 0x80000);
    }
}

void func_000a7d7c(s32 member, s32 x, s32 y)
{
    draw_roster_member(member, (u8)member, x, y);
}
