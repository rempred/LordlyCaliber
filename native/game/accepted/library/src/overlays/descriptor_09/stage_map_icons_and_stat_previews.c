/*
 * Stage map icons, soldier HP groups and character stat previews.
 * The preview routines read the CharacterRecord prefix of player rows when the pool byte is
 * zero and scenario rows otherwise. They use member byte zero for indices of 100 or more.
 * Direct equipment readers expect an index valid in the chosen table.
 *
 * To tune a preview, check the class coefficient and the equipment selector separately. The
 * attack paths also apply one of three row factors. The member panel applies its fatigue
 * scale after these helpers return. None of these calculations writes back a stat.
 */
#include "game/character_equipment.h"
#include "game/equipment_data.h"
#include "game/ovl09_equipment_labels.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"
#include "game/icon_coordinate.h"
#include "game/ovl09_draw.h"
#include "game/ovl09_stat_tables.h"

typedef union {
    u16 entries[157];
    struct { u16 maximum; s16 values[156]; } pool;
} ScenarioPoolView;
extern ScenarioPoolView D_80190F82;

typedef float f32;

/* Equipment categories, item targets, conditions and formations. Keep the embedded text controls. */
static const char s_label_2E50[8] = "Sword";
static const char s_label_2E58[12] = "Greatsword";
static const char s_label_2E64[16] = "Thrusting Sword";
static const char s_label_2E74[24] = "\0161-Handed\020cAxe/Hammer\017";
static const char s_label_2E8C[24] = "\0162-Handed\020cAxe/Hammer\017";
static const char s_label_2EA4[12] = "Short Spear";
static const char s_label_2EB0[8] = "Spear";
static const char s_label_2EB8[8] = "Whip";
static const char s_label_2EC0[8] = "Claw";
static const char s_label_2EC8[4] = "Bow";
static const char s_label_2ECC[8] = "Mace";
static const char s_label_2ED4[8] = "Staff";
static const char s_label_2EDC[8] = "Doll";
static const char s_label_2EE4[16] = "Small Shield";
static const char s_label_2EF4[8] = "Shield";
static const char s_label_2EFC[12] = "Light Armor";
static const char s_label_2F08[8] = "Armor";
static const char s_label_2F10[16] = "Full Body Armor";
static const char s_label_2F20[8] = "Robe";
static const char s_label_2F28[8] = "Garment";
static const char s_label_2F30[8] = "Helm";
static const char s_label_2F38[12] = "Headgear";
static const char s_label_2F44[12] = "Spellbook";
static const char s_label_2F50[4] = "Fan";
static const char s_label_2F54[12] = "Accessory";
static const char s_label_2F60[12] = "Expendable:";
static const char s_label_2F6C[12] = "Valuable:";
static const char s_label_2F78[12] = "Curative";
static const char s_label_2F84[12] = "Supplement";
static const char s_label_2F90[8] = "Other";
static const char s_label_2F98[12] = "Portable";
static const char s_label_2FA4[12] = "Treasure";
static const char s_label_2FB0[4] = "-";
static const char s_label_2FB4[12] = "Character";
static const char s_label_2FC0[8] = "Unit";
static const char s_label_2FC8[12] = "Enemy Unit";
static const char s_label_2FD4[8] = "Sleep";
static const char s_label_2FDC[12] = "Paralyze";
static const char s_label_2FE8[8] = "Petrify";
static const char s_label_2FF0[12] = "Mobile Wall";
static const char s_label_2FFC[12] = "Right Ahead";
static const char s_label_3008[12] = "Left Ahead";
static const char s_label_3014[12] = "Grand Arrow";
static const char s_label_3020[12] = "Wedge Shift";
static const char s_label_302C[12] = "Dual Wedge";
static const char s_label_3038[16] = "Funnel Shift";
static const char s_label_3048[12] = "Wing Shift";

/* The class default readers use one based slot numbers. */
u8 class_get_front_row_attack_id(int primary_class, int secondary_class);
u8 class_get_middle_row_attack_id(int primary_class, int secondary_class);
u8 class_get_rear_row_attack_id(int primary_class, int secondary_class);
typedef u8 (*RowAttackReader)(int, int);

const EquipmentStatAdjustment D_80213054[6] = {
    equipment_get_strength_bonus,
    equipment_get_vitality_bonus,
    equipment_get_intelligence_bonus,
    equipment_get_mentality_bonus,
    equipment_get_agility_bonus,
    equipment_get_dexterity_bonus,
};
static const EquipmentSelector s_defaultEquipment[4] = {
    class_get_default_equipment_slot_0,
    class_get_default_equipment_slot_1,
    class_get_default_equipment_slot_2,
    class_get_default_equipment_slot_3,
};
static const RowAttackReader s_rowAttacks[3] = {
    class_get_front_row_attack_id,
    class_get_middle_row_attack_id,
    class_get_rear_row_attack_id,
};
static const AlternateEquipmentStatAdjustment D_80213088[6] = {
    equipment_get_physical_resistance_bonus,
    equipment_get_air_resistance_bonus,
    equipment_get_fire_resistance_bonus,
    equipment_get_earth_resistance_bonus,
    equipment_get_water_resistance_bonus,
    equipment_get_virtue_resistance_bonus,
};
const StageEquipmentLabels D_802130A0 = {
    equipment_get_bane_resistance_bonus,
    {
        s_label_2E50, s_label_2E58, s_label_2E64, s_label_2E74,
        s_label_2E8C, s_label_2EA4, s_label_2EB0, s_label_2EB8,
        s_label_2EC0, s_label_2EC8, s_label_2ECC, s_label_2ED4,
        s_label_2EDC, s_label_2EE4, s_label_2EF4, s_label_2EFC,
        s_label_2F08, s_label_2F10, s_label_2F20, s_label_2F28,
        s_label_2F30, s_label_2F38, s_label_2F44, s_label_2F50,
        s_label_2F54,
    },
};
const char *const D_80213108[5] = {
    s_label_2F60, s_label_2F60, s_label_2F60, s_label_2F6C,
    s_label_2F6C,
};
const char *const D_8021311C[5] = {
    s_label_2F78, s_label_2F84, s_label_2F90, s_label_2F98,
    s_label_2FA4,
};
const char *const D_80213130[4] = { s_label_2FB0, s_label_2FB4, s_label_2FC0, s_label_2FC8 };
const char *const D_80213140[7] = {
    s_ovl09EmptyLabel, s_label_2FD4, s_label_2FDC, s_label_2FE8,
    s_ovl09EmptyLabel, s_ovl09EmptyLabel, s_ovl09EmptyLabel,
};
const char *const D_8021315C[9] = {
    s_ovl09EmptyLabel, s_label_2FF0, s_label_2FFC, s_label_3008,
    s_label_3014, s_label_3020, s_label_302C, s_label_3038,
    s_label_3048,
};

extern CombatDrawCommand *gTitleCardDisplayListCursor;
extern u16 g_player_soldier_hp_table[];
extern u8 *D_801F0B90;
extern u8 D_80210258[];
extern u8 D_80213648[];

u8 class_get_physical_defense_coefficient(s32 primary_class_id, s32 secondary_class_id);
u8 class_get_magic_defense_coefficient(s32 primary_class_id, s32 secondary_class_id);
unsigned char class_get_physical_attack_coefficient(int, int);
unsigned char class_get_magic_attack_coefficient(int, int);

s16 stage_map_sum_equipment_stat_bonus(s32 side, s32 idx, s32 k);
void stage_map_get_character_class_ids(u8 table_mode, u8 character_index, u8 *cls, u8 *secondary_class_out);
u16 stage_map_get_effective_equipment(u8 table_mode, u8 character_index, u8 equipment_slot);
static u16 func_00152E8C(u8 table_mode, u8 character_index, u8 selector);

/* === Icon geometry and texture state === */
#define COORD(v) ((s16)((v) << 2))
#define CLAMPED(v) (COORD(v) > 0 ? COORD(v) : 0)
#define CORNER(x, y) (COMBAT_DRAW_FIELD(CLAMPED(x), 12, 12) | COMBAT_DRAW_FIELD(CLAMPED(y), 0, 12))
#define MIN_ZERO(v) ((v) < 0 ? (v) : 0)
#define CLIP_OFFSET(v) MIN_ZERO(((int)COORD(v) * 1024) >> 7)
#define CLIP_X(v) (COORD(v) < 0 ? CLIP_OFFSET(v) : 0)

#define ICON_PAIR(a, b) { \
    CombatDrawCommand *command = gTitleCardDisplayListCursor++; \
    command->first = (a); \
    command->second = (b); \
}

/*
 * Draw the indexed rectangle and advance its texture origin past clipped left or top pixels.
 */
void stage_map_draw_icon(s32 x, s32 y, s32 index) {
    Icon151 *icon = &D_80213180[(u16)index];

    ICON_PAIR(0xE7000000, 0);
    ICON_PAIR(0xE4000000 | COMBAT_DRAW_FIELD(CLAMPED(x + icon->w), 12, 12) |
        COMBAT_DRAW_FIELD(CLAMPED(y + icon->h), 0, 12), CORNER(x, y));
    ICON_PAIR(0xE1000000,
        COMBAT_DRAW_FIELD((icon->s << 5) - CLIP_X(x), 16, 16) |
        COMBAT_DRAW_FIELD((icon->t << 5) - (((y) << 2) < 0 ? CLIP_OFFSET(y) : 0), 0, 16));
    ICON_PAIR(0xF1000000, 0x04000400);
    ICON_PAIR(0xE7000000, 0);
}

#define ICON_TILE_MODE(prefix) ((prefix) | COMBAT_DRAW_FIELD(settings->cmt, 18, 2) | \
                        COMBAT_DRAW_FIELD(settings->maskt, 14, 4) | \
                        COMBAT_DRAW_FIELD(settings->cms, 8, 2) | \
                        COMBAT_DRAW_FIELD(settings->masks, 4, 4))
#define ICON_ROW_WORDS (1 > width / 16 ? 1 : width / 16)
#define ICON_LAST_WORD (((width * height + 3) >> 2) - 1)

/* Load a palette and indexed image with tile masks and wrap settings from D_80213588. */
void stage_map_load_icon_texture(void *palette, void *image, u16 width, u16 height, u16 mode) {
    TexMode151 *settings = &D_80213588[mode];

    ICON_PAIR(0xFD100000, (u32)palette);
    ICON_PAIR(0xE8000000, 0);
    ICON_PAIR(0xF5000100, 0x07000000);
    ICON_PAIR(0xE6000000, 0);
    ICON_PAIR(0xF0000000, 0x0703C000);
    ICON_PAIR(0xE7000000, 0);

    ICON_PAIR(0xFD500000, (u32)image);

    ICON_PAIR(0xF5500000, ICON_TILE_MODE(0x07000000));
    ICON_PAIR(0xE6000000, 0);
    ICON_PAIR(0xF3000000, 0x07000000 |
        COMBAT_DRAW_FIELD(ICON_LAST_WORD < 2047 ? ICON_LAST_WORD : 2047, 12, 12) |
        COMBAT_DRAW_FIELD((2048 + ICON_ROW_WORDS - 1) / ICON_ROW_WORDS, 0, 12));
    ICON_PAIR(0xE7000000, 0);
    ICON_PAIR(0xF5400000 | COMBAT_DRAW_FIELD(((width >> 1) + 7) >> 3, 9, 9), ICON_TILE_MODE(0));
    ICON_PAIR(0xF2000000, COMBAT_DRAW_FIELD((width - 1) << 2, 12, 12) |
                           COMBAT_DRAW_FIELD((height - 1) << 2, 0, 12));
}

#undef ICON_TILE_MODE
#undef ICON_ROW_WORDS
#undef ICON_LAST_WORD

/* Load the 256 entry palette at pal. */
void stage_map_load_palette_256(u32 pal) {
    ICON_PAIR(0xFD100000, pal);
    ICON_PAIR(0xE8000000, 0);
    ICON_PAIR(0xF5000100, 0x07000000);
    ICON_PAIR(0xE6000000, 0);
    ICON_PAIR(0xF0000000, 0x073FC000);
    ICON_PAIR(0xE7000000, 0);
}

/* Load the 16 entry palette at pal. */
void stage_map_load_palette_16(u32 pal) {
    ICON_PAIR(0xFD100000, pal);
    ICON_PAIR(0xE8000000, 0);
    ICON_PAIR(0xF5000100, 0x07000000);
    ICON_PAIR(0xE6000000, 0);
    ICON_PAIR(0xF0000000, 0x0703C000);
    ICON_PAIR(0xE7000000, 0);
}

/* Set quarter pixel bounds, mapping the exact 320 and 240 endpoints to 319 and 239. */
void stage_map_set_scissor(s32 x0, s32 y0, s32 x1, s32 y1) {
    ICON_PAIR(0xE7000000, 0);
    ICON_PAIR(0xED000000 |
        COMBAT_DRAW_FIELD((s32)((f32)(x0 < 0 ? 0 : x0) * 4.0f), 12, 12) |
        COMBAT_DRAW_FIELD((s32)((f32)(y0 < 0 ? 0 : y0) * 4.0f), 0, 12),
        COMBAT_DRAW_FIELD((s32)((f32)(x1 == 320 ? 319 : x1) * 4.0f), 12, 12) |
        COMBAT_DRAW_FIELD((s32)((f32)(y1 == 240 ? 239 : y1) * 4.0f), 0, 12));
    ICON_PAIR(0xE7000000, 0);
}

/* === Soldier health and defense previews === */
/*
 * Return one to three groups for the soldier HP entry at member. Each group covers the
 * integer part of maximum HP divided by three.
 */
u16 stage_map_count_soldier_hp_groups(u8 member)
{
    /* Retail reserves an eight-byte leaf frame without accessing it. */
    u8 frame_padding[8];
    u16 step = D_80190F82.pool.maximum / 3U;
    s32 remaining = g_player_soldier_hp_table[member];
    u16 groups = 0;

    /*
     * The first pass counts even at zero HP. A zero step with positive HP runs all three
     * passes.
     */
    do {
        remaining -= step;
        groups++;
    } while ((remaining > 0) & (groups < 3U));
    if (groups > 3U) groups = 3;
    return groups;
}

/* Sum the four effective equipment adjustments shared by both defense formulas. */
static inline s16 equipment_class_adjustment(u8 record_pool, u8 member_index)
{
    u8 primary_class;
    u8 secondary_class;
    s16 adjustment = 0;
    s32 slot;

    stage_map_get_character_class_ids(record_pool, member_index, &primary_class, &secondary_class);
    for (slot = 1; slot < 5; slot++) {
        adjustment += D_80213088[0](stage_map_get_effective_equipment(record_pool, member_index, slot));
    }
    return adjustment;
}

/*
 * Return physical defense for the member byte in record_pool. Equipped VIT and STR scale the
 * class coefficient, with a single conversion to u16 at the end.
 */
u16 stage_map_calc_preview_physical_defense(u8 record_pool, s32 member_index)
{
    CharacterRecord *record;
    u8 raw_index = member_index;
    u8 index = raw_index < 100 ? raw_index : 0;
    u8 primary_class;
    u8 secondary_class;
    float vitality;
    float strength;
    float class_coefficient;
    s16 equipment_adjustment;
    float value;
    float class_adjustment;

    if (record_pool == 0) {
        record = &g_player_character_records[index].record;
    } else {
        record = &g_scenario_character_records[index];
    }
    primary_class = record->primary_class_id;
    secondary_class = record->secondary_class_id;
    vitality = record->vitality + stage_map_sum_equipment_stat_bonus(record_pool, index, 1);
    strength = record->strength + stage_map_sum_equipment_stat_bonus(record_pool, index, 0);
    class_coefficient = class_get_physical_defense_coefficient(primary_class, secondary_class);
    equipment_adjustment = equipment_class_adjustment(record_pool, index);

    /* VIT adds one base multiple per 25 points and STR per 100. The factors multiply. */
    value = class_coefficient / 20.0f * (vitality + 25.0f) / 25.0f
        * (strength + 100.0f) / 100.0f;
    /*
     * Always take resistance from the secondary class. A combined value of 25 gives a factor
     * of 1.
     */
    class_adjustment = g_class_records[record->secondary_class_id].physical_resistance
        + equipment_adjustment;
    return value * (class_adjustment + 50.0f) / 75.0f;
}

/*
 * Return magic defense for the same pool and member convention. MEN and INT take the places
 * of VIT and STR, respectively.
 */
u16 stage_map_calc_preview_magic_defense(u8 record_pool, s32 member_index)
{
    CharacterRecord *record;
    u8 raw_index = member_index;
    u8 index = raw_index < 100 ? raw_index : 0;
    u8 primary_class;
    u8 secondary_class;
    float mentality;
    float intelligence;
    float class_coefficient;
    s16 equipment_adjustment;
    float value;
    float class_adjustment;

    if (record_pool == 0) {
        record = &g_player_character_records[index].record;
    } else {
        record = &g_scenario_character_records[index];
    }
    primary_class = record->primary_class_id;
    secondary_class = record->secondary_class_id;
    mentality = record->mentality + stage_map_sum_equipment_stat_bonus(record_pool, index, 3);
    intelligence = record->intelligence + stage_map_sum_equipment_stat_bonus(record_pool, index, 2);
    class_coefficient = class_get_magic_defense_coefficient(primary_class, secondary_class);
    equipment_adjustment = equipment_class_adjustment(record_pool, index);

    value = class_coefficient / 20.0f * (mentality + 25.0f) / 25.0f
        * (intelligence + 100.0f) / 100.0f;
    /* Magic defense also reads physical_resistance and uses the same equipment adjustment. */
    class_adjustment = g_class_records[record->secondary_class_id].physical_resistance
        + equipment_adjustment;
    return value * (class_adjustment + 50.0f) / 75.0f;
}

/* === Class defaults and equipped items === */
/*
 * Return the signed bonus for one stat across slots 1 through 4. The low byte of stat_index
 * selects a callback in D_80213054. The member index passes directly to each slot reader.
 */
s16 stage_map_sum_equipment_stat_bonus(s32 side, s32 member_index, s32 stat_index) {
    u8 cls;
    u8 base;
    s16 sum = 0;
    s32 slot;
    stage_map_get_character_class_ids(side, member_index, &cls, &base);
    for (slot = 1; slot < 5; slot++) {
        /* Sign extend each contribution before adding it to the halfword total. */
        sum += (s8)D_80213054[(u8)stat_index](stage_map_get_effective_equipment(side, member_index, slot));
    }
    return sum;
}

/* Read the two class IDs from the selected persistent character. */
void stage_map_get_character_class_ids(u8 table_mode, u8 character_index, u8 *primary_class_out, u8 *secondary_class_out)
{
  CharacterRecord *character;
  /* Both outputs come from row zero for member bytes outside the character range. */
  if (character_index >= 100)
  {
    character_index = 0;
  }
  if (!table_mode)
  {
    character = &g_player_character_records[character_index].record;
  }
  else
  {
    character = &g_scenario_character_records[character_index];
  }
  *primary_class_out = character->primary_class_id;
  *secondary_class_out = character->secondary_class_id;
}

/* Read an equipment slot with a class-default fallback. */
u16 stage_map_get_effective_equipment(u8 table_mode, u8 character_index, u8 equipment_slot) {
    CharacterRecord *character;
    u16 equipment_id;
    u8 cls;
    u8 secondary_class_id;
    if (table_mode == 0) {
        character = &g_player_character_records[character_index].record;
    } else {
        character = &g_scenario_character_records[character_index];
    }
    cls = character->primary_class_id;
    secondary_class_id = character->secondary_class_id;
    equipment_id = 0;
    /*
     * Selectors 1 through 4 address stored fields 0 through 3. Other selectors return zero.
     */
    switch (equipment_slot) {
        case 1:
            equipment_id = character->equipment_slot_0;
            break;
        case 2:
            equipment_id = character->equipment_slot_1;
            break;
        case 3:
            equipment_id = character->equipment_slot_2;
            break;
        case 4:
            equipment_id = character->equipment_slot_3;
            break;
    }
    /*
     * An empty valid slot inherits the class pair default for that same one based selector.
     */
    if (equipment_id == 0 && (equipment_slot != 0 & equipment_slot < 5)) {
        equipment_id = s_defaultEquipment[equipment_slot - 1](cls, secondary_class_id);
    }
    return equipment_id;
}

/* Sum the selected stat across all four class defaults, ignoring stored overrides. */
s16 stage_map_sum_class_equipment_stat_bonus(u8 side, u8 member_index, u8 stat_index) {
    s16 sum = 0;
    s32 slot;
    for (slot = 1; slot < 5; slot++) {
        sum += D_80213054[stat_index](func_00152E8C(side, member_index, slot));
    }
    return sum;
}

/* Read the selected class default through the class lookup table. */
static u16 func_00152E8C(u8 table_mode, u8 character_index, u8 selector) {
    CharacterRecord *character;
    if (table_mode == 0) {
        character = &g_player_character_records[character_index].record;
    } else {
        character = &g_scenario_character_records[character_index];
    }
    /* The caller supplies a valid slot from 1 through 4 and a valid member in this pool. */
    return s_defaultEquipment[selector - 1](character->primary_class_id, character->secondary_class_id);
}

/* Read an equipment slot directly from the persistent character. */
u16 stage_map_get_stored_equipment(u8 table_mode, u8 character_index, u8 equipment_slot) {
    CharacterRecord *character;
    u16 equipment_id;
    if (table_mode == 0) {
        character = &g_player_character_records[character_index].record;
    } else {
        character = &g_scenario_character_records[character_index];
    }
    /* An empty slot and an invalid selector both yield zero here, with no class lookup. */
    equipment_id = 0;
    switch (equipment_slot) {
        case 1:
            equipment_id = character->equipment_slot_0;
            break;
        case 2:
            equipment_id = character->equipment_slot_1;
            break;
        case 3:
            equipment_id = character->equipment_slot_2;
            break;
        case 4:
            equipment_id = character->equipment_slot_3;
            break;
    }
    return equipment_id;
}

/* === Attack previews by formation row === */
/* Sum signed equipment bonuses for the member already bounded by the attack preview. */
static inline s16 equipment_stat_bonus(u8 side, u8 member_index, u8 stat_index) {
    u8 cls;
    u8 base;
    s16 sum = 0;
    s32 slot;
    stage_map_get_character_class_ids(side, member_index, &cls, &base);
    for (slot = 1; slot < 5; slot++) {
        sum += (s8)D_80213054[stat_index](stage_map_get_effective_equipment(side, member_index, slot));
    }
    return sum;
}

/*
 * Return the dexterity attack preview. The member panel uses this path for categories 4 and
 * 5. The caller supplies kind in the range 0 through 2 for D_80214CC4.
 */
u16 stage_map_calc_preview_dexterity_attack_power(u8 side, u8 member, u8 kind) {
    Mult151 multipliers = D_80214CC4;
    CharacterRecord *character;
    u8 index;
    u8 primary_class;
    u8 secondary_class;
    f32 dex;
    f32 vit;
    f32 bonus;
    u16 result;
    index = member < PLAYER_CHARACTER_TABLE_COUNT ? member : 0;
    if (side == 0) {
        character = &g_player_character_records[index].record;
    } else {
        character = &g_scenario_character_records[index];
    }
    primary_class = character->primary_class_id;
    secondary_class = character->secondary_class_id;
    dex = character->dexterity;
    /* Selector 5 is added to VIT here. DEX itself enters the formula unchanged. */
    vit = character->vitality + equipment_stat_bonus(side, index, 5);
    bonus = equipment_stat_bonus(side, index, 0);
    /*
     * Add bonus 0 to the class term. Assigning to result drops the fraction before row
     * scaling.
     */
    result = (class_get_physical_attack_coefficient(primary_class, secondary_class) + bonus) / 20.0f
        * (dex + 50.0f) / 50.0f * (vit + 100.0f) / 100.0f;
    return result * multipliers.v[kind];
}

/*
 * Return physical attack for the selected pool and member. Use the same three row factors as
 * the dexterity path, with stored STR and adjusted DEX as multipliers.
 */
u16 stage_map_calc_preview_physical_attack_power(u8 side, u8 member, u8 kind) {
    Mult151 multipliers = D_80214CC4;
    CharacterRecord *character;
    u8 index;
    u8 primary_class;
    u8 secondary_class;
    f32 str;
    f32 dex;
    f32 bonus;
    u16 result;
    index = member < PLAYER_CHARACTER_TABLE_COUNT ? member : 0;
    if (side == 0) {
        character = &g_player_character_records[index].record;
    } else {
        character = &g_scenario_character_records[index];
    }
    primary_class = character->primary_class_id;
    secondary_class = character->secondary_class_id;
    str = character->strength;
    dex = character->dexterity + equipment_stat_bonus(side, index, 5);
    bonus = equipment_stat_bonus(side, index, 0);
    /*
     * The strength bonus modifies the class term. The raw STR factor gains one multiple per
     * 50.
     */
    result = (class_get_physical_attack_coefficient(primary_class, secondary_class) + bonus) / 20.0f
        * (str + 50.0f) / 50.0f * (dex + 100.0f) / 100.0f;
    /* Row scaling acts on a u16 intermediate and the return converts to u16 again. */
    return result * multipliers.v[kind];
}

/*
 * Return magic attack for the selected pool and member. Category 3 in the member panel uses
 * this path and a separate three element row table, D_80214CD0.
 */
u16 stage_map_calc_preview_magic_attack_power(u8 side, u8 member, u8 kind) {
    Mult151 multipliers = D_80214CD0;
    CharacterRecord *character;
    u8 index;
    u8 primary_class;
    u8 secondary_class;
    f32 intl;
    f32 men;
    f32 bonus;
    u16 result;
    index = member < PLAYER_CHARACTER_TABLE_COUNT ? member : 0;
    if (side == 0) {
        character = &g_player_character_records[index].record;
    } else {
        character = &g_scenario_character_records[index];
    }
    primary_class = character->primary_class_id;
    secondary_class = character->secondary_class_id;
    intl = character->intelligence;
    men = character->mentality + equipment_stat_bonus(side, index, 3);
    bonus = equipment_stat_bonus(side, index, 2);
    /* Bonus 2 augments the class term, bonus 3 augments MEN, and INT stays unadjusted. */
    result = (class_get_magic_attack_coefficient(primary_class, secondary_class) + bonus) / 20.0f
        * (intl + 50.0f) / 50.0f * (men + 100.0f) / 100.0f;
    /* As in the physical paths, kind indexes the table directly after truncation. */
    return result * multipliers.v[kind];
}

/* === Stored stats and digit graphics === */
/*
 * Return the stored stat before equipment. Selectors 0 through 5 use character field order,
 * others yield zero. Only the low bytes of alternate and member select the record.
 */
u16 stage_map_get_stored_character_stat(s32 alternate, s32 member, u8 stat)
{
    CharacterRecord *character;
    u16 value;
    u8 raw = member;
    u8 index = raw < 100 ? raw : 0;

    if ((u8)alternate == 0) character = &g_player_character_records[index].record;
    else character = &g_scenario_character_records[index];

    value = 0;
    switch (stat) {
    case 0: value = character->strength; break;
    case 1: value = character->vitality; break;
    case 2: value = character->intelligence; break;
    case 3: value = character->mentality; break;
    case 4: value = character->agility; break;
    case 5: value = character->dexterity; break;
    }
    return value;
}

/* Load the standard palette and the shared 64 by 64 digit sheet. */
void stage_map_load_digit_sheet(void) {
    ICON_PAIR(0xDE000000, (u32)D_80213648);
    stage_map_load_icon_texture(D_80210258, D_801F0B90 + 0x948, 0x40, 0x40, 2);
}
