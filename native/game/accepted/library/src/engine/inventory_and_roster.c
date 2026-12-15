/*
 * Item effects, stock reservations and army roster maintenance.
 *
 * func_00041098 applies an item to a player CharacterRecord or to the soldier HP and
 * status pools. InventoryEntry keeps equipped and total counts separately. SquadRecord
 * items and both stored and default character equipment feed the equipped counts. The
 * roster helpers also handle names, numbers and ordering for the army.
 *
 * To tune healing, change the amounts for IDs 1 to 3 and check the two copies of 150 for
 * ID 3. For stat items, edit the range, base and cap in each STAT_EFFECT call. Keep
 * inventory_recount_equipped and character_delete_record in step when changing how class
 * defaults reserve stock.
 */

#include "common/bcopy.h"
#include "common/ob64_runtime_strings.h"
#include "common/types.h"
#include "game/army_org_inventory_menu.h"
#include "game/army_records.h"
#include "game/character_equipment_preview.h"
#include "game/character_record.h"
#include "game/record_name_selection.h"
#include "game/resident_names.h"

/* Gender-indexed resource keys followed by the shared class and item names. */
const ResidentNames g_resident_names = {
    { { 0x01E34336, 0x01E3497C, 0x01E34F34 } },
    "",
    "\016Death\020cBahamut\017",
    "Danika",
    "\016Danika(normal)\017",
    "\016Commoner(female)\017",
    "\016Commoner(male)\017",
    "Elderly Man",
    "Barkeep",
    "Daemon",
    "\016Knight\020cTemplar\017",
    "Gatekeeper",
    "\016Superior\020cKnight\017",
    "Vanity",
    "\016Temple\020cCommand\017",
    "Death Templar",
    "Flail Monarch",
    "Special Class",
    "Dark Prince",
    "Overlord",
    "Solidblade",
    "Grappler",
    "Warlock",
    "Lord",
    "Rune Knight",
    "Blaze Knight",
    "Warrior",
    "General",
    "Vanguard",
    "Gladiator",
    "Baldr Golem",
    "Stone Golem",
    "Golem",
    "Giant",
    "Cerberus",
    "Hellhound",
    "Sphinx",
    "Cockatrice",
    "Opinincus",
    "Griffin",
    "Wyvern",
    "Wyrm",
    "Tiamat",
    "Bahamut",
    "Hydra",
    "Ahzi Dahaka",
    "Flarebrass",
    "Quetzalcoatl",
    "Black Dragon",
    "\016Platinum\020cDragon\017",
    "Blue Dragon",
    "Earth Dragon",
    "Red Dragon",
    "\016Thunder\020cDragon\017",
    "Young Dragon",
    "Ogre",
    "Saturos",
    "Goblin",
    "Gremlin",
    "Faerie",
    "Pumpkinhead",
    "Gorgon",
    "Ghost",
    "Skeleton",
    "Zombie",
    "Vampire",
    "Werewolf",
    "Raven",
    "Vultan",
    "Hawkman",
    "Lich",
    "Seraph",
    "Angel Knight",
    "Centurion",
    "Princess",
    "Priest",
    "Siren",
    "Freya",
    "\016Dragon\020cMaster\017",
    "Diana",
    "Archmage",
    "Ninja Master",
    "Enchanter",
    "Beast Master",
    "Cataphract",
    "Sword Master",
    "Black Knight",
    "Dragoon",
    "Paladin",
    "Cleric",
    "Sorceress",
    "Witch",
    "Valkyrie",
    "Dragon Tamer",
    "Archer",
    "Wizard",
    "Ninja",
    "Doll Master",
    "Beast Tamer",
    "Phalanx",
    "Fencer",
    "Berserker",
    "Knight",
    "Amazon",
    "Lycanthrope",
    "Fighter",
    "Soldier",
    "None",
    "\201|",
    "\201|",
    "\016Pedra of\020cBane\017",
    "\016Pedra of\020cVirtue\017",
    "\016Pedra of\020cWater\017",
    "\016Pedra of\020cEarth\017",
    "\016Pedra of\020cFlame\017",
    "\016Pedra of\020cWind\017",
    "\016Letter from\020cGelda\017",
    "\016Package for\020cGelda\017",
    "\016Dark\020cInvitation\017",
    "\016Dragon's\020cScale\017",
    "Bolt of Silk",
    "Condrite",
    "\016Letter from\020cFather\017",
    "Charge Horn",
    "\016Mastaba's\020cBarrier\017",
    "\016Manual of\020cWarfare\017",
    "\016Figurine of\020cSleipnir\017",
    "\016Censer of\020cRepose\017",
    "\016Marching\020cBaton\017",
    "Ansate Cross",
    "Medal of Vigor",
    "\016Love and\020cPeace\017",
    "Dowsing Rod",
    "\016Silver\020cHourglass\017",
    "Flag of Unity",
    "\016Goblet of\020cDestiny\017",
    "Urn of Chaos",
    "\016Scroll of\020cDiscipline\017",
    "\016Crystal of\020cPrecision\017",
    "\016Stone of\020cQuickness\017",
    "Mirror of Soul",
    "\016Crown of\020cIntellect\017",
    "\016Bracer of\020cProtection\017",
    "Sword Emblem",
    "Cup of Life",
    "\016Champion\020cStatuette\017",
    "Quit Gate",
    "\016Altar of\020cResurrection\017",
    "Revive Stone",
    "Angel Fruit",
    "Power Fruit",
    "Heal Pack",
    "Heal Seed",
    "Heal Leaf",
    "None",
    "\201|",
};

typedef union {
    u16 entries[157];
    struct { u16 maximum; s16 values[156]; } pool;
} ScenarioPoolView;
extern ScenarioPoolView D_80190F82;

/* The four callbacks start at table_0005cec4 + 0x10. Taking the address
 * of each entry keeps KMC's indexed load inside both slot loops. */
extern const EquipmentSelector D_80186FD4[];

/* The pool maximum aliases slot 99. Target IDs 100 through 255 follow it. */
/*
 * The byte index reaches 255 in ScenarioPoolView. BattleSoldierPool provides 120 actual HP
 * entries, for member IDs 100 to 219.
 */
extern u16 g_player_soldier_hp_table[];
extern u8 D_80191010[];
extern u8 g_character_roster_order[];
extern const u8 *g_unique_character_names[];

extern s32 rand(void);
extern u8 equipment_get_rank(s32 equipment_id);
extern void *resource_load_decompressed(u32 key);
extern s32 strcmp_0002c9e0(const u8 *first, const u8 *second);
extern void *resource_free(void *resource);

/* === Item previews and permanent effects === */

/* Parameterized remainder retains the signed division used by this compiler. */
static inline s32 random_bounded(s32 divisor)
{
    return rand() % divisor;
}

/* Use a strict upper bound test so a stat equal to its cap is retained. */
static inline s32 above(s32 value, s32 maximum) { return value > maximum; }

/*
 * Preview returns base + rand() % range. Apply takes the signed low half of the saved
 * effect, clamps the updated field to [0, maximum] and returns zero. The destination
 * pointer selects a byte or halfword store.
 */
#define STAT_EFFECT(field, destination, range, base, maximum) { \
    current = character->field; \
    destination = &character->field; \
    if (!apply_effect) { \
        result = random_bounded(range) + (base); \
    } else { \
        current += (s16)effect_value; \
        if (above(current, maximum)) current = maximum; \
        else if (current < 0) current = 0; \
        if (apply_effect) *destination = current; \
        result = 0; \
    } \
}

/* Preview an item effect so the caller can retain its value, or apply that saved value. */
/*
 * Pass zero for apply_effect to preview item_id. On application, target_index selects a
 * player row below 100 or a soldier for IDs 1 to 3 and 6. Use character indices for IDs 7
 * and 9 through 19. Inventory counts stay unchanged.
 *
 * IDs 1 to 5 return the nominal amount in either mode, even if capped. ID 7 returns max
 * HP. ID 6, unhandled IDs and applications of IDs 9 to 19 return zero.
 */
s32 func_00041098(u8 apply_effect, s32 effect_value, u16 item_id, u8 target_index)
{
    CharacterRecord *character = &g_player_character_records[target_index].record;
    s32 result = 0;
    u16 amount;
    s32 current;
    u16 *halfword_stat;
    u8 *byte_stat;

    switch (item_id) {
    case 1:
    case 2:
        /* ID 1 offers 100 HP and ID 2 offers 300. ID 3 joins the same path below. */
        amount = 100;
        if (item_id != 1) amount = 300;
        result = amount;
        goto heal;
    case 3:
        amount = 150;
        result = 150;
heal:
        if (apply_effect) {
            if (target_index >= PLAYER_CHARACTER_TABLE_COUNT) {
                /*
                 * Both views read the same maximum M. Positive HP requires floor(M / 3) >
                 * 0 for the loop to make progress.
                 */
                u16 step = g_player_soldier_hp_table[99] / 3U;
                /* KMC keeps the cap unit separate from the countdown step. */
                s32 segment_size = (u16)(D_80190F82.pool.maximum / 3U);
                s16 remaining = D_80190F82.pool.values[target_index - PLAYER_CHARACTER_TABLE_COUNT];
                s16 count = 0;
                s32 segments;
                u16 limit;
                /*
                 * For positive HP, count ceil(HP / step) thirds, capped at 3. With M = 101
                 * the step is 33. HP of 33, 34 and 67 gives limits of 33, 66 and 101
                 * respectively.
                 */
                while (remaining > 0) { remaining -= step; count++; }
                if (count >= 4) count = 3;
                segments = (u8)count;
                if ((u32)segments >= 3) limit = D_80190F82.pool.maximum;
                else limit = segment_size * segments;
                /*
                 * Add the fixed item amount instead of effect_value, capped at the current
                 * segment limit. Zero HP stays zero.
                 */
                if (limit < g_player_soldier_hp_table[target_index] + amount) g_player_soldier_hp_table[target_index] = limit;
                else g_player_soldier_hp_table[target_index] = g_player_soldier_hp_table[target_index] + amount;
            } else {
                u16 hp = character->hp;
                /*
                 * A character must have HP left. Add the caller's effect_value with only
                 * an upper cap.
                 */
                if (hp != 0) {
                    u16 maximum = character->max_hp;
                    u16 healed;
                    if (maximum < hp + effect_value) healed = maximum;
                    else healed = hp + effect_value;
                    character->hp = healed;
                }
            }
        }
        break;
    case 4:
    case 5:
        /*
         * IDs 4 and 5 preview 20 and 50. Characters lose effect_value fatigue, floored at
         * zero.
         */
        amount = 20;
        if (item_id != 4) amount = 50;
        result = amount;
        if (apply_effect) {
            if (target_index < PLAYER_CHARACTER_TABLE_COUNT) {
                u8 fatigue;
                if (character->fatigue - effect_value < 0) fatigue = 0;
                else fatigue = character->fatigue - effect_value;
                character->fatigue = fatigue;
            }
        }
        break;
    case 6:
        if (apply_effect) {
            /* Mask 0xFB clears only bit 0x04, the petrified flag in CharacterRecord. */
            if (target_index >= PLAYER_CHARACTER_TABLE_COUNT) D_80191010[target_index] &= 0xFB;
            else character->status_flags &= 0xFB;
        }
        break;
    case 7:
        /* Add effect_value up to max HP even from zero, then clear bit 0x04. */
        result = character->max_hp;
        if (apply_effect) {
            u16 hp = character->hp;
            if (result >= hp + effect_value) hp = hp + effect_value;
            else hp = character->max_hp;
            character->hp = hp;
            character->status_flags &= 0xFB;
        }
        break;
    case 9:
        /*
         * Preview discards one draw and returns 1 even at level 99. Apply ignores
         * effect_value and lets the level routine enforce its cap.
         */
        if (!apply_effect) { rand(); result = 1; }
        else { character_apply_level_up(character); result = 0; }
        break;
    /* Keep the two widths separate and let KMC share the clamp tails. */
    case 10:
        /* Preview 5 to 10 max HP. Applying the gain leaves current HP unchanged. */
        STAT_EFFECT(max_hp, halfword_stat, 6, 5, 999);
        break;
    case 11:
        /* IDs 11 to 16 each preview a gain of 2 to 4 in one stat. */
        STAT_EFFECT(strength, halfword_stat, 3, 2, 999);
        break;
    case 12:
        STAT_EFFECT(vitality, halfword_stat, 3, 2, 999);
        break;
    case 13:
        STAT_EFFECT(intelligence, halfword_stat, 3, 2, 999);
        break;
    case 14:
        STAT_EFFECT(mentality, halfword_stat, 3, 2, 999);
        break;
    case 15:
        STAT_EFFECT(agility, halfword_stat, 3, 2, 999);
        break;
    case 16:
        STAT_EFFECT(dexterity, halfword_stat, 3, 2, 999);
        break;
    case 17:
        /* IDs 17 and 18 shift alignment by +1 to +3 or by -3 to -1. */
        STAT_EFFECT(alignment, byte_stat, 3, 1, 100);
        break;
    case 18:
        STAT_EFFECT(alignment, byte_stat, 3, -3, 100);
        break;
    case 19:
        /* Luck can fall by one, stay unchanged or rise by one. */
        STAT_EFFECT(luck, byte_stat, 3, -1, 100);
        break;
    }
    return result;
}

#undef STAT_EFFECT

/* === Inventory lookup and equipped counts === */

/*
 * Scan 0x116 equipment rows for the low 16 bits of equipment_id. Return the first matching
 * index or 0x1FF. ID zero can match an empty row.
 */
int inventory_find_equipment_index(int equipment_id)
{
    int count;
    InventoryEntry *record;

    count = 0;
    equipment_id &= 0xFFFF;
    record = g_equipment_inventory;
    for (; count < EQUIPMENT_INVENTORY_CAPACITY; count++, record++) {
        if (record->equipment_id == equipment_id) {
            return count & 0xFFFF;
        }
    }
    return EQUIPMENT_INVENTORY_NOT_FOUND;
}

/*
 * Find the low 16 bits of item_id in the 40 item rows. Return the first matching index or
 * 0x1FF, with no count test.
 */
int inventory_find_item_index(int item_id)
{
    int count;
    ScenarioInventory *record;

    count = 0;
    item_id &= 0xFFFF;
    record = g_item_inventory;
    for (; count < 0x28; count++, record++) {
        if (record->field00 == item_id) {
            return count & 0xFFFF;
        }
    }
    return EQUIPMENT_INVENTORY_NOT_FOUND;
}

/*
 * Search length entries by ID. Recount and deletion index the result directly, so every
 * nonzero ID they pass must have a row. A miss returns 0x1FF.
 */
static inline u16 find_entry(InventoryEntry *entries, u16 equipment_id, int length)
{
    int index;
    InventoryEntry *entry;
    u32 id;
    index = 0;
    id = equipment_id;
    entry = entries;
    for (; index < length; ++index, ++entry) {
        if (entry->equipment_id == id)
            return index;
    }
    return EQUIPMENT_INVENTORY_NOT_FOUND;
}

/*
 * Rebuild both equipped columns without changing total stock. Count every nonzero squad
 * item, stored equipment ID and class default separately. The byte increments have no
 * saturation check.
 */
void inventory_recount_equipped(void)
{
    u16 item = 0;
    s32 row, slot;
    u16 index;
    SquadRecord *unit;
    CharacterRecord *character;
    ScenarioInventory *items;
    InventoryEntry *equipment;

    for (row = 39; row >= 0; row--)
        g_item_inventory[row].field02 = 0;
    for (row = EQUIPMENT_INVENTORY_CAPACITY - 1; row >= 0; row--)
        g_equipment_inventory[row].equipped_count = 0;

    row = 0;
    items = g_item_inventory;
    for (; row < 30; row++) {
        unit = &g_squad_records[row];
        /* Bit 0x01 admits the squad. Scan all ten slots, including gaps. */
        if (unit->flags & 1) {
            for (slot = 0; slot < 10; slot++) {
                item = unit->items[slot];
                if (item) {
                    index = find_entry((InventoryEntry *)items, item, 40);
                    items[index].field02 = g_item_inventory[index].field02 + 1;
                }
            }
        }
    }
    /* Only occupied player rows 1 through 99 contribute equipment. */
    row = 1;
    equipment = g_equipment_inventory;
    for (; row < CHARACTER_TABLE_CAPACITY; row++) {
        character = &g_player_character_records[row].record;
        if (character->primary_class_id) {
            for (slot = 0; slot < 4; slot++) {
                switch (slot) {
                case 0: item = character->equipment_slot_0; break;
                case 1: item = character->equipment_slot_1; break;
                case 2: item = character->equipment_slot_2; break;
                case 3: item = character->equipment_slot_3; break;
                }
                if (item) {
                    index = find_entry(equipment, item, EQUIPMENT_INVENTORY_CAPACITY);
                    equipment[index].equipped_count = g_equipment_inventory[index].equipped_count + 1;
                }
                /*
                 * A stored item does not cancel the default reservation. Equal IDs count
                 * twice.
                 */
                {
                    const EquipmentSelector *selector = &D_80186FD4[slot];
                    item = (*selector)(character->primary_class_id, character->secondary_class_id);
                }
                if (item) {
                    index = find_entry(equipment, item, EQUIPMENT_INVENTORY_CAPACITY);
                    equipment[index].equipped_count = g_equipment_inventory[index].equipped_count + 1;
                }
            }
        }
    }
}

/* === Save adjustment and member removal === */

/*
 * Adjust field_0A in all ten legions, including inactive rows. Direction byte 0 subtracts
 * 5 for saving, 1 adds 5 back and other values do nothing. The byte wraps.
 */
void legion_adjust_field_0a_for_save(int direction)
{
    s32 row;
    LegionRecord *entry;
    for (row = 0; row < 10; row++) {
        entry = &g_legion_records[row];
        switch ((u8)direction) {
        case 0:
            entry->field_0A -= 5;
            break;
        case 1:
            entry->field_0A += 5;
            break;
        }
    }
}

/*
 * Vacate member_index by clearing both class IDs and status flags. Roster zero also
 * releases player equipment and compacts roster order. Any other roster selects a scenario
 * row. All other character fields survive.
 */
void character_delete_record(u8 roster, u8 member_index)
{
    CharacterRecord *character;
    u16 equipment_id = 0;
    u16 inventory_index;
    s32 slot;
    s32 next;
    InventoryEntry *inventory;

    if (roster == 0) {
        character = &g_player_character_records[member_index].record;
        slot = 0;
        inventory = g_equipment_inventory;
        for (; slot < 4; ++slot) {
            switch (slot) {
            case 0:
                equipment_id = character->equipment_slot_0;
                break;
            case 1:
                equipment_id = character->equipment_slot_1;
                break;
            case 2:
                equipment_id = character->equipment_slot_2;
                break;
            case 3:
                equipment_id = character->equipment_slot_3;
                break;
            }

            /* Release the stored copy without reducing total stock. */
            if (equipment_id != 0) {
                inventory_index = find_entry(inventory, equipment_id, EQUIPMENT_INVENTORY_CAPACITY);
                inventory[inventory_index].equipped_count =
                    g_equipment_inventory[inventory_index].equipped_count - 1;
            }

            /*
             * Release the default separately. Only rank zero costs a copy from total
             * stock. Clear the ID when the resulting total is zero.
             */
            {
                const EquipmentSelector *selector = &D_80186FD4[slot];
                equipment_id = (*selector)(character->primary_class_id, character->secondary_class_id);
            }
            if (equipment_id != 0) {
                inventory_index = find_entry(inventory, equipment_id, EQUIPMENT_INVENTORY_CAPACITY);
                if (equipment_get_rank(equipment_id) == 0) {
                    inventory[inventory_index].total_count =
                        g_equipment_inventory[inventory_index].total_count - 1;
                }
                inventory[inventory_index].equipped_count =
                    g_equipment_inventory[inventory_index].equipped_count - 1;
                if (g_equipment_inventory[inventory_index].total_count == 0) {
                    g_equipment_inventory[inventory_index].equipment_id = 0;
                }
            }
        }

        /* Leave order slot zero alone. Shift the suffix over each match and pad with 0xFF. */
        for (slot = 1; slot < CHARACTER_TABLE_CAPACITY; slot++) {
            if (g_character_roster_order[slot] == member_index) {
                next = slot;
                while (next < CHARACTER_TABLE_CAPACITY - 1) {
                    s32 source = next + 1;
                    g_character_roster_order[next] = g_character_roster_order[source];
                    next = source;
                }
                g_character_roster_order[next] = 0xFF;
            }
        }
    } else {
        character = &g_scenario_character_records[member_index];
    }

    character->primary_class_id = 0;
    character->secondary_class_id = 0;
    character->status_flags = 0;
}

/* === Character names and identity === */

/* Assign a character name and check randomly chosen names for collisions. */
/*
 * Use record_index in the player table for mode byte 0 or the scenario table otherwise.
 * Modes 0 and 1 retry duplicate random names up to 32 draws in total. Other modes accept
 * the first draw. Names must fit 0x11 bytes including the terminator.
 */
void character_assign_name(s32 table_mode, u8 record_index)
{
    CharacterRecord *character;
    s32 primary_class_id;
    s32 attempts_left;
    u32 table_selector;
    u32 keys[3];

    if ((u8)table_mode == 0) {
        character = &g_player_character_records[record_index].record;
    } else {
        character = &g_scenario_character_records[record_index];
    }

    primary_class_id = character->primary_class_id;
    /*
     * Choose random names for primary IDs below 0x51 and IDs 0x72 to 0x74. All others
     * index the fixed names.
     */
    if (((u8)primary_class_id < 0x51) || ((u32)(primary_class_id - 0x72) < 3)) {
        attempts_left = 0x20;
        /* Keep the byte mode as a word outside the retry loop. KMC otherwise
         * leaves the mode-one constant inside the conditional second scan. */
        table_selector = (u8)table_mode;
        do {
            u8 *name_table;
            u8 *chosen_name;
            s32 names_to_skip;
            s32 duplicate_name;
            s32 other_index;
            u32 *name_resource_key;

            /*
             * Gender indexes three resource keys. Skip 0 to 255 terminated strings in the
             * chosen resource.
             */
            name_resource_key = &keys[character->gender];
            *(NameResourceKeys *)keys = g_resident_names.resources;
            name_table = resource_load_decompressed(*name_resource_key);
            names_to_skip = rand() % 256;
            chosen_name = name_table;
            while (names_to_skip != 0) {
                while (*chosen_name++ != 0) {
                }
                names_to_skip--;
            }

            bzero(character->name, 0x11);
            strcpy_0002c950(character->name, chosen_name);
            resource_free(name_table);
            attempts_left--;

            /* Check occupied rows 1 to 99 of the chosen table, excluding the destination. */
            duplicate_name = 0;
            for (other_index = 1; other_index < 100; other_index++) {
                if ((table_selector == 0) && (record_index != other_index) &&
                    (g_player_character_records[other_index].record.primary_class_id != 0) &&
                    (strcmp_0002c9e0(character->name, g_player_character_records[other_index].record.name) == 0)) {
                    duplicate_name++;
                    break;
                }
            }
            if (duplicate_name == 0) {
                for (other_index = 1; other_index < 100; other_index++) {
                    if ((table_selector == 1) && (record_index != other_index) &&
                        (g_scenario_character_records[other_index].primary_class_id != 0) &&
                        (strcmp_0002c9e0(character->name, g_scenario_character_records[other_index].name) == 0)) {
                        duplicate_name++;
                        break;
                    }
                }
            }
            /*
             * A duplicate preserves the remaining budget. On exhaustion keep the last
             * copy.
             */
            attempts_left &= -(duplicate_name != 0);
        } while (attempts_left != 0);
    } else {
        strcpy_0002c950(character->name, g_unique_character_names[(u8)primary_class_id]);
    }
}

/*
 * Return the first player index, including zero, with primary ID 0x51, 0x52 or 0x53.
 * Return 0xFF if none qualifies.
 */
u8 character_find_protagonist_index(void)
{
    s32 index;

    for (index = 0; index < 100; index++) {
        if ((u32)(g_player_character_records[index].record.primary_class_id - 0x51) < 3)
            return index;
    }
    return 0xFF;
}

/* === Roster numbers and ordering === */

/*
 * Return the first unused squad number from 1 to 30, or 31 if full. Active squads must
 * have numbers in this range because number 1 marks used[0].
 */
u8 squad_find_unused_number(void)
{
    u8 used[30];
    s32 index;
    SquadRecord *row;

    bzero(used, sizeof(used));
    for (index = 0; index < 30; index++) {
        row = &g_squad_records[index];
        if (row->flags & 1)
            used[row->number - 1] = 1;
    }
    for (index = 0; index < 30; index++) {
        if (!used[index])
            break;
    }
    return index + 1;
}

/*
 * Return the first free field_34 value from 1 to 99, or 100 if full. Occupied player rows
 * mark their stored numbers independently of their array indices.
 */
u8 character_find_unused_roster_number(void)
{
    u8 used[100];
    s32 index;
    CharacterRecord56 *character;

    bzero(used, sizeof(used));
    for (index = 1; index < 100; index++) {
        character = &g_player_character_records[index];
        if (character->record.primary_class_id)
            used[character->field_34] = 1;
    }
    for (index = 1; index < 100; index++) {
        if (!used[index])
            break;
    }
    return index;
}

/*
 * Write selected into the first reusable order slot. Zero is a vacancy outside slot zero.
 * A classless member other than selected also qualifies. If the scan exhausts all 100
 * entries the write goes to slot zero.
 */
void character_add_to_roster_order(u8 selected)
{
    u8 slot = 0;
    s32 index;

    for (index = 0; index < 100; index++) {
        s32 member = g_character_roster_order[index];
        /*
         * The class read precedes the test for member > 100. That test cannot guard the
         * lookup against a sentinel such as 0xFF.
         */
        if ((!member && index != 0) ||
            (!g_player_character_records[member].record.primary_class_id && member != selected) ||
            member > 100) {
            slot = index;
            break;
        }
    }
    g_character_roster_order[slot] = selected;
}

/*
 * Assign selected a squad order one above the largest value below 30 among other active
 * squads. Start at 1 if none contributes.
 */
void func_00042050(u8 selected)
{
    s32 largest = 0;
    s32 index;
    for (index = 0; index < 30; index++) {
        if ((g_squad_records[index].flags & 1) && index != selected) {
            s32 value = g_army_squad_order[index];
            if (value < 30) {
                if (largest < value)
                    largest = value;
            }
        }
    }
    g_army_squad_order[selected] = largest + 1;
}
