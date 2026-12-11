#include "game/army_org.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"

extern CombatDrawCommand D_06002470[], D_060025E8[], D_06002610[];
extern u8 D_8018ECE4[][6], D_80191010[];
int func_00043e18(int primary, int secondary);
void func_00087dec(void *palette, void *image, u16 width, u16 height);
u16 func_000b86f8(u8 member);

#define HALF(menu, off) (*(u16 *)((menu) + (off)))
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

static inline s8 roster_slot_id(const u8 *slot)
{
    return (s8)*slot;
}

void func_000a7658(u8 slot)
{
    u8 *menu;
    s8 member;
    u8 primary, secondary, class_id;
    u8 icon, empty_hp;
    s32 petrified;
    u8 *texture, *palette;
    u8 *roster, *overlay, *active_menu;

    COMBAT_DRAW_PAIR(0xE3001201, 0x3000);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xFA000000, -1);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(IMAGES(g_army_org_workspace)->icons + 0x1000));
    menu = g_army_org_workspace;
    COMBAT_DRAW_PAIR(0xF5100000, 0x07014060);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x077FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5102000, 0x14060);
    COMBAT_DRAW_PAIR(0xF2000000, 0xFC07C);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06002470);

    if (menu[0x9A] != 1 ||
        ((slot != HALF(menu, 0x19A) - 9 || !(HALF(menu, 0x12C) & 8)) &&
         (slot != HALF(menu, 0x19C) - 9 || (HALF(menu, 0x12C) & 8)))) {
        member = roster_slot_id(g_army_org_workspace + slot + 0x1A2A);
        if ((u8)member != ARMY_ORG_EMPTY_SLOT) {
            if ((u8)member >= PLAYER_CHARACTER_TABLE_COUNT) {
                secondary = 1;
                primary = 1;
                icon = func_000b86f8((u8)member) - 1;
                empty_hp = 0;
                petrified = D_80191010[(u8)member] & CHARACTER_STATUS_PETRIFIED;
            } else {
                CharacterRecord *record = &g_player_character_records[(u8)member].record;
                primary = record->primary_class_id;
                secondary = record->secondary_class_id;
                icon = func_00043e18(primary, secondary);
                petrified = record->status_flags & CHARACTER_STATUS_PETRIFIED;
                empty_hp = record->hp == 0;
            }
            roster = g_army_org_workspace;
            if (((ArmyOrgWorkspace *)roster)->members[(u8)member].kind == 3) {
                if (empty_hp) {
                    palette = IMAGES(roster)->empty_hp_palettes + 0x400;
                } else if (petrified) {
                    palette = IMAGES(roster)->status_palettes + 0x400;
                } else {
                    palette = IMAGES(roster)->large_portraits + 0x200;
                }
                func_00087dec(palette, IMAGES(g_army_org_workspace)->large_portraits + (icon * 0x380 + 0x400), 32, 28);
                COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060025E8);
            } else {
                class_id = (g_class_records[primary].related_class_id == secondary) ? primary : secondary;
                texture = ALTERNATE(class_id) ? IMAGES(roster)->alternate_portraits : IMAGES(roster)->small_portraits;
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
                func_00087dec(palette, texture + (icon * 0x180 + 0x400), 16, 24);
                COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06002610);
            }
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    }
    overlay = g_army_org_workspace;
    if (overlay[0x9A] == 1 && HALF(overlay, 0x19A) - 9 == slot) {
        member = roster_slot_id(overlay + 0x18B);
        if ((u8)member != ARMY_ORG_EMPTY_SLOT) {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xFA000000, -128);
            COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
            if ((u8)member >= PLAYER_CHARACTER_TABLE_COUNT) {
                secondary = 1;
                primary = 1;
                icon = func_000b86f8((u8)member) - 1;
            } else {
                primary = g_player_character_records[(u8)member].record.primary_class_id;
                secondary = g_player_character_records[(u8)member].record.secondary_class_id;
                icon = func_00043e18(primary, secondary);
            }
            active_menu = g_army_org_workspace;
            if (((ArmyOrgWorkspace *)active_menu)->members[(u8)member].kind == 3) {
                u8 *image = IMAGES(active_menu)->large_portraits;
                func_00087dec(image + 0x200, image + (icon * 0x380 + 0x400), 32, 28);
                COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060025E8);
            } else {
                u8 *selected_image;
                class_id = (g_class_records[primary].related_class_id == secondary) ? primary : secondary;
                selected_image = ALTERNATE(class_id) ? IMAGES(active_menu)->alternate_portraits : IMAGES(active_menu)->small_portraits;
                func_00087dec(selected_image + 0x200, selected_image + (icon * 0x180 + 0x400), 16, 24);
                COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06002610);
            }
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    }
}
