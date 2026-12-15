/*
 * Army organization equipment and power previews
 *
 * The low byte of table_mode selects CharacterRecord56 player rows for zero and
 * CharacterRecord scenario rows otherwise. A slot normally uses the stored ID at +0x2A
 * through +0x30, falling back to its class default on zero. The flags at workspace +0xA4 can
 * preview inventory gear (0x20) or all class defaults (0x80) without writing the character.
 *
 * For a stat edit, check the signed callbacks in table_000dbcd0 and which term receives the
 * bonus. For a row edit, check the three multipliers in each set and the category dispatch in
 * army_org_calc_member_row_attack_total. The menu applies its display limit of 999 elsewhere.
 */
#include "game/character_equipment.h"
#include "game/character_equipment_preview.h"
#include "game/character_record.h"

enum {
    EQUIPMENT_STRENGTH_ADJUSTMENT = 0,
    EQUIPMENT_VITALITY_ADJUSTMENT = 1,
    EQUIPMENT_INTELLIGENCE_ADJUSTMENT = 2,
    EQUIPMENT_MENTALITY_ADJUSTMENT = 3,
    EQUIPMENT_DEXTERITY_ADJUSTMENT = 5,
    EQUIPMENT_CLASS_ADJUSTMENT = 0
};

typedef float f32;

typedef struct PreviewStatMultipliers {
    f32 values[3];
} PreviewStatMultipliers;

/* The first two entries of this data owner are three-float preview multiplier sets. */

const PreviewStatMultipliers data_000dc600[] = {
    { { 1.05f, 1.0f, 0.95f } },
    { { 0.95f, 1.0f, 1.05f } },
};
const double D_801EFBB8 = 3.141592;
const double D_801EFBC0 = 180.0;
const double D_801EFBC8 = 0.66;

/* These paired class queries supply the two attack and two defense coefficients in order. */
u8 class_get_physical_attack_coefficient(s32 primary_class_id, s32 secondary_class_id);
u8 class_get_magic_attack_coefficient(s32 primary_class_id, s32 secondary_class_id);
u8 class_get_physical_defense_coefficient(s32 primary_class_id, s32 secondary_class_id);
u8 class_get_magic_defense_coefficient(s32 primary_class_id, s32 secondary_class_id);

/* === Character table reads === */
/*
 * Write both class bytes through the output pointers. A character index whose low byte is at
 * least 100 selects row zero.
 */
void army_org_get_character_class_ids(s32 table_mode, s32 character_index, u8 *primary_class_id,
                   u8 *secondary_class_id)
{
    /* A writable record preserves the load order if an output aliases it. */
    CharacterRecord *character;
    s32 index_mask;
    s32 checked_index;

    /*
     * Negating the comparison makes an all ones mask for a valid byte index and zero
     * otherwise.
     */
    index_mask = -((u8)character_index < CHARACTER_TABLE_CAPACITY);
    table_mode &= 0xFF;
    checked_index = character_index & index_mask;
    if (table_mode == 0) {
        character = &g_player_character_records[(u8)checked_index].record;
    } else {
        character = &g_scenario_character_records[(u8)checked_index];
    }

    *primary_class_id = character->primary_class_id;
    *secondary_class_id = character->secondary_class_id;
}

/*
 * Return a stored stat before equipment. Byte indices 0 through 5 select STR, VIT, INT, MEN,
 * AGI and DEX. Other selectors return zero. An out of range character byte uses row zero.
 */
u16 army_org_get_stored_character_stat(s32 table_mode, s32 character_index, s32 stat_index)
{
    u16 stat = 0;
    const CharacterRecord *character;
    s32 index_mask;
    s32 checked_index;

    index_mask = -((u8)character_index < CHARACTER_TABLE_CAPACITY);
    table_mode &= 0xFF;
    checked_index = character_index & index_mask;
    if (table_mode == 0) {
        character = &g_player_character_records[(u8)checked_index].record;
    } else {
        character = &g_scenario_character_records[(u8)checked_index];
    }

    switch ((u8)stat_index) {
    case 0:
        stat = character->strength;
        break;
    case 1:
        stat = character->vitality;
        break;
    case 2:
        stat = character->intelligence;
        break;
    case 3:
        stat = character->mentality;
        break;
    case 4:
        stat = character->agility;
        break;
    case 5:
        stat = character->dexterity;
        break;
    }
    return stat;
}

/* === Equipment bonuses === */
/*
 * Return the signed bonus from the four class defaults alone. Supply a valid character row
 * and a stat index from 0 through 5. Menu preview flags and stored overrides have no effect.
 */
s16 army_org_sum_class_equipment_stat_bonus(s32 table_mode, s32 character_index, s32 stat_index)
{
    s32 total = 0;
    s32 slot = 1;
    s32 army_offset;
    s32 scenario_offset;
    EquipmentStatAdjustment stat_adjustment;
    const EquipmentStatAdjustment *adjustment_base;
    const EquipmentStatAdjustment *adjustment_table;
    s32 selected_mode;
    u32 equipment_selector_base;

    selected_mode = table_mode & 0xFF;
    character_index &= 0xFF;
    army_offset = character_index * sizeof(CharacterRecord56);
    scenario_offset = character_index * sizeof(CharacterRecord);
    /* Subtract one entry so slot 1 selects the first of four default getters. */
    equipment_selector_base = (u32)g_army_org_default_equipment_getters - sizeof(EquipmentSelector);
    stat_index &= 0xFF;
    adjustment_base = table_000dbcd0;
    adjustment_table = &adjustment_base[stat_index];

    do {
        const CharacterRecord *character;
        /* Reuse the table-base temporary for the equipment lookup result. */
        u32 lookup_word;
        u8 callback_slot = slot;

        if (selected_mode == 0) {
            lookup_word = (u32)g_player_character_records;
            character = (const CharacterRecord *)(army_offset + lookup_word);
        } else {
            lookup_word = (u32)g_scenario_character_records;
            character = (const CharacterRecord *)(scenario_offset + lookup_word);
        }

        if (callback_slot == 0) {
            lookup_word = 0;
        } else {
            lookup_word = (*(EquipmentSelector *)(equipment_selector_base
                + callback_slot * sizeof(EquipmentSelector)))(
                character->primary_class_id, character->secondary_class_id);
        }
        slot++;
        /*
         * No adjustment is requested for an empty default. The callback returns a signed
         * byte.
         */
        if ((u16)lookup_word != 0) {
            stat_adjustment = *adjustment_table;
            total += stat_adjustment((u16)lookup_word);
        }
    } while (slot < 5);

    return (s16)total;
}

/*
 * Return the sum of signed stat adjustments for the previewed loadout. Compute each slot
 * independently and skip ID zero. The caller supplies a valid character row and stat
 * selector.
 */
s16 army_org_sum_preview_stat_bonus(s32 table_mode, s32 character_index, s32 stat_index)
{
    s32 total = 0;
    s32 slot;
    u8 original_index = character_index;
    CharacterRecord *checked_character;
    u8 primary_value;
    volatile u8 class_ids[2];
    volatile u8 *primary_class_out;
    s32 selected_mode;
    s32 adjustment_index;
    s32 army_offset;
    s32 scenario_offset;
    u32 army_base;
    u32 equipment_selector_base;
    const EquipmentStatAdjustment *adjustment_base;
    const EquipmentStatAdjustment *adjustment_table;

    /* Keep the checked index and then its record address in the same temporary for KMC. */
    character_index &= -(original_index < CHARACTER_TABLE_CAPACITY);
    /* Retail writes both class bytes to the stack, even though this sum does not read them. */
    primary_class_out = &class_ids[0];
    if ((u8)table_mode == 0) {
        character_index = (s32)&g_player_character_records[(u8)character_index].record;
    } else {
        character_index = (s32)&g_scenario_character_records[(u8)character_index];
    }

    checked_character = (CharacterRecord *)character_index;
    slot = 1;
    selected_mode = table_mode & 0xFF;
    /*
     * Both equipment offsets still use the original byte index despite the class read above.
     */
    army_offset = original_index * sizeof(CharacterRecord56);
    army_base = (u32)g_player_character_records;
    primary_value = checked_character->primary_class_id;
    scenario_offset = original_index * sizeof(CharacterRecord);
    equipment_selector_base = (u32)g_army_org_default_equipment_getters - sizeof(EquipmentSelector);
    adjustment_index = stat_index & 0xFF;
    adjustment_base = table_000dbcd0;
    adjustment_table = &adjustment_base[adjustment_index];
    *primary_class_out = primary_value;
    class_ids[1] = checked_character->secondary_class_id;

    do {
        u32 equipment_id;
        s32 slot_word = slot;
        u8 *preview_state;
        u16 preview_flags;
        u32 adjustment_argument;
        u32 class_equipment;
        s16 stored_equipment;

        /* An empty stored field falls back to the class default before preview selection. */
        equipment_id = get_slot_equipment(selected_mode, army_offset, scenario_offset,
            army_base, equipment_selector_base, slot_word);

        /* Keep the stored halfword separate from the word passed through preview selection. */
        stored_equipment = (s16)equipment_id;
        preview_state = g_army_org_workspace;
        preview_flags = *(u16 *)(preview_state + PREVIEW_FLAGS_OFFSET);
        adjustment_argument = (u16)stored_equipment;
        /* Inventory preview takes precedence even when both preview bits are set. */
        if (preview_flags & PREVIEW_FLAG_INVENTORY) {
            /* An empty effective slot cannot gain an item through this preview. */
            if (stored_equipment == 0) {
                goto empty_preview_slot;
            }
            /*
             * Only the slot selected at +0x1E20 changes. Slots start at 1. The signed cursor
             * at +0x1BDA selects a halfword at +0x1BEE, which in turn selects an inventory
             * row.
             */
            if (slot == *(u16 *)(preview_state + PREVIEW_EQUIPMENT_SLOT_OFFSET)) {
                s16 selection_index = *(s16 *)(preview_state + PREVIEW_SELECTION_INDEX_OFFSET);
                u16 inventory_index = ((u16 *)(preview_state + PREVIEW_INVENTORY_INDICES_OFFSET))[selection_index];

                adjustment_argument = g_equipment_inventory[inventory_index].equipment_id;
            }
        } else if (preview_flags & PREVIEW_FLAG_CLASS_EQUIPMENT) {
            /*
             * Class preview ignores all four overrides. Retain the full callback result until
             * the final halfword conversion.
             */
            class_equipment = get_default_equipment(selected_mode, army_offset,
                scenario_offset, army_base, equipment_selector_base, slot);
            adjustment_argument = class_equipment;
        }

        slot++;
        if ((u16)adjustment_argument != 0) {
            total += (*adjustment_table)((u16)adjustment_argument);
        }
        continue;

    /* Keep this increment on the taken edge of the empty-slot branch. */
    empty_preview_slot:
        slot++;
    } while (slot < 5);

    return (s16)total;
}

/*
 * Return the signed sum from the alternate callback indexed by the low byte of stat_index.
 * The table declares eight entries. Both defense previews use entry zero.
 */
s16 army_org_sum_preview_resistance_bonus(s32 table_mode, s32 character_index, s32 stat_index)
{
    s32 total = 0;
    s32 updated_total;
    s32 slot;
    u8 original_index = character_index;
    CharacterRecord *checked_character;
    u8 primary_value;
    volatile u8 class_ids[2];
    volatile u8 *primary_class_out;
    s32 selected_mode;
    s32 adjustment_index;
    s32 army_offset;
    s32 scenario_offset;
    u32 army_base;
    u32 equipment_selector_base;
    const AlternateEquipmentStatAdjustment *adjustment_base;
    const AlternateEquipmentStatAdjustment *adjustment_table;

    /* Keep the checked index and then its record address in the same temporary for KMC. */
    character_index &= -(original_index < CHARACTER_TABLE_CAPACITY);
    /* Retail writes both class bytes to the stack, even though this sum does not read them. */
    primary_class_out = &class_ids[0];
    if ((u8)table_mode == 0) {
        character_index = (s32)&g_player_character_records[(u8)character_index].record;
    } else {
        character_index = (s32)&g_scenario_character_records[(u8)character_index];
    }

    checked_character = (CharacterRecord *)character_index;
    slot = 1;
    selected_mode = table_mode & 0xFF;
    /* As in the stat sum, the equipment reads require a valid original index. */
    army_offset = original_index * sizeof(CharacterRecord56);
    army_base = (u32)g_player_character_records;
    primary_value = checked_character->primary_class_id;
    scenario_offset = original_index * sizeof(CharacterRecord);
    equipment_selector_base = (u32)g_army_org_default_equipment_getters - sizeof(EquipmentSelector);
    adjustment_index = stat_index & 0xFF;
    adjustment_base = D_801EF2B0;
    adjustment_table = &adjustment_base[adjustment_index];
    *primary_class_out = primary_value;
    class_ids[1] = checked_character->secondary_class_id;

    do {
        u32 equipment_id;
        s32 slot_word = slot;
        u8 *preview_state;
        u16 preview_flags;
        u32 adjustment_argument;
        u32 class_equipment;
        s16 stored_equipment;

        equipment_id = get_slot_equipment(selected_mode, army_offset, scenario_offset,
            army_base, equipment_selector_base, slot_word);

        /* Keep the stored halfword separate from the word passed through preview selection. */
        stored_equipment = (s16)equipment_id;
        preview_state = g_army_org_workspace;
        preview_flags = *(u16 *)(preview_state + PREVIEW_FLAGS_OFFSET);
        adjustment_argument = (u16)stored_equipment;
        /*
         * Apply the same inventory priority and occupied slot requirement as the stat
         * preview.
         */
        if (preview_flags & PREVIEW_FLAG_INVENTORY) {
            if (stored_equipment != 0 && slot == *(u16 *)(preview_state + PREVIEW_EQUIPMENT_SLOT_OFFSET)) {
                s16 selection_index = *(s16 *)(preview_state + PREVIEW_SELECTION_INDEX_OFFSET);
                u16 inventory_index = ((u16 *)(preview_state + PREVIEW_INVENTORY_INDICES_OFFSET))[selection_index];

                adjustment_argument = g_equipment_inventory[inventory_index].equipment_id;
            }
        } else {
            if (preview_flags & PREVIEW_FLAG_CLASS_EQUIPMENT) {
                /* Preserve the full callback result until the final halfword conversion. */
                class_equipment = get_default_equipment(selected_mode, army_offset,
                    scenario_offset, army_base, equipment_selector_base, slot);
                adjustment_argument = class_equipment;
            }
        }

        /*
         * Here the callback runs four times, including for zero IDs. Its result for zero
         * contributes to the total.
         */
        /* Keep the new sum available to the return path while the latch updates total. */
        updated_total = total
            + (*adjustment_table)((u16)adjustment_argument);
        slot++;
        total = updated_total;
    } while (slot < 5);

    return (s16)updated_total;
}

/* === Attack power per hit === */
/*
 * Return the preview for categories 4 and 5. Use raw dexterity in the first factor and
 * adjusted vitality in the second. multiplier_index selects row 0, 1 or 2 in set zero.
 */
u16 army_org_calc_preview_dexterity_attack_power(u8 table_mode, u8 character_index, u8 multiplier_index)
{
    PreviewStatMultipliers multipliers = data_000dc600[0];
    CharacterRecord *character;
    u8 selected_mode;
    u8 selected_index;
    u8 primary_class_id;
    u8 secondary_class_id;
    f32 dexterity;
    f32 vitality;
    f32 equipment_adjustment;
    u16 unscaled;

    /* Normalize before calling the bonus helpers so both stats and gear use the same row. */
    character_index = character_index < CHARACTER_TABLE_CAPACITY ? character_index : 0;
    if ((u8)table_mode == 0) {
        character = &g_player_character_records[(u8)character_index].record;
    } else {
        character = &g_scenario_character_records[(u8)character_index];
    }

    selected_mode = table_mode;
    selected_index = character_index;
    primary_class_id = character->primary_class_id;
    secondary_class_id = character->secondary_class_id;
    dexterity = character->dexterity;
    /* The dexterity bonus goes to vitality here. Raw dexterity above stays unchanged. */
    vitality = character->vitality + army_org_sum_preview_stat_bonus(
        selected_mode, selected_index, EQUIPMENT_DEXTERITY_ADJUSTMENT);
    /* The strength bonus increases the physical coefficient before division by 20. */
    equipment_adjustment = army_org_sum_preview_stat_bonus(
        selected_mode, selected_index, EQUIPMENT_STRENGTH_ADJUSTMENT);
    /* All three attacks narrow to u16 here and again after the row multiplier. */
    unscaled = (class_get_physical_attack_coefficient(primary_class_id, secondary_class_id) + equipment_adjustment)
        / 20.0f * (dexterity + 50.0f) / 50.0f * (vitality + 100.0f) / 100.0f;
    return unscaled * multipliers.values[(u8)multiplier_index];
}

/*
 * Return physical power per hit using the same coefficient and multiplier set as the
 * dexterity path. The two factors use raw strength and adjusted dexterity.
 */
u16 army_org_calc_preview_physical_attack_power(u8 table_mode, u8 character_index, u8 multiplier_index)
{
    PreviewStatMultipliers multipliers = data_000dc600[0];
    CharacterRecord *character;
    u8 selected_mode;
    u8 selected_index;
    u8 primary_class_id;
    u8 secondary_class_id;
    f32 strength;
    f32 dexterity;
    f32 equipment_adjustment;
    u16 unscaled;

    character_index = character_index < CHARACTER_TABLE_CAPACITY ? character_index : 0;
    if ((u8)table_mode == 0) {
        character = &g_player_character_records[(u8)character_index].record;
    } else {
        character = &g_scenario_character_records[(u8)character_index];
    }

    selected_mode = table_mode;
    selected_index = character_index;
    primary_class_id = character->primary_class_id;
    secondary_class_id = character->secondary_class_id;
    /*
     * Gear strength goes into the coefficient while gear dexterity augments the character
     * stat.
     */
    strength = character->strength;
    dexterity = character->dexterity + army_org_sum_preview_stat_bonus(
        selected_mode, selected_index, EQUIPMENT_DEXTERITY_ADJUSTMENT);
    equipment_adjustment = army_org_sum_preview_stat_bonus(
        selected_mode, selected_index, EQUIPMENT_STRENGTH_ADJUSTMENT);
    /* Each 50 strength or 100 adjusted dexterity adds one to its respective factor. */
    unscaled = (class_get_physical_attack_coefficient(primary_class_id, secondary_class_id) + equipment_adjustment)
        / 20.0f * (strength + 50.0f) / 50.0f * (dexterity + 100.0f) / 100.0f;
    return unscaled * multipliers.values[(u8)multiplier_index];
}

/*
 * Return magic power per hit for category 3. Use raw intelligence, adjusted mentality and
 * multiplier set 1 for the selected row.
 */
u16 army_org_calc_preview_magic_attack_power(u8 table_mode, u8 character_index, u8 multiplier_index)
{
    PreviewStatMultipliers multipliers = data_000dc600[1];
    CharacterRecord *character;
    u8 selected_mode;
    u8 selected_index;
    u8 primary_class_id;
    u8 secondary_class_id;
    f32 intelligence;
    f32 mentality;
    f32 equipment_adjustment;
    u16 unscaled;

    character_index = character_index < CHARACTER_TABLE_CAPACITY ? character_index : 0;
    if ((u8)table_mode == 0) {
        character = &g_player_character_records[(u8)character_index].record;
    } else {
        character = &g_scenario_character_records[(u8)character_index];
    }

    selected_mode = table_mode;
    selected_index = character_index;
    primary_class_id = character->primary_class_id;
    secondary_class_id = character->secondary_class_id;
    intelligence = character->intelligence;
    /*
     * Mentality gear modifies the second factor. Intelligence gear modifies the coefficient.
     */
    mentality = character->mentality + army_org_sum_preview_stat_bonus(
        selected_mode, selected_index, EQUIPMENT_MENTALITY_ADJUSTMENT);
    equipment_adjustment = army_org_sum_preview_stat_bonus(
        selected_mode, selected_index, EQUIPMENT_INTELLIGENCE_ADJUSTMENT);
    unscaled = (class_get_magic_attack_coefficient(primary_class_id, secondary_class_id) + equipment_adjustment)
        / 20.0f * (intelligence + 50.0f) / 50.0f * (mentality + 100.0f) / 100.0f;
    /* Row scaling applies to the integer intermediate, before the caller counts attacks. */
    return unscaled * multipliers.values[(u8)multiplier_index];
}

/* === Defense previews === */
/*
 * Return physical defense from adjusted vitality and strength. Scale by the combined
 * resistance before converting to u16. Defense has no row multiplier or intermediate integer
 * conversion.
 */
u16 army_org_calc_preview_physical_defense(u8 table_mode, u8 character_index)
{
    CharacterRecord *character;
    u8 selected_mode;
    u8 selected_index;
    u8 primary_class_id;
    u8 secondary_class_id;
    f32 vitality;
    f32 strength;
    f32 class_coefficient;
    s16 equipment_adjustment;
    f32 preview_value;
    f32 class_adjustment;

    character_index = character_index < CHARACTER_TABLE_CAPACITY ? character_index : 0;
    if ((u8)table_mode == 0) {
        character = &g_player_character_records[(u8)character_index].record;
    } else {
        character = &g_scenario_character_records[(u8)character_index];
    }

    selected_mode = table_mode;
    selected_index = character_index;
    primary_class_id = character->primary_class_id;
    secondary_class_id = character->secondary_class_id;
    vitality = character->vitality + army_org_sum_preview_stat_bonus(
        selected_mode, selected_index, EQUIPMENT_VITALITY_ADJUSTMENT);
    strength = character->strength + army_org_sum_preview_stat_bonus(
        selected_mode, selected_index, EQUIPMENT_STRENGTH_ADJUSTMENT);
    class_coefficient = class_get_physical_defense_coefficient(primary_class_id, secondary_class_id);
    equipment_adjustment = army_org_sum_preview_resistance_bonus(
        selected_mode, selected_index, EQUIPMENT_CLASS_ADJUSTMENT);

    /* Each 25 adjusted vitality or 100 adjusted strength adds one to its respective factor. */
    preview_value = class_coefficient / 20.0f
        * (vitality + 25.0f) / 25.0f * (strength + 100.0f) / 100.0f;
    /*
     * The coefficient takes a class pair. Resistance always comes from secondary class +0x25.
     */
    class_adjustment = g_class_records[character->secondary_class_id].physical_resistance
        + equipment_adjustment;
    /* A combined resistance of 25 makes this final factor one. */
    return preview_value * (class_adjustment + 50.0f) / 75.0f;
}

/*
 * Return magic defense using adjusted mentality in the 25 point factor and adjusted
 * intelligence in the 100 point factor. Use the same resistance calculation as physical
 * defense.
 */
u16 army_org_calc_preview_magic_defense(u8 table_mode, u8 character_index)
{
    CharacterRecord *character;
    u8 selected_mode;
    u8 selected_index;
    u8 primary_class_id;
    u8 secondary_class_id;
    f32 mentality;
    f32 intelligence;
    f32 class_coefficient;
    s16 equipment_adjustment;
    f32 preview_value;
    f32 class_adjustment;

    character_index = character_index < CHARACTER_TABLE_CAPACITY ? character_index : 0;
    if ((u8)table_mode == 0) {
        character = &g_player_character_records[(u8)character_index].record;
    } else {
        character = &g_scenario_character_records[(u8)character_index];
    }

    selected_mode = table_mode;
    selected_index = character_index;
    primary_class_id = character->primary_class_id;
    secondary_class_id = character->secondary_class_id;
    mentality = character->mentality + army_org_sum_preview_stat_bonus(
        selected_mode, selected_index, EQUIPMENT_MENTALITY_ADJUSTMENT);
    intelligence = character->intelligence + army_org_sum_preview_stat_bonus(
        selected_mode, selected_index, EQUIPMENT_INTELLIGENCE_ADJUSTMENT);
    class_coefficient = class_get_magic_defense_coefficient(primary_class_id, secondary_class_id);
    /* EQUIPMENT_CLASS_ADJUSTMENT selects alternate callback zero for both defenses. */
    equipment_adjustment = army_org_sum_preview_resistance_bonus(
        selected_mode, selected_index, EQUIPMENT_CLASS_ADJUSTMENT);

    preview_value = class_coefficient / 20.0f
        * (mentality + 25.0f) / 25.0f * (intelligence + 100.0f) / 100.0f;
    /* Even this magic preview reads physical_resistance directly from the secondary row. */
    class_adjustment = g_class_records[character->secondary_class_id].physical_resistance
        + equipment_adjustment;
    return preview_value * (class_adjustment + 50.0f) / 75.0f;
}

/* === Roster equipment count === */
/*
 * Add matching effective slots to count from member_index through player row 99 at address.
 * Only a nonzero secondary class is required. Neither locks nor preview flags filter the
 * scan.
 */
static inline s32 count_roster_equipment(u16 equipment, u16 count, s32 member_index, u32 address)
{
    CharacterRecord56 *record;
    u32 held;
    s32 slot;
    u32 players;

    /* Reuse the incoming address for the selector table after saving the roster base. */
    players = address;
    address = (u32)g_army_org_default_equipment_getters - sizeof(EquipmentSelector);
    record = (CharacterRecord56 *)players + member_index;
    while (member_index < PLAYER_CHARACTER_TABLE_COUNT) {
        if (record->record.secondary_class_id) {
            for (slot = 1; slot <= 4; slot++) {
                u8 slot_number = slot;
                const CharacterRecord *character =
                    (const CharacterRecord *)((u8)member_index * sizeof(CharacterRecord56) + players);
                s32 primary = character->primary_class_id,
                    secondary = character->secondary_class_id;
                u32 equipment_id, lookup;
                switch (slot_number) {
                case 1:
                    equipment_id = character->equipment_slot_0;
                    break;
                case 2:
                    equipment_id = character->equipment_slot_1;
                    break;
                case 3:
                    equipment_id = character->equipment_slot_2;
                    break;
                default:
                    equipment_id = character->equipment_slot_3;
                    break;
                }
                /*
                 * Use the default only when the stored ID is zero. A hidden default adds no
                 * match.
                 */
                if ((u16)equipment_id == 0) {
                    lookup = slot_number;
                    if ((lookup != 0) & (lookup < 5)) {
                        equipment_id = (*(EquipmentSelector *)(address +
                                                               lookup * sizeof(EquipmentSelector)))(
                            (u8)primary, (u8)secondary);
                    }
                }
                /*
                 * Each slot counts separately. Searching for zero can count empty effective
                 * slots.
                 */
                held = (u16)equipment_id;
                if (held == equipment) {
                    count++;
                }
            }
        }
        member_index++;
        record++;
    }
    return count;
}

/* Return the number of matching slots across players 1 through 99, including defaults. */
s32 army_org_count_roster_equipment_matches(u16 equipment)
{
    return count_roster_equipment(equipment, 0, 1, (u32)g_player_character_records);
}
