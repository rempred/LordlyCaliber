/*
 * Campaign army presets used by func_0006b488. State 16 calls the nine squad builder
 * for list results 0, 1 and 3. State 18 calls the five squad builder on a D_8019C3A4
 * key match. States 31 and 33 can start with an empty roster.
 *
 * Each populated preset builds CharacterRecord56 rows before seeding equipment and
 * assigning MemberPlacement pairs. Keep class and level pairs, roster indices and
 * positions in sync. Row 0 supplies the soldier template. Only the nine squad path
 * builds LegionRecord entries.
 *
 * Set starting Goth in the selected builder. Both populated paths share equipment
 * stock D_8019C520 and ordinary item stock D_8019C618.
 */

#include "common/ob64_runtime_strings.h"
#include "game/army_org_inventory_menu.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/combat_draw_commands.h"
#include "game/ovl_17_menus.h"
#include "game/ovl_17_records.h"
#include "game/record_name_selection.h"

typedef struct { u8 rows[3][6]; } ByteRows;

typedef struct { u8 rows[8][6]; } PackedRows;

typedef struct { u8 id, count; } StockPreset;

typedef struct { u8 field, units[5]; } UnitList;

typedef struct { UnitList rows[2]; } UnitLists;

typedef struct {
    u8 element, alignment;
    u16 strength, vitality, intelligence, mentality, agility, dexterity;
} InitialStats;

typedef struct { u8 key, value; } ChoicePair;
typedef struct { u8 key; u8 padding[3]; s32 text; } ChoiceText;
typedef struct { u8 first, second, mode; } ChoiceMode;
typedef struct { s32 se[4]; } Sounds699;
typedef struct { u16 equipment; u8 quantity, pad; } EquipmentPreset;
typedef struct { u8 class_id; s8 level_adjustment; } ClassPreset;

CombatDrawCommand D_8019C1F0[4] = {
    { 0xE7000000, 0x00000000 },
    { 0xE200001C, 0x00504240 },
    { 0xFCFFFFFF, 0xFFFDF6FB },
    { 0xDF000000, 0x00000000 },
};
s32 D_8019C210[4] = { 54, 55, 56, 58 };
u8 D_8019C220[4] = { 0, 1, 2, 4 };
s32 D_8019C224[5] = { 54, 55, 56, 57, 58 };
u8 D_8019C238[8] = { 0, 1, 2, 3, 4, 0, 0, 0 };
u8 D_8019C240[4] = { 0, 0, 0, 0 };
u8 D_8019C244[4] = { 0, 0, 0, 0 };

/* Each menu group pairs a list of item IDs with a list of help text IDs. */
static s32 s_launch_mode_items[9] = { 59, 60, 61, 62, 63, 64, 65, 66, 67 };
static s32 s_five_squad_preset_items[17] = {
    69, 70, 71, 72, 74, 75, 77, 78, 79, 80, 81, 82,
    83, 84, 85, 86, 88,
};
static s32 s_empty_roster_items[2] = { 89, 90 };
static s32 s_nine_squad_preset_items[3] = { 91, 92, 93 };
MenuItems D_8019C2C4[] = {
    { s_launch_mode_items, 9 },
    { s_five_squad_preset_items, 17 },
    { s_empty_roster_items, 2 },
    { s_nine_squad_preset_items, 3 },
};
s32 D_8019C2E4[5] = { 2, 3, 4, 7, 5 };
static s32 s_launch_mode_text_ids[9] = { 38, 30, 31, 32, 33, 34, 35, 37, 36 };
static s32 s_five_squad_preset_text_ids[17] = {
    10, 11, 12, 13, 15, 16, 18, 19, 20, 21, 22, 23,
    24, 25, 26, 27, 29,
};
static s32 s_nine_squad_preset_text_ids[3] = { 49, 50, 51 };
static s32 s_empty_roster_text_ids[2] = { 52, 53 };
s32 *D_8019C374[] = {
    s_launch_mode_text_ids, s_five_squad_preset_text_ids,
    s_empty_roster_text_ids, s_nine_squad_preset_text_ids,
};
s32 D_8019C384[4] = { 35, 17, 33, 15 };
s32 D_8019C394[4] = { 35, 17, 31, 15 };
ChoicePair D_8019C3A4[] = {
    { 0, 1 }, { 1, 2 }, { 2, 3 }, { 4, 4 }, { 5, 5 }, { 7, 6 },
    { 8, 7 }, { 10, 8 }, { 13, 9 }, { 15, 10 }, { 16, 11 }, { 17, 13 },
};
ChoiceText D_8019C3BC[] = {
    { 3, { 0 }, 40 }, { 6, { 0 }, 43 }, { 9, { 0 }, 44 },
    { 11, { 0 }, 45 }, { 12, { 0 }, 46 }, { 14, { 0 }, 47 },
};
ChoiceMode D_8019C3EC[] = {
    { 1, 8, 49 }, { 1, 1, 49 }, { 2, 2, 49 }, { 3, 3, 49 },
    { 4, 4, 49 }, { 5, 5, 49 }, { 6, 6, 49 }, { 7, 7, 49 },
    { 8, 8, 49 }, { 10, 10, 49 },
};
static u8 s_pad_8019C40C[4] = { 0 };

static s16 s_viewport[2][4] = {
    { 640, 480, 511, 0 },
    { 640, 480, 511, 0 },
};
CombatDrawCommand D_8019C420[20] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xE200001C, 0x0F0A4000 },
    { 0xFC121824, 0xFF33FFFF },
    { 0xE2001E01, 0x00000001 },
    { 0xE3001801, 0x00000040 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE3000F00, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3001001, 0x00008000 },
    { 0xD7000002, 0x80008000 },
    { 0xDC080008, (u32)s_viewport },
    { 0xE7000000, 0x00000000 },
    { 0xED000000, 0x004FC3BC },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
u8 D_8019C4C0[64] = {
    0xFF, 0x60, 0x00, 0x78, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xC0, 0xC0, 0xC0, 0xFF,
    0xFF, 0x60, 0xFF, 0x88, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x53, 0xC0, 0x00, 0x00, 0x00, 0x3F,
    0x00, 0xA0, 0xFF, 0x88, 0x00, 0x00, 0x00, 0x00,
    0x6F, 0xC0, 0x53, 0xC0, 0x00, 0x00, 0x00, 0x3F,
    0x00, 0xA0, 0x00, 0x78, 0x00, 0x00, 0x00, 0x00,
    0x6F, 0xC0, 0x00, 0x00, 0x50, 0x50, 0x50, 0xFF,
};
s32 D_8019C500[4] = { 0, 1, 15, 0 };

static s8 s_scarlet_magi[16] = "Scarlet Magi";
static EquipmentPreset D_8019C520[] = {
    { 1, 10, 0 }, { 2, 10, 0 }, { 3, 10, 0 }, { 40, 10, 0 },
    { 41, 10, 0 }, { 48, 10, 0 }, { 49, 10, 0 }, { 50, 10, 0 },
    { 51, 10, 0 }, { 75, 10, 0 }, { 88, 10, 0 }, { 89, 10, 0 },
    { 94, 10, 0 }, { 95, 10, 0 }, { 102, 10, 0 }, { 103, 8, 0 },
    { 104, 5, 0 }, { 106, 1, 0 }, { 107, 1, 0 }, { 108, 1, 0 },
    { 109, 1, 0 }, { 113, 10, 0 }, { 114, 10, 0 }, { 117, 10, 0 },
    { 118, 10, 0 }, { 135, 10, 0 }, { 136, 10, 0 }, { 142, 10, 0 },
    { 144, 10, 0 }, { 145, 10, 0 }, { 154, 10, 0 }, { 155, 10, 0 },
    { 157, 10, 0 }, { 158, 10, 0 }, { 159, 10, 0 }, { 167, 10, 0 },
    { 168, 10, 0 }, { 169, 10, 0 }, { 177, 10, 0 }, { 178, 10, 0 },
    { 191, 10, 0 }, { 192, 10, 0 }, { 206, 10, 0 }, { 207, 10, 0 },
    { 220, 10, 0 }, { 221, 10, 0 }, { 222, 10, 0 }, { 231, 10, 0 },
    { 232, 10, 0 }, { 233, 10, 0 }, { 236, 10, 0 }, { 243, 10, 0 },
    { 244, 10, 0 }, { 245, 10, 0 }, { 246, 10, 0 }, { 247, 10, 0 },
    { 253, 10, 0 }, { 256, 10, 0 }, { 257, 10, 0 }, { 258, 10, 0 },
    { 259, 10, 0 }, { 260, 10, 0 },
};
static StockPreset D_8019C618[] = {
    { 1, 20 }, { 2, 20 }, { 4, 20 }, { 8, 5 },
    { 21, 3 }, { 22, 3 },
};

static ClassPreset D_8019C624[] = {
    { 163, 12 }, { 50, 4 }, { 50, 4 }, { 19, 4 }, { 19, 4 },
    { 34, 6 }, { 19, 5 }, { 23, 3 }, { 23, 3 }, { 28, 2 },
    { 28, 2 }, { 27, 5 }, { 17, 3 }, { 17, 3 }, { 21, 2 },
    { 21, 2 }, { 40, 5 }, { 7, 3 }, { 7, 3 }, { 72, 1 },
    { 32, 4 }, { 79, 1 }, { 80, 1 }, { 35, 6 }, { 19, 3 },
    { 19, 3 }, { 30, 5 }, { 70, 1 }, { 64, 2 }, { 22, 5 },
    { 41, 0 }, { 41, 0 }, { 26, 2 }, { 26, 2 },
};
static MemberPlacement D_8019C668[][5] = {
    { { 1, 1 }, { 2, 6 }, { 3, 8 }, { 4, 0 }, { 5, 2 } },
    { { 6, 4 }, { 100, 6 }, { 101, 8 }, { 102, 0 }, { 103, 2 } },
    { { 7, 4 }, { 8, 6 }, { 9, 8 }, { 10, 0 }, { 11, 2 } },
    { { 12, 1 }, { 13, 0 }, { 14, 2 }, { 15, 6 }, { 16, 8 } },
    { { 17, 7 }, { 18, 6 }, { 19, 8 }, { 20, 1 }, { 0, 0 } },
    { { 21, 1 }, { 22, 6 }, { 23, 8 }, { 0, 0 }, { 0, 0 } },
    { { 24, 7 }, { 104, 0 }, { 105, 2 }, { 25, 6 }, { 26, 8 } },
    { { 27, 0 }, { 28, 2 }, { 29, 7 }, { 0, 0 }, { 0, 0 } },
    { { 30, 1 }, { 31, 6 }, { 32, 8 }, { 33, 0 }, { 34, 2 } },
};

static ClassPreset D_8019C6C4[] = {
    { 163, 0 }, { 2, 0 }, { 2, 0 }, { 2, 0 }, { 4, 0 },
    { 4, 0 }, { 4, 0 }, { 5, 0 }, { 5, 0 }, { 6, 0 },
    { 9, 0 }, { 9, 0 }, { 11, 0 }, { 12, 0 }, { 12, 0 },
    { 13, 0 }, { 14, 0 }, { 15, 0 }, { 15, 0 }, { 16, 0 },
    { 17, 0 }, { 18, 0 }, { 39, 0 }, { 39, 0 }, { 39, 0 },
    { 51, 0 }, { 52, 0 }, { 56, 0 }, { 56, 0 }, { 57, 0 },
    { 58, 0 }, { 59, 0 }, { 59, 0 }, { 60, 0 }, { 69, 0 },
    { 71, 0 }, { 71, 0 }, { 75, 0 }, { 75, 0 }, { 78, 0 },
};
static MemberPlacement D_8019C714[][5] = {
    { { 1, 4 }, { 3, 6 }, { 4, 8 }, { 6, 0 }, { 7, 2 } },
    { { 9, 7 }, { 100, 3 }, { 101, 5 }, { 15, 1 }, { 0, 0 } },
    { { 19, 3 }, { 24, 7 }, { 25, 8 }, { 22, 1 }, { 0, 0 } },
    { { 12, 6 }, { 39, 8 }, { 37, 1 }, { 0, 0 }, { 0, 0 } },
    { { 17, 1 }, { 33, 6 }, { 29, 8 }, { 0, 0 }, { 0, 0 } },
};
static InitialStats D_8019C748[] = {
    { 3, 50, 78, 59, 62, 66, 68, 69 },
    { 3, 50, 67, 66, 55, 64, 48, 60 },
    { 4, 50, 72, 67, 55, 61, 55, 61 },
};
static s32 D_8019C774[3] = { 5, 3, 4 };
Sounds699 D_8019C780 = { { 0, 2, 8, 3 } };
u8 D_8019C790[8] = { 0x81, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };

extern const ByteRows D_8019C880;
extern const PackedRows D_8019C894;
extern u8 D_801939D0;
extern u8 D_801939D1;
extern u8 D_80196AA7[];
extern u8 g_character_roster_order[];
extern u8 D_80190F81;
extern s8 D_80196A58[];
extern s32 g_player_goth;
extern u8 D_80196AE9;
extern UnitLists D_8019C8C4;

void bzero(void *destination, unsigned int size);
s32 army_resolve_squad_movement_type(u8 first, u8 second, u8 third, u8 fourth, u8 fifth);

/* === Shared campaign reset === */

/*
 * Clear campaign data, inventory, army records and order arrays. Reinstall the two
 * sorting tables after clearing the block that contains their destinations.
 */
void campaign_menu_reset_army_and_campaign_data(void)
{
    ByteRows bytes;
    PackedRows packed;
    s32 row, col, output;

    D_801939D0 = 0;
    D_801939D1 = 0;
    bzero(D_80196A58, 0x94);
    /* Copy three rows of six single byte keys to campaign offset 0x7F. */
    bytes = D_8019C880;
    output = 0;
    for (row = 0; row < 3; row++) {
        for (col = 0; col < 6; col++) {
            D_80196A58[0x7f + output++] = bytes.rows[row][col];
        }
    }

    {
        s32 row, col, output;
        packed = D_8019C894;
        output = 0;
        for (row = 0; row < 8; row++) {
            for (col = 0; col < 6; col += 2) {
                /*
                 * Pack each even column into the low nibble and its
                 * neighbor into the high nibble.
                 */
                D_80196AA7[output++] = packed.rows[row][col] | (packed.rows[row][col + 1] << 4);
            }
        }
    }
    /*
     * These sizes cover 100 characters, 50 squads and 10 legions.
     * Squad order covers 30.
     */
    bzero(g_player_character_records, 0x15e0);
    bzero(g_squad_records, 0x4e2);
    bzero(g_legion_records, 0x6e);
    bzero(&g_player_soldier_pool, 0x16c);
    bzero(g_equipment_inventory, 0x458);
    bzero(g_item_inventory, 0xa0);
    bzero(g_army_legion_order, 10);
    bzero(g_army_squad_order, 0x1e);
    bzero(g_character_roster_order, 0x64);
}

/* === Starting inventory === */

/* Return the first zero ID among 278 equipment rows, or 0x1FF when full. */
static inline u16 find_empty_equipment_slot(void) {
    s32 i;
    for (i = 0; i < 0x116; i++) {
        if (g_equipment_inventory[i].equipment_id == 0) {
            return i;
        }
    }
    return 0x1FF;
}

/*
 * Read count stock records from src at a stride of four bytes. Then add an equipped
 * copy of each nonzero class default for every occupied row, including the soldier
 * template. Preset quantities describe stock before these additions.
 */
void campaign_menu_init_equipment_inventory(u8 *src, s32 count) {
    s32 i;
    s32 equipment_slot;
    for (i = 0; i < count; i++) {
        g_equipment_inventory[i].equipment_id = ((InventoryEntry *)src)[i].equipment_id;
        /*
         * The preset quantity is at byte 2. The live entry stores
         * total_count at byte 3.
         */
        g_equipment_inventory[i].total_count = src[i * sizeof(InventoryEntry) + 2];
    }
    for (i = 0; i < 100; i++) {
        u8 primary_class = g_player_character_records[i].record.primary_class_id;
        u8 secondary_class = g_player_character_records[i].record.secondary_class_id;
        if (primary_class == 0) {
            continue;
        }
        for (equipment_slot = 0; equipment_slot < 4; equipment_slot++) {
            u16 id = g_class_default_equipment_getters[equipment_slot](primary_class, secondary_class);
            u16 slot;
            if (id == 0) {
                continue;
            }
            /* Reuse an existing stack when present. New IDs need a free slot. */
            slot = inventory_find_equipment_index(id);
            if (slot == 0x1FF) {
                slot = find_empty_equipment_slot();
            }
            /* There is no second check for 0x1FF or cap on either byte increment. */
            g_equipment_inventory[slot].equipment_id = id;
            g_equipment_inventory[slot].equipped_count++;
            g_equipment_inventory[slot].total_count++;
        }
    }
}

/* === Squad placements === */

/*
 * Build count squads from five member and position pairs per row. Squad numbers
 * start at 1. Occupied slots keep the supplied position byte unchanged. Empty slots
 * contribute movement value zero.
 */
void campaign_menu_init_squads(MemberPlacement (*placements)[5], s32 count)
{
    u8 movement[5];
    s32 unit_index;
    u32 slot;

    for (unit_index = 0; unit_index < count; unit_index++) {
        g_squad_records[unit_index].number = unit_index + 1;
        g_squad_records[unit_index].flags = 1;
        for (slot = 0; slot < 5; slot++) {
            u8 member = placements[unit_index][slot].member;
            if (member == 0) {
                movement[slot] = 0;
            } else {
                u32 index;
                CharacterRecord *character;
                /*
                 * Each encoded soldier placement costs three reserves. The byte
                 * subtraction has no floor.
                 */
                if (member >= 100) {
                    D_80190F81 -= 3;
                }
                g_squad_records[unit_index].members[slot] = placements[unit_index][slot].member;
                g_squad_records[unit_index].positions[slot] = placements[unit_index][slot].position;
                index = placements[unit_index][slot].member;
                /*
                 * Keep IDs below 100 for movement lookup. Soldier IDs map to row 0
                 * only for this lookup.
                 */
                index &= -(index < 100U);
                character = &g_player_character_records[index].record;
                movement[slot] = class_get_movement_type(character->primary_class_id, character->secondary_class_id);
            }
        }
        /* The first priority present among the five inputs wins, with 7 as fallback. */
        g_squad_records[unit_index].field_18 =
            army_resolve_squad_movement_type(movement[0], movement[1], movement[2], movement[3], movement[4]);
    }
}

/* === Nine squads and two legions === */

/*
 * Start with 10000 Goth, the legion menu enabled and 50 soldiers before placement.
 * D_8019C624 supplies the 34 characters after the level 5 class 1 template.
 */
void campaign_menu_build_nine_squad_army(void)
{
    /* KMC shares the current unit index and the resulting group size. */
    u32 unit_or_size;
    s32 i;
    s32 character_count;
    s32 preset_index;
    u16 hp;

    campaign_menu_reset_army_and_campaign_data();
    strcpy_0002c950((unsigned char *)D_80196A58, (const unsigned char *)s_scarlet_magi);
    character_count = 35;
    preset_index = 0;
    g_player_goth = 10000;
    D_80196AE9 = 1;
    for (i = 0; i < character_count; i++) {
        CharacterRecord56 *entry = &g_player_character_records[i];
        CharacterRecord *character = &entry->record;
        s32 level;
        u8 base;

        if (i == 0) {
            character->primary_class_id = 1;
            level = 5;
        } else {
            /* Each pair holds a class ID and a signed adjustment to level 20. */
            ClassPreset *preset = &D_8019C624[preset_index];
            character->primary_class_id = preset->class_id;
            level = preset->level_adjustment + 20;
            preset_index++;
        }
        /*
         * Use the related class as secondary when present,
         * otherwise repeat the primary.
         */
        base = g_class_records[character->primary_class_id].related_class_id;
        if (base == 0) {
            base = character->primary_class_id;
        }
        character->level = level;
        character->secondary_class_id = base;
        entry->field_34 = i;
        character->equipment_slot_0 = 0;
        character->equipment_slot_1 = 0;
        character->equipment_slot_2 = 0;
        character->equipment_slot_3 = 0;
        /*
         * Generate stats at the stored byte level with all four explicit
         * equipment slots clear.
         */
        character_init_stats_to_level(character, character->level);
        character_assign_name(0, i);
    }
    for (i = 0; i < character_count; i++) {
        g_character_roster_order[i] = i;
    }

    {
        s32 reserve;
        /* Initialize all 120 HP and status entries regardless of the starting count. */
        hp = g_player_character_records[0].record.max_hp;
        g_player_soldier_pool.total_count = g_player_soldier_pool.reserve_count = 50;
        g_player_soldier_pool.max_hp = hp;
        for (reserve = 0; reserve < 120; reserve++) {
            g_player_soldier_pool.hp[reserve] = hp;
            g_player_soldier_pool.status_flags[reserve] = 0;
        }
    }
    /* Stock the same 62 equipment rows and six item rows as the five squad preset. */
    campaign_menu_init_equipment_inventory((u8 *)D_8019C520, 62);
    {
        s32 slot;
        StockPreset *stock = D_8019C618;
        for (slot = 0; slot < 6; slot++) {
            g_item_inventory[slot].field00 = stock[slot].id;
            g_item_inventory[slot].field03 = stock[slot].count;
        }
    }
    campaign_menu_init_squads(D_8019C668, 9);

    {
        /*
         * Each row supplies one formation and five squad indices into
         * the newly built squads.
         */
        UnitLists lists = D_8019C8C4;
        u8 movement[5];
        s32 group;
        s32 group_count = 2;
        for (group = 0; group < group_count; group++) {
            u32 slot;

            g_legion_records[group].number = group + 1;
            g_legion_records[group].flags = 1;
            g_legion_records[group].formation = lists.rows[group].field;
            for (slot = 0; slot < 5; slot++) {
                unit_or_size = lists.rows[group].units[slot];
                /* A vacant legion slot keeps ID 0xFF and contributes zero movement. */
                if (unit_or_size == 255) {
                    movement[slot] = 0;
                } else {
                    movement[slot] = g_squad_records[unit_or_size].field_18;
                }
                g_legion_records[group].squads[slot] = unit_or_size;
            }
            g_legion_records[group].move_type = army_resolve_squad_movement_type(movement[0], movement[1], movement[2], movement[3], movement[4]);
            {
                u32 pos;
                /*
                 * Subtract one per vacancy. The stored result is six plus the
                 * occupied slot count.
                 */
                unit_or_size = 11;
                for (pos = 0; pos < 5; pos++) {
                    unit_or_size -= g_legion_records[group].squads[pos] == 255;
                }
            }
            g_legion_records[group].field_0A = unit_or_size;
        }
    }
}

/* === Five squads with stat overrides === */

/*
 * Start with 10000 Goth, 30 soldiers before placement and the legion menu off. Build
 * the template and 40 characters, then overwrite selected stats before filling
 * squads. Legion records stay clear.
 */
void campaign_menu_build_five_squad_army(void)
{
    s32 i;
    s32 character_count;
    s32 preset_index;
    u16 hp;

    campaign_menu_reset_army_and_campaign_data();
    strcpy_0002c950((unsigned char *)D_80196A58, (const unsigned char *)s_scarlet_magi);
    character_count = 41;
    preset_index = 0;
    g_player_goth = 10000;
    D_80196AE9 = 0;
    for (i = 0; i < character_count; i++) {
        CharacterRecord56 *entry = &g_player_character_records[i];
        CharacterRecord *character = &entry->record;
        s32 level;
        u8 base;

        if (i == 0) {
            character->primary_class_id = 1;
            level = 5;
        } else {
            /* The signed adjustment in this table uses a base level of 7. */
            ClassPreset *preset = &D_8019C6C4[preset_index];
            character->primary_class_id = preset->class_id;
            level = preset->level_adjustment + 7;
            preset_index++;
        }
        /*
         * As in the larger formation, a zero related ID falls
         * back to the primary class.
         */
        base = g_class_records[character->primary_class_id].related_class_id;
        if (base == 0) {
            base = character->primary_class_id;
        }
        character->level = level;
        character->secondary_class_id = base;
        entry->field_34 = i;
        character->equipment_slot_0 = 0;
        character->equipment_slot_1 = 0;
        character->equipment_slot_2 = 0;
        character->equipment_slot_3 = 0;
        character_init_stats_to_level(character, character->level);
        character_assign_name(0, i);
    }
    for (i = 0; i < character_count; i++) {
        g_character_roster_order[i] = i;
    }

    {
        u32 row;
        /*
         * D_8019C774 selects the roster row for each D_8019C748 override. These
         * writes replace element, alignment and six stats while retaining generated
         * HP, level and luck.
         */
        InitialStats *stats = D_8019C748;
        for (row = 0; row < 3; row++) {
            CharacterRecord *character = &g_player_character_records[D_8019C774[row]].record;
            character->element = stats[row].element;
            character->alignment = stats[row].alignment;
            character->strength = stats[row].strength;
            character->vitality = stats[row].vitality;
            character->intelligence = stats[row].intelligence;
            character->mentality = stats[row].mentality;
            character->agility = stats[row].agility;
            character->dexterity = stats[row].dexterity;
        }
    }

    {
        s32 reserve;
        /*
         * Use row 0 max HP for every pool slot. Only the total and
         * reserve counts start at 30.
         */
        hp = g_player_character_records[0].record.max_hp;
        g_player_soldier_pool.total_count = g_player_soldier_pool.reserve_count = 30;
        g_player_soldier_pool.max_hp = hp;
        for (reserve = 0; reserve < 120; reserve++) {
            g_player_soldier_pool.hp[reserve] = hp;
            g_player_soldier_pool.status_flags[reserve] = 0;
        }
    }
    campaign_menu_init_equipment_inventory((u8 *)D_8019C520, 62);
    {
        s32 slot;
        StockPreset *stock = D_8019C618;
        for (slot = 0; slot < 6; slot++) {
            g_item_inventory[slot].field00 = stock[slot].id;
            g_item_inventory[slot].field03 = stock[slot].count;
        }
    }
    /*
     * Each nonempty position comes from D_8019C714. Soldier placements
     * reduce the 30 reserves.
     */
    campaign_menu_init_squads(D_8019C714, 5);
}

/* === Empty army start === */

/*
 * Reset the same arrays and copy the campaign name, then set 1000 Goth and clear the
 * legion menu flag. The caller supplies selector 51 or 52.
 */
void func_0006df34(void) {
    campaign_menu_reset_army_and_campaign_data();
    strcpy_0002c950((unsigned char *)D_80196A58, (const unsigned char *)s_scarlet_magi);
    g_player_goth = 1000;
    D_80196AE9 = 0;
}
