/*
 * Stage setup. func_001960A8 reads the stage header, initializes the roster and map units,
 * then uses placement rows twice. The first pass builds squads and sets coordinates, orders,
 * facing and carried items. The second links the resulting squad indices into legions.
 *
 * For starting conditions edit section 0. Sections 2 and 3 hold order nodes and conditions.
 * Section 1 selects a packed CharacterTemplate per placement. Edit the template for classes,
 * levels, equipment and cells, or the placement for strategy, drops and item presets. Stages
 * 0x3F through 0x42 also rebuild player data and grant inventory here.
 */
#include "common/ob64_runtime_strings.h"
#include "common/syncprintf.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/boot_command_stream.h"
#include "game/character_record.h"
#include "game/character_template.h"
#include "game/map_unit.h"
#include "game/ovl03_terrain_height.h"
#include "game/record_name_selection.h"
#include "game/stage_map_site.h"
#include "game/unit_record_lookup.h"

/* === Placement row layout === */
/*
 * Offsets below include the two prefix bytes. The ScenarioPlacement view starts at slot.
 * +00 group ID, +01 legion formation, +02 raw squad slot, +03 and +04 template number
 * +05 X, +06 Z or zero for a site, +07 facing, +08 initial node, +09 unit byte at +0xBB
 * +0A strategy plus one, +0B squad field_0C, +0C equipment selector, +0D and +0E drop ID
 * +0F through +11 carried item presets. The template number and drop ID use high byte first.
 */
/* Placement fields begin two bytes into each 0x12-byte row. */
typedef struct {
    u8 slot;
    u8 template_high, template_low;
    u8 x, y;
    u8 scale_code;
    u8 eset_node_id;
    u8 field_07, field_08, field_09;
    u8 drop_flag, drop_high, drop_low;
    u8 presets[3];
} ScenarioPlacement;

typedef float f32;

typedef struct RuntimeUnit RuntimeUnit;

extern unsigned char D_801F1035[];
extern const char g_func_0019554C_string[];
extern u16 D_801953F4[120];
extern u16 g_func_001957D0_normal_slots[];
extern u16 D_801953F2;
typedef union {
    u16 entries[157];
    struct { u16 maximum; s16 values[156]; } pool;
} ScenarioPoolView;
extern ScenarioPoolView D_80190F82;
extern u8 g_func_001957D0_special_slot_state[];
extern u8 g_func_001957D0_normal_slot_state[];
extern const char g_func_001957D0_record_error[];
extern const char g_func_001957D0_slot_error[];
extern unsigned char D_80187CA1_second[];
extern unsigned char D_801F1035_second[];
extern unsigned char D_800E7AB9[];
extern unsigned char D_800E7AC6[];
extern unsigned char D_80187C42[];
extern unsigned char D_80187C44[];
extern unsigned char D_80187C46[];
extern unsigned char D_80187C48[];
extern unsigned char D_80187C64[];
extern unsigned char D_80187CA1[];
extern unsigned char D_8018A9F2[];
extern u8 D_8018F481;
extern unsigned char D_80190F81[];
extern unsigned char D_8019367C[];
extern unsigned char D_801936AC[];
extern unsigned char g_item_inventory[];
extern unsigned char D_80193BD1[];
extern unsigned char D_80193BD2[];
extern unsigned char D_80193BD3[];
extern unsigned char D_80193BEA[];
extern unsigned char D_80193BEC[];
extern unsigned char D_80193BEE[];
extern unsigned char D_80193BF0[];
extern unsigned char D_80193C09[];
extern unsigned char D_80195571[];
extern unsigned char D_80195572[];
extern unsigned char D_80195573[];
extern unsigned char D_8019558A[];
extern unsigned char D_8019558C[];
extern unsigned char D_8019558E[];
extern unsigned char D_80195590[];
extern unsigned char D_80195592[];
extern unsigned char D_80195593[];
extern unsigned char D_801969B9[];
extern unsigned char D_801969BA[];
extern unsigned char D_801969BB[];
extern unsigned char D_801969BC[];
extern unsigned char D_801969BD[];
extern unsigned char D_801969BE[];
extern unsigned char D_801969BF[];
extern unsigned char D_801969C0[];
extern unsigned char D_801969C1[];
extern unsigned char D_801969C2[];
extern unsigned char g_stage_clock_hour[];
extern unsigned char g_stage_clock_minute[];
extern unsigned char D_80196A2F[];
extern unsigned char D_80196AA4[];
extern unsigned char g_equipment_inventory[];
extern unsigned char D_801971F1[];
extern unsigned char D_801971F2[];
extern unsigned char D_801971FC[];
extern unsigned char D_801971FD[];
extern unsigned char D_80197207[];
extern unsigned char g_character_roster_order[];
#include "game/stage_map_parameters.h"
extern unsigned char D_801F0D28[];
extern unsigned char D_801F0D98[];
extern u8 D_801F0E0C;
extern unsigned char D_801F0E0D[];
extern unsigned char D_801F0E18[];
extern unsigned char D_801F0E19[];
extern unsigned char D_801F0E1A[];
extern unsigned char D_801F0E1B[];
extern unsigned char D_801F0E1C[];
extern unsigned char D_801F0E1D[];
extern unsigned char D_801F0E1E[];
extern unsigned char D_801F0E1F[];
extern unsigned char D_801F0E20[];
extern unsigned char D_801F0E21[];
extern unsigned char D_801F0E22[];
extern unsigned char D_801F0EBA[];
extern unsigned char D_801F0EBE[];
extern unsigned char D_801F0EBF[];
extern unsigned char D_801F0EC0[];
extern unsigned char D_801F0EC1[];
extern unsigned char D_801F0EC2[];
extern unsigned char D_801F0EC3[];
extern unsigned char D_801F0EC4[];
extern unsigned char D_801F0EC5[];
extern unsigned char D_801F0EC6[];
extern unsigned char D_801F0EC7[];
extern unsigned char D_801F0EC8[];
extern unsigned char D_801F0EC9[];
extern unsigned char D_801F0ECA[];
extern unsigned char D_801F0ECB[];
extern unsigned char D_801F0ECC[];
extern unsigned char D_801F0ECD[];
extern unsigned char D_801F0ECE[];
extern unsigned char D_801F0ECF[];
extern unsigned char D_801F0FE2[];
extern unsigned char D_801F1004[];
extern unsigned char D_801F1014[];
extern unsigned char D_801F1024[];
extern unsigned char D_801F1036[];
extern unsigned char D_801F1037[];
extern unsigned char g_map_unit_pool[];
extern unsigned char D_801F2700[];
extern unsigned char D_802172BC[];
typedef struct {
    u8 bytes[17];
} StageSlotName17;

extern const StageSlotName17 D_802172D0;

u8 equipment_get_category(int value);
s32 stage_is_id_3f_to_42(void);
void bzero(void *, int);
int stage_squad_get_movement_type(u8 *source_record);
void *resource_alloc(u32);
void *resource_free(void *);
u32 stage_map_calc_squad_item_capacity(s32);
void func_00130E60(u16, u8);
s32 func_0005c110(s32);
void func_00121DA8(RuntimeUnit *unit);
void stage_rebuild_character_recovery_exclusions(void);
u8 stage_legion_get_movement_type(u8 *);
void map_unit_init_from_squad(s32);
void inventory_add_and_equip_equipment(u16);
void func_00120BC0(RuntimeUnit *unit, f32 x, f32 y, f32 z, s32 has_destination);

/* === Character creation and equipment === */
/*
 * Look up equipment_id by category against the class defaults. Skip empty defaults and leave
 * character unchanged if no category matches. A later override in the same category can
 * replace an earlier one.
 */
/* Store an equipment override in the first matching class equipment slot. */
void scenario_apply_equipment_category_override(u16 equipment_id, CharacterRecord *character)
{
    u8 equipment_category;
    u8 class_id;
    CharacterClassRecord *class_record;

    equipment_category = equipment_get_category((u16)equipment_id);
    class_id = character->primary_class_id;
    /* Any related class on the primary row selects the character's secondary defaults. */
    if (g_class_records[class_id].related_class_id != 0) {
        class_record = &g_class_records[character->secondary_class_id];
    } else {
        class_record = &g_class_records[class_id];
    }

    if (class_record->default_equipment_slot_0 != 0) {
        if ((u8)equipment_get_category(class_record->default_equipment_slot_0) == (u8)equipment_category) {
            character->equipment_slot_0 = equipment_id;
            return;
        }
    }
    if (class_record->default_equipment_slot_1 != 0) {
        if ((u8)equipment_get_category(class_record->default_equipment_slot_1) == (u8)equipment_category) {
            character->equipment_slot_1 = equipment_id;
            return;
        }
    }
    if (class_record->default_equipment_slot_2 != 0) {
        if ((u8)equipment_get_category(class_record->default_equipment_slot_2) == (u8)equipment_category) {
            character->equipment_slot_2 = equipment_id;
            return;
        }
    }
    if (class_record->default_equipment_slot_3 != 0) {
        if ((u8)equipment_get_category(class_record->default_equipment_slot_3) == (u8)equipment_category) {
            character->equipment_slot_3 = equipment_id;
        }
    }
}

/*
 * Populate record_index from group 0, 1 or 2 of source. A forced roster or a low source index
 * byte of at least 30 selects scenario storage. Only player records have the four trailing
 * bytes at +0x34.
 */
/* Initialize one character from a packed scenario member template. */
void func_0019554C(
    int record_index,
    const CharacterTemplate *source,
    int template_member,
    u8 force_scenario_roster,
    int source_index_word)
{
    u8 source_index = (u8)source_index_word;
    u8 class_id;
    u8 secondary_class_id;
    unsigned int bounded_source_index;
    int forced_scenario_roster;
    s16 equipment_word;
    u8 equipment_low_byte;
    s16 equipment_high_shifted;
    CharacterRecord *character;
    CharacterRecord *equipment_target;
    CharacterRecord *finished_character;

    /* Select between the 0x34-byte and 0x38-byte character tables. */
    if ((force_scenario_roster != 0) | (source_index >= 30)) {
        character = &g_scenario_character_records[record_index];
    } else {
        character = &g_player_character_records[record_index].record;
    }

    if (template_member == 0) {
        class_id = source->main_class_id;
    } else if (template_member == 1) {
        class_id = source->second_class_id;
    } else {
        class_id = source->third_class_id;
    }

    character->primary_class_id = class_id;
    /* Use the primary class itself when the related class ID is zero. */
    secondary_class_id = g_class_records[class_id].related_class_id;
    if (secondary_class_id == 0) {
        secondary_class_id = class_id;
    }
    character->secondary_class_id = secondary_class_id;

    /*
     * The sum wraps to a byte before stat initialization. Base 5 plus offset 0xFE requests
     * level 3.
     */
    if (template_member == 0) {
        character_init_stats_to_level(character, (u8)(D_801F1035[0] + source->main_level_offset));
    } else if (template_member == 1) {
        character_init_stats_to_level(character, (u8)(D_801F1035[0] + source->second_level_offset));
    } else {
        character_init_stats_to_level(character, (u8)(D_801F1035[0] + source->third_level_offset));
    }

    /*
     * Clear and apply the template equipment after initializing stats. These new overrides do
     * not contribute to that growth pass.
     */
    character->equipment_slot_0 = 0;
    character->equipment_slot_1 = 0;
    character->equipment_slot_2 = 0;
    character->equipment_slot_3 = 0;

    if (template_member == 0) {
        scenario_apply_equipment_category_override(source->main_equipment_02, character);
        equipment_word = ((const u8 *)source)[4];
        equipment_low_byte = ((const u8 *)source)[5];
        equipment_target = character;
    } else if (template_member == 1) {
        scenario_apply_equipment_category_override(source->second_equipment_09, character);
        equipment_word = ((const u8 *)source)[11];
        equipment_low_byte = ((const u8 *)source)[12];
        equipment_target = character;
    } else {
        scenario_apply_equipment_category_override(source->third_equipment_12, character);
        equipment_word = ((const u8 *)source)[20];
        equipment_low_byte = ((const u8 *)source)[21];
        equipment_target = character;
    }
    /*
     * Assemble the second word from bytes at +04, +0B or +14. All paths below apply it, even
     * for a zero word.
     */
    equipment_high_shifted = equipment_word << 8;
    equipment_word = equipment_low_byte | equipment_high_shifted;
    finished_character = character;
    if (source->third_equipment_14) {
        if (source->main_equipment_04) {
            scenario_apply_equipment_category_override(equipment_word, equipment_target);
        } else {
            scenario_apply_equipment_category_override(equipment_word, equipment_target);
        }
    } else {
        scenario_apply_equipment_category_override(equipment_word, equipment_target);
    }

    /* Every group gets bit 0x80. The main character also gets the squad leader bit 0x02. */
    finished_character->fatigue = 0;
    if (template_member == 0) {
        finished_character->status_flags = 0x82;
    } else {
        finished_character->status_flags = 0x80;
    }

    forced_scenario_roster = force_scenario_roster != 0;
    bounded_source_index = source_index;
    character_assign_name(forced_scenario_roster | (bounded_source_index >= 30), (u8)record_index);

    /* Only the main character for source 30 can replace the assigned name here. */
    if (stage_is_id_3f_to_42() != 0) {
        if ((bounded_source_index == 30) & (template_member == 0)) {
            bzero(finished_character, 17);
            strcpy_0002c950(finished_character->name, (const u8 *)g_func_0019554C_string);
        }
    }

    if ((force_scenario_roster == 0) & (source_index < 30)) {
        CharacterRecord56 *extended_character = (CharacterRecord56 *)finished_character;

        extended_character->field_34 = record_index;
        extended_character->experience = 0;
        extended_character->field_36 = 0;
        extended_character->field_37 = 0;
    }
}

/* === Squad composition === */
/*
 * Expand incoming_source into the squad selected by the low seven bits of source_index. The
 * main member always uses a character row. Each optional group contributes up to three
 * occupied cells, stopping at its first zero. Keep the combined total within five and use
 * distinct cell codes 1 through 9. The two group loops have no shared length check.
 */
/* Build the scenario source's member list from its packed character template. */
void func_001957D0(const CharacterTemplate *incoming_source, int source_index)
{
    const CharacterTemplate *source;
    u8 force_scenario_roster_value;
    register u8 source_byte;
    u32 source_record_index;
    u8 second_class_id;
    u8 second_member_position;
    int main_character_index;
    int second_soldier_index;
    int second_character_index;
    int third_soldier_index;
    int scan_index;
    int member_index;
    int source_offset;
    u32 masked_source_index;
    int record_offset;
    int character_index_arg;
    int uses_scenario_roster;
    u8 force_scenario_roster;
    u16 *normal_slots_or_index;
    u32 scenario_slot_base;
    u8 third_class_id;
    u16 *slot_cursor;
    SquadRecord *source_record;
    /* The packed-field read form retains KMC register allocation in the slot loops. */
    u32 template_cursor;
    /*
     * For raw byte r the force flag is true exactly when 30 <= r < 128. Mask bit 7 only after
     * deriving that flag.
     */
    source_byte = (u8)source_index;
    force_scenario_roster_value = source_byte >> 7;
    force_scenario_roster_value ^= 1;
    source_byte = source_byte < 30;
    source_byte ^= 1;
    source_byte = -source_byte;
    force_scenario_roster_value &= source_byte;
    force_scenario_roster = force_scenario_roster_value;
    source_index &= 0x7F;
    masked_source_index = (s8)source_index;
    source_record_index = (u8)masked_source_index;
    source_record = &g_squad_records[source_record_index];
    g_army_squad_order[source_record_index] = masked_source_index;
    {
        if (masked_source_index) {
            source_index++;
        } else {
            source_index++;
        }
        source_record->number = source_index;
    }
    source = incoming_source;
    /*
     * The force flag sets squad bit 0x80. Storage also tests the masked index below. Thus raw
     * 0x9E creates squad index 30 with flags 1 and scenario character storage.
     */
    if (force_scenario_roster != 0) {
        source_record->flags = 0x81;
    } else {
        source_record->flags = 1;
    }
    bzero(source_record->members, 5);
    uses_scenario_roster = masked_source_index >= 30;
    uses_scenario_roster |= force_scenario_roster;
    /* Class byte +0x12 marks free rows in either character pool. */
    member_index = 0;
    /* Reserve row zero. Each scan takes the first free character row among 1 through 99. */
    if (uses_scenario_roster != 0) {
        scan_index = 1;
        record_offset = sizeof(CharacterRecord);
        for (;;) {
            do {
                main_character_index = scan_index;
            } while (0);
            if (((CharacterRecord *)((u8 *)g_scenario_character_records + record_offset))->secondary_class_id == 0) {
                break;
            }
            scan_index++;
            record_offset += sizeof(CharacterRecord);
            if (scan_index >= 100) {
                main_character_index = -1;
                break;
            }
        }
    } else {
        scan_index = 1;
        record_offset = sizeof(CharacterRecord56);
        for (;;) {
            do {
                main_character_index = scan_index;
            } while (0);
            if (((CharacterRecord56 *)((u8 *)g_player_character_records + record_offset))->record.secondary_class_id == 0) {
                break;
            }
            scan_index++;
            record_offset += sizeof(CharacterRecord56);
            if (scan_index >= 100) {
                main_character_index = -1;
                break;
            }
        }
    }
    {
        u32 source_index_arg;
        int uses_scenario_member_pool;
        const CharacterTemplate *call_source;
        /* Exhaustion reports an error with no replacement index in this path. */
        if (main_character_index < 0) {
            func_00023940(g_func_001957D0_record_error);
            character_index_arg = main_character_index;
            call_source = source;
        } else {
            character_index_arg = main_character_index;
            call_source = source;
        }
        source_index_arg = (u8)masked_source_index;
        uses_scenario_member_pool = force_scenario_roster;
        func_0019554C(
            character_index_arg,
            call_source,
            0,
            uses_scenario_member_pool,
            source_index_arg);
        {
            u8 main_member_position;
            u8 *member_entry;
            /*
             * SquadRecord.members begins at +2 and positions at +7. Convert the main cell to a
             * zero based position.
             */
            member_entry = (u8 *)source_record + member_index;
            member_entry[2] = main_character_index;
            main_member_position = ((u8 *)source)[6];
            member_entry[7] = main_member_position - 1;
            second_class_id = ((u8 *)source)[7];
        }
        member_index++;
        /* Template class 1 uses separate pool entries with member IDs starting at 100. */
        if (second_class_id == 1) {
            register u16 *special_slot_base;
            int pool_compare;
            source_offset = 0;
            pool_compare = source_index_arg < 30;
            pool_compare ^= 1;
            uses_scenario_member_pool |= pool_compare;
            special_slot_base = D_801953F4;
            normal_slots_or_index = g_func_001957D0_normal_slots;
            template_cursor = (u32)source;
next_second_group_soldier:
            /* The second group reads up to three cell bytes starting at template +0x0D. */
            if (((CharacterTemplate *)template_cursor)->field_0D[0] != 0) {
                scan_index = 0;
                if (uses_scenario_member_pool != 0) {
                    /* KMC needs the case split to preserve the slot scan scheduling. */
                    switch (member_index) {
                    case 0:
                        slot_cursor = special_slot_base;
                        break;
                    case 1:
                        slot_cursor = special_slot_base;
                        break;
                    default:
                        slot_cursor = special_slot_base;
                        break;
                    }
                    /* Soldier allocation searches 120 halfwords for zero, starting at slot zero. */
                    for (;;) {
                        do {
                            second_soldier_index = scan_index;
                        } while (0);
                        if (*slot_cursor == 0) {
                            break;
                        }
                        scan_index++;
                        slot_cursor++;
                        if (scan_index >= 120) {
                            second_soldier_index = -1;
                            break;
                        }
                    }
                } else {
                    slot_cursor = normal_slots_or_index;
                    for (;;) {
                        do {
                            second_soldier_index = scan_index;
                        } while (0);
                        if (*slot_cursor == 0) {
                            break;
                        }
                        scan_index++;
                        slot_cursor++;
                        if (scan_index >= 120) {
                            second_soldier_index = -1;
                            break;
                        }
                    }
                }
                if (second_soldier_index < 0) {
                    func_00023940(g_func_001957D0_slot_error);
                }
                /*
                 * Copy the selected pool's seed and clear the corresponding state byte. ID 100
                 * denotes pool slot zero.
                 */
                if (uses_scenario_member_pool != 0) {
                    special_slot_base[second_soldier_index] = D_801953F2;
                    g_func_001957D0_special_slot_state[second_soldier_index] = 0;
                } else {
                    normal_slots_or_index[second_soldier_index] = D_80190F82.pool.maximum;
                    g_func_001957D0_normal_slot_state[second_soldier_index] = 0;
                }
                {
                    u8 *member_entry;
                    member_entry = (u8 *)source_record + member_index;
                    member_index++;
                    member_entry[2] = second_soldier_index + 100;
                    member_entry[7] =
                        ((CharacterTemplate *)template_cursor)->field_0D[0] - 1;
                    source_offset++;
                }
                template_cursor++;
                if (source_offset < 3) {
                    goto next_second_group_soldier;
                }
            }
        } else if (second_class_id != 0) {
            int pool_compare;
            source_offset = 0;
            normal_slots_or_index = (u16 *)source_index_arg;
            pool_compare = source_index_arg < 30;
            pool_compare ^= 1;
            uses_scenario_member_pool |= pool_compare;
            template_cursor = (u32)source;
next_second_group_character:
            /* Other nonzero classes allocate a separate character row for each occupied cell. */
            if (((CharacterTemplate *)template_cursor)->field_0D[0] != 0) {
                scan_index = 1;
                if (uses_scenario_member_pool != 0) {
                    record_offset = sizeof(CharacterRecord);
                    for (;;) {
                        do {
                            second_character_index = scan_index;
                        } while (0);
                        if (((CharacterRecord *)((u8 *)g_scenario_character_records + record_offset))->secondary_class_id == 0) {
                            break;
                        }
                        scan_index++;
                        record_offset += sizeof(CharacterRecord);
                        if (scan_index >= 100) {
                            second_character_index = -1;
                            break;
                        }
                    }
                } else {
                    record_offset = sizeof(CharacterRecord56);
                    for (;;) {
                        do {
                            second_character_index = scan_index;
                        } while (0);
                        if (((CharacterRecord56 *)((u8 *)g_player_character_records + record_offset))->record.secondary_class_id == 0) {
                            break;
                        }
                        scan_index++;
                        record_offset += sizeof(CharacterRecord56);
                        if (scan_index >= 100) {
                            second_character_index = -1;
                            break;
                        }
                    }
                }
                {
                    int group_roster_flag;
                    if (second_character_index < 0) {
                        func_00023940(g_func_001957D0_record_error);
                        scan_index = second_character_index;
                        group_roster_flag = force_scenario_roster;
                    } else {
                        scan_index = second_character_index;
                        group_roster_flag = force_scenario_roster;
                    }
                    func_0019554C(
                        scan_index,
                        source,
                        1,
                        group_roster_flag,
                        (u32)normal_slots_or_index);
                }
                {
                    slot_cursor =
                        (u16 *)((u8 *)source_record + member_index);
                    member_index++;
                    ((u8 *)slot_cursor)[2] = second_character_index;
                    second_member_position =
                        ((CharacterTemplate *)template_cursor)->field_0D[0];
                    if (normal_slots_or_index) {
                        source_offset++;
                    } else {
                        source_offset++;
                    }
                    ((u8 *)slot_cursor)[7] = second_member_position - 1;
                }
                template_cursor++;
                if (source_offset < 3) {
                    goto next_second_group_character;
                }
            }
        }
    }
    /*
     * Template +0x10 selects the third group. Only the first three bytes at +0x16 are scanned
     * here. The running member index continues after the second group.
     */
    third_class_id = source->third_class_id;
    if (third_class_id == 1) {
        int slot_compare;
        int slot_uses_scenario_roster;
        u32 normal_slot_base;
        u8 *member_entry;
        slot_compare = masked_source_index < 30;
        slot_compare ^= 1;
        slot_uses_scenario_roster = force_scenario_roster || slot_compare;
        scenario_slot_base = (u32)D_801953F4;
        normal_slot_base = (u32)g_func_001957D0_normal_slots;
        template_cursor = (u32)source;
next_third_group_soldier:
        if (((CharacterTemplate *)template_cursor)->field_16[0] != 0) {
            scan_index = 0;
            if (slot_uses_scenario_roster != 0) {
                slot_cursor = (u16 *)scenario_slot_base;
                for (;;) {
                    do {
                        third_soldier_index = scan_index;
                    } while (0);
                    if (*slot_cursor == 0) {
                        break;
                    }
                    scan_index++;
                    slot_cursor++;
                    if (scan_index >= 120) {
                        third_soldier_index = -1;
                        break;
                    }
                }
            } else {
                slot_cursor = (u16 *)normal_slot_base;
                for (;;) {
                    do {
                        third_soldier_index = scan_index;
                    } while (0);
                    if (*slot_cursor == 0) {
                        break;
                    }
                    scan_index++;
                    slot_cursor++;
                    if (scan_index >= 120) {
                        third_soldier_index = -1;
                        break;
                    }
                }
            }
            if (third_soldier_index < 0) {
                func_00023940(g_func_001957D0_slot_error);
            }
            if (slot_uses_scenario_roster != 0) {
                ((u16 *)scenario_slot_base)[third_soldier_index] = D_801953F2;
                g_func_001957D0_special_slot_state[third_soldier_index] = 0;
            } else {
                ((u16 *)normal_slot_base)[third_soldier_index] = D_80190F82.pool.maximum;
                g_func_001957D0_normal_slot_state[third_soldier_index] = 0;
            }
            member_entry = (u8 *)source_record + member_index;
            member_entry[2] = third_soldier_index + 100;
            member_entry[7] =
                ((CharacterTemplate *)template_cursor)->field_16[0] - 1;
            template_cursor++;
            member_index++;
            if ((int)template_cursor < (int)((u32)source + 3)) {
                goto next_third_group_soldier;
            }
        }
    } else if (third_class_id != 0) {
        u32 second_source_index;
        int uses_scenario_index;
        int record_index;
        int record_uses_scenario_roster;
        second_source_index = (u8)masked_source_index;
        if (member_index) {
            uses_scenario_index = second_source_index < 30;
        } else {
            uses_scenario_index = second_source_index < 30;
        }
        uses_scenario_index ^= 1;
        template_cursor = (u32)source;
        record_uses_scenario_roster = force_scenario_roster | uses_scenario_index;
next_third_group_character:
        if (((CharacterTemplate *)template_cursor)->field_16[0] != 0) {
            scan_index = 1;
            if (record_uses_scenario_roster != 0) {
                record_offset = sizeof(CharacterRecord);
                for (;;) {
                    int occupied;
                    do {
                        occupied = ((CharacterRecord *)((u8 *)g_scenario_character_records + record_offset))->secondary_class_id;
                    } while (0);
                    if (!occupied) {
                        record_index = scan_index;
                        break;
                    }
                    scan_index++;
                    record_offset += sizeof(CharacterRecord);
                    if (scan_index >= 100) {
                        record_index = -1;
                        break;
                    }
                }
            } else {
                record_offset = sizeof(CharacterRecord56);
                for (;;) {
                    int occupied;
                    do {
                        occupied = ((CharacterRecord56 *)((u8 *)g_player_character_records + record_offset))->record.secondary_class_id;
                    } while (0);
                    if (!occupied) {
                        record_index = scan_index;
                        break;
                    }
                    scan_index++;
                    record_offset += sizeof(CharacterRecord56);
                    if (scan_index >= 100) {
                        record_index = -1;
                        break;
                    }
                }
            }
            {
                int group_roster_flag;
                if (record_index < 0) {
                    func_00023940(g_func_001957D0_record_error);
                    scan_index = record_index;
                    group_roster_flag = force_scenario_roster;
                } else {
                    scan_index = record_index;
                    group_roster_flag = force_scenario_roster;
                }
                func_0019554C(
                    scan_index,
                    source,
                    2,
                    group_roster_flag,
                    second_source_index);
            }
            {
                u8 *member_entry;
                member_entry = (u8 *)source_record + member_index;
                member_entry[2] = record_index;
                member_entry[7] =
                    ((CharacterTemplate *)template_cursor)->field_16[0] - 1;
                template_cursor++;
            }
            member_index++;
            if ((int)template_cursor < (int)((u32)source + 3)) {
                goto next_third_group_character;
            }
        }
    }
    /* Finalize the squad after all groups and clear all ten carried bytes before presets. */
    do {
        source_record->field_18 = stage_squad_get_movement_type((u8 *)source_record);
    } while (0);
    bzero(source_record->items, 10);
}

/* === Carried item presets === */
/*
 * Build the carried list for squad index by cycling preset0, preset1 and preset2. Each
 * selector chooses a pattern of item IDs and gaps. A complete pattern can overshoot capacity.
 * Only the first capacity bytes are packed, in ascending item order with zeros omitted.
 *
 * For capacity 8, selectors (3, 2, 2) produce 1 1 2 0 0 0 4 5. There is no room for phase 2 in
 * this case. The stored items begin 1 1 2 4 5 and the rest stay empty.
 */
/* The accepted direct callers pass byte-valued arguments and ignore the result.
 * This private declaration does not establish the original formal return type. */
void scenario_init_squad_items_from_presets(u8 index, u8 preset0, u8 preset1, u8 preset2)
{
    u8 *buffer;
    s32 position;
    s32 primaryValue;
    u8 *destination;
    s32 capacity;
    s32 count;
    s32 phase;
    s32 kind;
    s32 scanIndex;
    s32 secondaryValue;
    u32 sourceIndex;

    /*
     * The construction buffer holds 20 bytes. The squad stores ten, so keep capacity within
     * ten.
     */
    buffer = resource_alloc(20);
    bzero(buffer, 20);
    /* The accepted helper returns a word; retail consumes only its low16 bits. */
    capacity = (u16)stage_map_calc_squad_item_capacity(index);

    /* Keep both byte values available across the joined construction entry.
     * The separate count definitions and joined phase guard are significant
     * to KMC's CSE/COMBINE passes and preserve its otherwise unused frame slot. */
    /*
     * All zeros skip construction. With positive capacity a nonzero triple needs at least one
     * recognized selector or the loop cannot advance.
     */
    if (((primaryValue = preset0) != 0) |
        ((secondaryValue = preset1) != 0)) {
        count = 0;
        goto build_item_patterns;
    }
    if (preset2) {
        count = 0;
build_item_patterns:
        phase = 0;
        if (phase < capacity) {
            /* A known-zero write position lets KMC derive the moving cursor.
             * Keep the logical count updates beside each write: its allocator
             * weighs these uses before COMBINE merges adjacent increments. */
            position = 0;
            do {
                switch (phase) {
                case 0:
                    /*
                     * Phase 0 patterns by selector, including the gaps that consume capacity.
                     * 1 = [1 0 0 0 0]     2 = [1 1 0 0]     3 = [1 1 2 0 0 0]
                     * 4 = [2 2 0 0]       5 = [2 2 3 0 0 0]     6 = [3 3 0 0]
                     */
                    switch ((u8)primaryValue) {
                    case 1:
                        buffer[position++] = 1;
                        position += 4;
                        count += 5;
                        break;
                    case 2:
                        buffer[position++] = 1;
                        count++;
                        buffer[position++] = 1;
                        position += 2;
                        count += 3;
                        break;
                    case 3:
                        buffer[position++] = 1;
                        count++;
                        buffer[position++] = 1;
                        count++;
                        buffer[position++] = 2;
                        position += 3;
                        count += 4;
                        break;
                    case 4:
                        buffer[position++] = 2;
                        count++;
                        buffer[position++] = 2;
                        position += 2;
                        count += 3;
                        break;
                    case 5:
                        buffer[position++] = 2;
                        count++;
                        buffer[position++] = 2;
                        count++;
                        buffer[position++] = 3;
                        position += 3;
                        count += 4;
                        break;
                    case 6:
                        buffer[position++] = 3;
                        count++;
                        buffer[position++] = 3;
                        position += 2;
                        count += 3;
                        break;
                    }
                    phase = 1;
                    break;
                case 1:
                    /* Phase 1 emits the pair (4,4), (4,5) or (5,5) for selectors 1, 2 or 3. */
                    /* This is a byte conversion. KMC combines the shift pair
                     * through the selector copy; a u8 cast leaves an extra
                     * mask. The s32 result retains signed switch comparisons. */
                    switch ((s32)(((u32)secondaryValue << 24) >> 24)) {
                    case 1:
                        buffer[position++] = 4;
                        count++;
                        buffer[position++] = 4;
                        count++;
                        break;
                    case 2:
                        buffer[position++] = 4;
                        count++;
                        buffer[position++] = 5;
                        count++;
                        break;
                    case 3:
                        buffer[position++] = 5;
                        count++;
                        buffer[position++] = 5;
                        count++;
                        break;
                    }
                    phase = 2;
                    break;
                case 2:
                    /* Phase 2 emits one or two copies of item 6, then the cycle starts over. */
                    switch (preset2) {
                    case 1:
                        buffer[position++] = 6;
                        count++;
                        break;
                    case 2:
                        buffer[position++] = 6;
                        count++;
                        buffer[position++] = 6;
                        count++;
                        break;
                    }
                    phase = 0;
                    break;
                }
            } while (count < capacity);
        }
    }

    sourceIndex = index;
    destination = g_squad_records[sourceIndex].items;
    bzero(destination, 10);
    if (preset0 || preset1 || preset2) {
        kind = 1;
        scanIndex = 0;
        count = 0;
        /*
         * Rescan from byte zero for each kind. On exhaustion the final increment can test byte
         * zero for 7, which none of the patterns emit.
         */
        while (count < capacity && kind < 7) {
            if (scanIndex >= capacity) {
                kind++;
                scanIndex = 0;
            }
            if (buffer[scanIndex] == kind) {
                destination[count++] = kind;
                /* For a player squad each packed item also enters inventory in mode 1. */
                if (sourceIndex < 30)
                    func_00130E60(kind, 1);
            }
            scanIndex++;
        }
    }
    resource_free(buffer);
}

/* === Stage entry === */
/* Isolate the 17-byte copy so KMC reloads the destination after clearing the row. */
static __inline__ void copy_slot_name(u8 *name)
{
    *(StageSlotName17 *) name = D_802172D0;
}

/*
 * Load settings, pickups, orders and placement data into the stage globals. Placement rows are
 * writable. The first pass consumes the slot high bit and stores the masked index back for
 * legion construction. Recovery exclusions are refreshed even when section 1 is absent.
 */
void func_001960A8(void) {
    f32 position[3];
    f32 divisor;
    f32 maxX, maxY, first_max_y, first_max_x;
    void *bounds;
    s32 count;
    u8 *section1;
    u8 *templates;
    s32 previous_group;
    s32 placement_x;
    s32 index;
    void *cursor0;
    void *cursor1;
    s16 offset;
    s32 hi, lo;
    s32 flagComparison;
    s32 active_value;
    u8 headerScenario;
    s32 resourceOne, resourceMask;
    u16 *healthLevel;
    s32 drop_value;
    s32 healthValue;
    u16 *row_drops;
    u16 template_id;
    s32 scenario_id;
    s32 final_item_id;
    f32 bounds_min_x;
    f32 bounds_min_y;
    f32 row_pos_z;
    f32 row_pos_x;
    f32 group_min_y;
    f32 group_min_x;
    f32 group_pos_x;
    f32 group_pos_z;
    f32 unit_scale;
    s32 *leader_unit_flags;
    s32 *leader_unit_state;
    s32 *member_unit_flags;
    s32 legion_entry_offset;
    s32 work_value;
    s32 is_enemy_unit;
    s32 char_record_offset;
    s32 class_equip_offset;
    s32 active_row_count;
    s32 leader_squad_offset;
    s32 member_squad_offset;
    s32 inactive_squad_offset;
    s32 item_slot_index;
    s32 legion_members_base;
    s32 legion_stride_offset;
    s32 squad_flag_offset;
    u8 *group_row;
    s32 player_unit_addr;
    s32 enemy_unit_addr;
    s32 spawn_copy_index;
    s32 legion_slot_index;
    s32 equip_squad_offset;
    u32 group_slot_or_end;
    s32 bonus_char_offset;
    s32 legion_slot_twice;
    s32 free_char_offset;
    s32 section3_offset;
    u8 *section3Count;
    s32 section2_offset;
    s32 legion_scan_offset;
    s32 new_character_index;
    s32 player_legion_count;
    u16 *resource_table_base;
    u16 *resource_entry_ptr;
    u8 *template_stream;
    u8 *squad_member_ptr;
    u8 *squad_members_row;
    s32 entry_cursor_or_index;
    u8 *bonus_class_ptr;
    u8 *item_slot_ptr;
    s32 member_char_id;
    s32 row_unit_slot;
    s32 bonus_class_id;
    s32 raw_row_count;
    s32 stage_level_byte;
    s32 section3_count;
    s32 scenario_flag_val;
    s32 starting_level_52;
    s32 starting_level_56;
    s32 stream_byte_val;
    s32 row_group_id;
    s32 legion_scenario_id;
    s32 header_param_byte;
    s32 scratch_calc;
    u8 legion_flags_byte;
    s32 unit_slot_id;
    s32 unit_behavior_id;
    s32 unit_scale_code;
    s32 legion_group_id;
    s32 secondary_class_id_52;
    s32 secondary_class_id_56;
    s32 active_group_id;
    s32 placement_y_or_enemy_count;
    CharacterRecord56 *new_character;
    u8 *stage_data_header;
    void *resource_stream;
    void *section0_cursor;

    /*
     * The pointer table starts 0x36 bytes before D_800E7AC6. The first four signed
     * halfwords are offsets from that header. Zero means the section is absent.
     */
    stage_data_header = *(u8 **)((u32)D_800E7AC6 + *D_800E7AC6 * 4 - 0x36);
    offset = ((s16 *)stage_data_header)[0];
    section0_cursor = 0;
    if (offset != 0) {
        section0_cursor = stage_data_header + offset;
    }
    offset = ((s16 *)stage_data_header)[1];
    section1 = 0;
    if (offset != 0) {
        section1 = stage_data_header + offset;
    }
    offset = ((s16 *)stage_data_header)[2];
    cursor0 = 0;
    if (offset != 0) {
        cursor0 = stage_data_header + offset;
    }
    offset = ((s16 *)stage_data_header)[3];
    cursor1 = 0;
    if (offset != 0) {
        cursor1 = stage_data_header + offset;
    }
    /* === Map pickups and stage settings === */
    if (section0_cursor != 0) {
        headerScenario = D_8018F481;
        /* Read the pickup resource index at a stride of 12 bytes per stage. */
        scratch_calc = headerScenario << 1;
        scratch_calc += headerScenario;
        scratch_calc <<= 2;
        resource_stream = boot_command_stream_dispatch(0x021AF9F8, 0, -3, ((StageMapParameters *)((u8 *)D_801E7E10 + scratch_calc))->resource_index);
        index = 0;
        /*
         * One count byte precedes the six byte pickup rows. Keep the count within the 16
         * entries available between the parallel arrays.
         */
        stream_byte_val = *(u8 *)resource_stream++;
        *(u8 *)((u32)D_801F0FE2) = stream_byte_val;
        if (stream_byte_val != 0) {
            resourceOne = 1;
            resourceMask = 0x8000;
            resource_table_base = (u16 *)(D_801F0FE2 + 2);
            resource_entry_ptr = resource_table_base;
            do {
                /*
                 * Store event ID, X and Z separately. Reusing an event ID shares its collected
                 * bit.
                 */
                *(u8 *)(((u32)D_801F1024) + index) = *(u8 *)resource_stream++;
                *(u8 *)(((u32)D_801F1004) + index) = *(u8 *)resource_stream++;
                *(u8 *)(((u32)D_801F1014) + index) = *(u8 *)resource_stream++;
                /*
                 * Only selector 1 seeds the equipment bit. The ID is added to that seed, so
                 * keep it below 0x8000 to avoid a carry out of the halfword.
                 */
                if (*(u8 *)resource_stream++ == resourceOne) {
                    *resource_entry_ptr = resourceMask;
                } else {
                    *resource_entry_ptr = 0;
                }
                hi = *(u8 *)resource_stream++;
                lo = *(u8 *)resource_stream++;
                *resource_entry_ptr += (hi << 8) + lo;
                index++;
                resource_entry_ptr++;
            } while (index < *((u8 *)resource_table_base - 2));
        }
        boot_command_stream_resource_node_dispatch(0x021AF9F8, 0, -0x11);
        /*
         * Section 0 stores level, victory mode, defeat mode, start hour and minute, then
         * deadline hour and minute. The stage outcome handler tests defeat before victory.
         * Defeat mode 2 adds a clock check to the mode 1 checks.
         */
        *(u8 *)D_801F1035 = *(u8 *)section0_cursor++;
        *(u8 *)D_801F1036 = *(u8 *)section0_cursor++;
        *(u8 *)D_801F1037 = *(u8 *)section0_cursor++;
        *(s16 *)g_stage_clock_hour = *(u8 *)section0_cursor++;
        stream_byte_val = *(u8 *)section0_cursor++;
        *(u8 *)D_80196A2F = 0;
        *(u8 *)g_stage_clock_minute = stream_byte_val;
        header_param_byte = *(u8 *)section0_cursor;
        D_801F0E0C = header_param_byte;
        *(u8 *)D_801F0E0D = *((u8 *)section0_cursor + 1);
        /* A zero deadline hour becomes 0xFF. The minute is retained. */
        if (header_param_byte == 0) {
            D_801F0E0C = 0xFF;
        }
    } else {
        /* Without section 0 only the level gets a default here. */
        D_801F1035[0] = 1U;
    }
    section3_offset = (u32)D_801F1035;
    stage_level_byte = *(u8 *)section3_offset;
    *(u8 *)((u32)D_80196AA4) = stage_level_byte;
    *(u8 *)((u32)D_801936AC) = stage_level_byte;
    /* === Order tables === */
    /*
     * Section 3 copies ten bytes per condition. A present section resets the condition mask
     * even when empty. An absent one clears just the stored count.
     */
    if (cursor1 != 0) {
        section3_count = *(u8 *)cursor1;
        cursor1 = cursor1 + 1;
        *(u8 *)((u32)D_801F0E18) = section3_count;
        index = 0;
        if (section3_count != 0) {
            section3Count = (u8 *)(section3_offset - 0x21D);
            section3_offset = 0;
            do {
                *(u8 *)(((u32)D_801F0E19) + section3_offset) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E1A) + section3_offset) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E1B) + section3_offset) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E1C) + section3_offset) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E1D) + section3_offset) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E1E) + section3_offset) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E1F) + section3_offset) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E20) + section3_offset) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E21) + section3_offset) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E22) + section3_offset) = *(u8 *)cursor1++;
                index++;
                section3_offset += 10;
            } while (index < *section3Count);
        }
        *(s16 *)((u32)D_801F0EBA) = 0;
    } else {
        *(u8 *)((u32)D_801F0E18) = 0U;
    }
    /*
     * Section 2 copies 18 bytes per node. The count controls this loop only. Rows beyond it
     * are left untouched. Placement node IDs 4 through 19 address rows 0 through 15.
     */
    if (cursor0 != 0) {
        count = *(u8 *)cursor0;
        cursor0 = cursor0 + 1;
        index = 0;
        if (count != 0) {
            section2_offset = 0;
            do {
                *(u8 *)(((u32)D_801F0EBE) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EBF) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC0) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC1) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC2) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC3) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC4) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC5) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC6) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC7) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC8) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC9) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0ECA) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0ECB) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0ECC) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0ECD) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0ECE) + section2_offset) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0ECF) + section2_offset) = *(u8 *)cursor0++;
                index++;
                section2_offset += 18;
            } while (index < count);
        }
    }
    /* === Roster and map unit initialization === */
    /*
     * Stages 0x3F through 0x42 clear both soldier pools and character banks, all squads and
     * legions, the order tables, both inventories and the first 30 map units.
     */
    if (stage_is_id_3f_to_42() != 0) {
        bzero((void *)((u32)&g_player_soldier_pool), 0x16C);
        bzero((void *)((u32)g_player_character_records), 0x15E0);
        bzero((void *)((u32)g_squad_records), 0x2EE);
        bzero((void *)((u32)g_legion_records), 0x6E);
        bzero((void *)((u32)g_character_roster_order), 0x64);
        bzero((void *)((u32)g_army_squad_order), 0x1E);
        bzero((void *)((u32)g_army_legion_order), 0xA);
        bzero((void *)((u32)g_item_inventory), 0xA0);
        bzero((void *)((u32)g_equipment_inventory), 0x458);
        bzero((void *)((u32)&g_scenario_soldier_pool), 0x16C);
        bzero((void *)((u32)g_scenario_character_records), 0x1450);
        bzero((void *)((u32)g_squad_records + 0x2EE), 0x1F4);
        bzero((void *)((u32)g_map_unit_pool), 0x1680);
        bzero((void *)((u32)g_map_unit_ptrs), 0x78);
        /* Rebuild player pointers from unit 29 down to zero, one 0xC0 byte MapUnit per slot. */
        index = 0x1D;
        cursor0 = (s32 *)((u32)g_map_unit_ptrs + 0x74);
        player_unit_addr = ((u32)g_map_unit_pool + 0x15C0);
        do {
            *(s32 *)cursor0 = player_unit_addr;
            cursor0 -= 4;
            index -= 1;
            player_unit_addr -= 0xC0;
        } while (index >= 0);
        scenario_flag_val = D_8018F481;
        scratch_calc = (scenario_flag_val == 0x3F) | (scenario_flag_val == 0x41);
        scenario_flag_val = 1;
        if (scratch_calc == 0) {
            scenario_flag_val = 2;
        }
        *(s8 *)((u32)D_8018A9F2) = scenario_flag_val;
    }
    /*
     * D_80187C64 addresses class 1 base HP. Its growth byte follows the halfword. For level L
     * the scenario soldier maximum is base + max(0, L - 1) * (growth + 1), stored in 16 bits.
     */
    resource_stream = D_80187C64;
    if (resource_stream) {
        stream_byte_val = *(u16 *)resource_stream;
    } else {
        stream_byte_val = *(u16 *)resource_stream;
    }
    healthLevel = (u16 *)D_801F1035;
    scratch_calc = *(u8 *)healthLevel;
    work_value = (s32)&D_801953F2;
    *(u16 *)work_value = stream_byte_val;
    if ((u32)scratch_calc >= 2) {
        index = 0;
        if (scratch_calc - 1 > 0) {
            resource_stream = (void *)(s32)*(u8 *)(resource_stream + 2);
            do {
                {
                    healthValue = *(u16 *)work_value;
                    index++;
                    scratch_calc = *(u8 *)healthLevel;
                    healthValue++;
                    stream_byte_val = (s32)resource_stream + healthValue;
                    scratch_calc--;
                    scratch_calc = index < scratch_calc;
                    *(u16 *)work_value = stream_byte_val;
                }
            } while (scratch_calc);
        }
    }
    /* Only the four reset stages copy this maximum into the player soldier pool. */
    if (stage_is_id_3f_to_42() != 0) {
        D_80190F82.pool.maximum = D_801953F2;
    }
    /* Initialize slot zero with the scene's class and level inputs. */
    bzero(g_scenario_character_records, sizeof(g_scenario_character_records[0]));
    secondary_class_id_52 = *(u8 *)((u32)D_80187CA1);
    copy_slot_name(g_scenario_character_records[0].name);
    *(s8 *)((u32)D_80195571) = 1;
    if (secondary_class_id_52 == 0) {
        secondary_class_id_52 = 1;
    }
    starting_level_52 = D_801F1035[0];
    character_init_stats_to_level(&g_scenario_character_records[0], (*(u8 *)((u32)D_80195572) = secondary_class_id_52, *(u8 *)((u32)D_80195573) = starting_level_52));
    *(s16 *)((u32)D_8019558A) = 0;
    *(s16 *)((u32)D_8019558C) = 0;
    *(s16 *)((u32)D_8019558E) = 0;
    *(s16 *)((u32)D_80195590) = 0;
    *(s8 *)((u32)D_80195592) = 0;
    *(s8 *)((u32)D_80195593) = 0;
    /* The reset stages also initialize row zero in the extended player bank. */
    if (stage_is_id_3f_to_42() != 0) {
        bzero(g_player_character_records, sizeof(g_player_character_records[0]));
        secondary_class_id_56 = *(u8 *)((u32)D_80187CA1_second);
        copy_slot_name(g_player_character_records[0].record.name);
        *(s8 *)((u32)D_80193BD1) = 1;
        if (secondary_class_id_56 == 0) {
            secondary_class_id_56 = 1;
        }
        starting_level_56 = D_801F1035_second[0];
        character_init_stats_to_level(&g_player_character_records[0].record, (*(u8 *)((u32)D_80193BD2) = secondary_class_id_56, *(u8 *)((u32)D_80193BD3) = starting_level_56));
    }
    /* Always rebuild the 20 scenario map pointers for squad indices 30 through 49. */
    enemy_unit_addr = ((u32)D_801F2700);
    bzero((void *)((u32)D_801F2700), 0xF00);
    cursor0 = (s32 *)((u32)D_801F0D28);
    bzero((void *)((u32)D_801F0D28), 0x50);
    index = 0x1E;
    do {
        *(s32 *)cursor0 = enemy_unit_addr;
        cursor0 += 4;
        index += 1;
        enemy_unit_addr += 0xC0;
    } while (index < 0x32);
    index = 0;
    /* In the ten legion rows, clear enable bit 0 only where bits 0x80 and 1 are both set. */
    flagComparison = 0x81;
    work_value = (s32)D_801969B9;
    do {
        legion_flags_byte = *(u8 *)work_value;
        index += 1;
        if ((legion_flags_byte & 0x81) == flagComparison) {
            *(u8 *)work_value = legion_flags_byte & 0xFE;
        }
        work_value += 0xB;
    } while (index < 0xA);
    /* === Placement and initial orders === */
    /*
     * Section 1 starts with a count followed by 0x12 byte rows. Presence also controls the
     * legion refresh and special inventory block, even when no rows are processed.
     */
    if (section1 != 0) {
        previous_group = 0;
        placement_x = 0;
        template_stream = boot_command_stream_dispatch(0x021AE74C, 0, -3, 0U);
        raw_row_count = *section1;
        legion_slot_index = 0;
        group_slot_or_end = 0;
        count = (s32) raw_row_count;
        placement_y_or_enemy_count = 0;
        templates = template_stream;
        section1 += 1;
        /* Stage flag 0x11 suppresses both row passes by masking the count to zero. */
        active_row_count = raw_row_count & (0 - (func_0005c110(0x11) == 0));
        entry_cursor_or_index = (s32)section1;
        active_group_id = 0;
        index = 0;
        count = active_row_count;
        if (active_row_count != 0) {
            bounds = (f32 *)D_801F0D98;
            divisor = 256.0f;
            row_drops = (u16 *)D_8019367C;
            cursor0 = (void *)(entry_cursor_or_index + 2);
            /* Typed views share the stream cursors to preserve KMC register allocation. */
#define PLACEMENT ((ScenarioPlacement *)cursor0)
#define PLACED_UNIT ((MapUnit *)cursor1)
next_placement:
            {
                /*
                 * A run with the same nonzero group ID shares its first X and Z. An
                 * independent row ends the run for coordinates.
                 */
                row_group_id = *(u8 *)entry_cursor_or_index;
                if (row_group_id != 0) {
                    if (active_group_id != row_group_id) {
                        placement_x = PLACEMENT->x;
                        placement_y_or_enemy_count = PLACEMENT->y;
                        active_group_id = row_group_id;
                    }
                } else {
                    active_group_id = 0;
                }
                work_value = PLACEMENT->template_high << 8;
                template_id = PLACEMENT->template_low | work_value;
                /*
                 * These four stage and template pairs force the high slot bit before squad
                 * construction.
                 */
                scenario_id = D_8018F481;
                if ((scenario_id == 0x15) & (template_id == 0x1D6)) {
                    PLACEMENT->slot |= 0x80;
                }
                scenario_id = D_8018F481;
                if ((scenario_id == 0x1B) & (template_id == 0x15E)) {
                    PLACEMENT->slot |= 0x80;
                }
                scenario_id = D_8018F481;
                if ((scenario_id == 0x2A) & (template_id == 0x174)) {
                    PLACEMENT->slot |= 0x80;
                }
                scenario_id = D_8018F481;
                if ((scenario_id == 4) & (template_id == 0x205)) {
                    PLACEMENT->slot |= 0x80;
                }
                /*
                 * Template numbering starts at one. Each packed CharacterTemplate spans 0x23
                 * bytes.
                 */
                func_001957D0((const CharacterTemplate *)(templates + (template_id - 1) * 0x23),
                              PLACEMENT->slot);
                unit_slot_id = PLACEMENT->slot & 0x7F;
                PLACEMENT->slot = unit_slot_id;
                /*
                 * Placement +0x0B seeds field_0C, the byte reduced after a member exchange.
                 * Encode strategies 1 through 4 at +0x0A for saved rows 0 through 3. Zero
                 * would store 0xFF.
                 */
                D_801971FC[unit_slot_id * sizeof(SquadRecord)] = PLACEMENT->field_09;
                (*(s8 *)(D_80197207 + ((PLACEMENT->slot * 0x19)))) = (s8) (PLACEMENT->field_08 - 1);
                map_unit_init_from_squad(PLACEMENT->slot);
                cursor1 = g_map_unit_ptrs[PLACEMENT->slot];
                PLACED_UNIT->eset_node_id = PLACEMENT->eset_node_id;
                PLACED_UNIT->bytes_bb[0] = PLACEMENT->field_07;
                /*
                 * A zero y byte selects site x minus one. Otherwise y supplies Z and each
                 * horizontal coordinate is min + (max - min) * byte / 256. The maximum lies
                 * one step beyond byte 255.
                 */
                if (active_group_id == 0) {
                    if (PLACEMENT->y == 0) {
                        func_0012EA80(PLACEMENT->x - 1, position);
                    } else {
                        first_max_x = ((f32 *)bounds)[2];
                        bounds_min_x = ((f32 *)bounds)[0];
                        first_max_x -= bounds_min_x;
                        first_max_x *= (f32) PLACEMENT->x;
                        first_max_x /= divisor;
                        row_pos_x = bounds_min_x + first_max_x;
                        first_max_y = ((f32 *)bounds)[3];
                        bounds_min_y = ((f32 *)bounds)[1];
                        first_max_y -= bounds_min_y;
                        position[0] = row_pos_x;
                        first_max_y *= (f32) PLACEMENT->y;
                        first_max_y /= divisor;
                        row_pos_z = bounds_min_y + first_max_y;
                        position[2] = row_pos_z;
                        /* Only independent units of kind 1 take the alternate height lookup. */
                        if (PLACED_UNIT->unit_kind == 1) {
                            position[1] = func_000F3428(*(u8 *)((u32)D_800E7AB9), row_pos_x, row_pos_z);
                        } else {
                            position[1] = func_000F315C(*(u8 *)((u32)D_800E7AB9), row_pos_x, row_pos_z);
                        }
                    }
                } else if (placement_y_or_enemy_count == 0) {
                    func_0012EA80(placement_x - 1, position);
                } else {
                    /* KMC barrier: preserve register allocation and float scheduling for group placement. */
                    do {
                        maxX = ((f32 *)bounds)[2];
                        group_min_x = ((f32 *)bounds)[0];
                        group_pos_x = group_min_x + (((maxX - group_min_x) * (f32) placement_x) / divisor);
                        group_min_y = ((f32 *)bounds)[1];
                        maxY = ((f32 *)bounds)[3];
                        group_pos_z = group_min_y + (((maxY - group_min_y) * (f32) placement_y_or_enemy_count) / divisor);
                    } while (0);
                    position[1] = func_000F315C(*(u8 *)((u32)D_800E7AB9), position[0] = group_pos_x, position[2] = group_pos_z);
                }
                /* Always zero; these live inputs preserve seven unused KMC spill slots. */
                func_00120BC0((RuntimeUnit *)cursor1, position[0], position[1], position[2],
                    (((u32)index << 1) | ((u32)cursor0 << 1) | ((u32)cursor1 << 1) |
                     ((u32)entry_cursor_or_index << 1) | ((u32)templates << 1) | ((u32)count << 1) |
                     ((u32)active_group_id << 1) | ((u32)bounds << 1)) & 1U);
                /*
                 * Clear active and squad deployed (0x04) for player slots, nodes at least
                 * 0x14, or nodes 4 through 19 with action byte 2. Other independent rows
                 * request a wake here. Legion anchors have a separate wake call below.
                 */
                if (PLACED_UNIT->squad_index < SQUAD_RECORD_COUNT ||
                    ((unit_behavior_id = PLACED_UNIT->eset_node_id) >= 4U &&
                     (unit_behavior_id >= 0x14U || ((unit_behavior_id -= 4),
                      D_801F0EBF[unit_behavior_id * 18] == 2)))) {
                    PLACED_UNIT->flags &= ~MAP_UNIT_FLAG_ACTIVE;
                    inactive_squad_offset = PLACEMENT->slot * 0x19;
                    (*(s8 *)(D_801971F1 + (inactive_squad_offset))) = (s8) ((*(u8 *)(D_801971F1 + (inactive_squad_offset))) & 0xFB);
                } else if (*(u8 *)entry_cursor_or_index == 0) {
                    func_00121DA8(cursor1);
                }
                /*
                 * scale_code sets both facing angles. Codes 1 through 8 advance by eighths of
                 * a turn, with 1 at 0.75 and 3 at zero.
                 */
                unit_scale_code = PLACEMENT->scale_code;
                if (unit_scale_code >= 3U) {
                    unit_scale = ((f32) (unit_scale_code - 1) * 0.125f) - 0.25f;
                } else {
                    unit_scale = ((f32) (unit_scale_code - 1) * 0.125f) + 0.75f;
                }
                PLACED_UNIT->angle = unit_scale;
                PLACED_UNIT->target_angle = unit_scale;
                /*
                 * Initialize items even on inactive rows. Scenario slots also store a drop
                 * code. Any nonzero drop flag sets bit 15 with a bitwise OR after assembling
                 * the ID.
                 */
                scenario_init_squad_items_from_presets(PLACEMENT->slot, PLACEMENT->presets[0], PLACEMENT->presets[1], PLACEMENT->presets[2]);
                if (PLACED_UNIT->squad_index >= 0x1EU) {
                    index += 1;
                    work_value = PLACEMENT->drop_low;
                    drop_value = work_value | (PLACEMENT->drop_high << 8);
                    /*
                     * The victory handler checks row_drops[30] first and falls back to
                     * row_drops[31] when the first code is zero.
                     */
                    row_drops[PLACEMENT->slot] = drop_value;
                    if (PLACEMENT->drop_flag != 0) {
                        row_drops[PLACEMENT->slot] |= 0x8000;
                    }
                } else {
                    index += 1;
                }
                cursor0 += 0x12;
                entry_cursor_or_index += 0x12;
            }
            if (index < count) {
                goto next_placement;
            }
        }
        /* === Legion construction === */
        /*
         * Read the same rows again using the masked squad indices. A zero group is skipped
         * without resetting previous_group here. Keep each legion together and limit it to the
         * five squad links in a LegionRecord.
         */
        entry_cursor_or_index = (s32)section1;
        placement_y_or_enemy_count = 9;
        player_legion_count = 0;
        index = 0;
        if (count != 0) {
            cursor1 = (void *)0xFF;
            legion_members_base = ((u32)D_801969BA);
            bounds = g_map_unit_ptrs;
            cursor0 = (void *)(entry_cursor_or_index + 2);
            do {
                legion_group_id = *(u8 *)entry_cursor_or_index;
                if (legion_group_id != 0) {
                    row_unit_slot = PLACEMENT->slot;
                    is_enemy_unit = row_unit_slot >= 0x1EU;
                    if (legion_group_id != previous_group) {
                        previous_group = (s32) legion_group_id;
                        group_slot_or_end = 0;
                        /*
                         * The first slot decides the numbering range. Player numbering starts
                         * at 1 and scenario numbering at 10.
                         */
                        if (is_enemy_unit & 0xFF) {
                            placement_y_or_enemy_count += 1;
                        } else {
                            player_legion_count += 1;
                        }
                        /*
                         * Search indices 1 through 9 for a disabled legion. Exhaustion leaves
                         * -1, with no general fallback before the writes.
                         */
                        work_value = 1;
                        legion_scan_offset = 0xB;
                        for (;;) {
                            u8 flags;
                            do {
                                flags = D_801969B9[legion_scan_offset];
                            } while (0);
                            if (!(flags & 1)) {
                                legion_slot_index = work_value;
                                break;
                            }
                            work_value++;
                            legion_scan_offset += 0xB;
                            if (work_value >= 10) {
                                legion_slot_index = -1;
                                break;
                            }
                        }
                        /* Stages 0x40 and 0x42 force group 4 into legion slot zero. */
                        legion_scenario_id = D_8018F481;
                        scratch_calc = (legion_scenario_id == 0x40) | (legion_scenario_id == 0x42);
                        if (scratch_calc != 0) {
                            legion_slot_index &= 0 - (*(u8 *)entry_cursor_or_index != 4);
                        }
                        legion_slot_twice = legion_slot_index * 2;
                        (*(u8 *)(D_801969B9 + ((((legion_slot_twice + legion_slot_index) * 4) - legion_slot_index)))) = (is_enemy_unit & 0xFF) ? 0x81 : 1;
                        legion_entry_offset = legion_slot_index * 0xB;
                        (*(s8 *)(D_801969BF + (legion_entry_offset))) = 0;
                        /*
                         * Prefix byte +1 supplies formation. Fill all five links with 0xFF
                         * before writing the anchor in link zero.
                         */
                        stream_byte_val = ((u8 *)cursor0)[-1];
                        (*(u8 *)(D_801969BA + (legion_entry_offset))) = (u32)cursor1;
                        (*(u8 *)(D_801969BB + (legion_entry_offset))) = (u32)cursor1;
                        (*(u8 *)(D_801969BC + (legion_entry_offset))) = (u32)cursor1;
                        (*(u8 *)(D_801969BD + (legion_entry_offset))) = (u32)cursor1;
                        (*(u8 *)(D_801969BE + (legion_entry_offset))) = (u32)cursor1;
                        (*(u8 *)(D_801969C0 + (legion_entry_offset))) = stream_byte_val;
                        *(u8 *)(legion_entry_offset + legion_members_base + group_slot_or_end) = PLACEMENT->slot;
                        group_slot_or_end += 1;
                        if (is_enemy_unit & 0xFF) {
                            g_legion_records[legion_slot_index].number = placement_y_or_enemy_count;
                        } else {
                            g_legion_records[legion_slot_index].number = player_legion_count;
                        }
                        /*
                         * The anchor gets both unit bits 0x40 and 0x80 and squad bit 0x02.
                         * Scenario anchors request a wake here.
                         */
                        leader_unit_flags = ((s32 **)bounds)[PLACEMENT->slot];
                        *leader_unit_flags |= 0x40;
                        leader_unit_state = ((s32 **)bounds)[PLACEMENT->slot];
                        *leader_unit_state |= 0x80;
                        leader_squad_offset = PLACEMENT->slot * 0x19;
                        (*(s8 *)(D_801971F1 + (leader_squad_offset))) = (s8) ((*(u8 *)(D_801971F1 + (leader_squad_offset))) | 2);
                        if (is_enemy_unit & 0xFF) {
                            func_00121DA8(((RuntimeUnit **)bounds)[PLACEMENT->slot]);
                        }
                    } else {
                        /*
                         * Append a squad to the current group, set its unit link bit and clear
                         * its squad anchor bit.
                         */
                        *(u8 *)((legion_slot_index * 0xB) + legion_members_base + group_slot_or_end) = row_unit_slot;
                        member_unit_flags = ((s32 **)bounds)[PLACEMENT->slot];
                        *member_unit_flags |= 0x40;
                        member_squad_offset = PLACEMENT->slot * 0x19;
                        group_slot_or_end += 1;
                        (*(s8 *)(D_801971F1 + (member_squad_offset))) = (s8) ((*(u8 *)(D_801971F1 + (member_squad_offset))) & 0xFD);
                    }
                }
                index++;
                cursor0 += 0x12;
                entry_cursor_or_index += 0x12;
            } while (index < count);
        }
        index = 0;
#undef PLACED_UNIT
#undef PLACEMENT
        /*
         * Refresh all enabled legions. Byte +0x09 caches movement and +0x0A receives 11 minus
         * the occupied link count.
         */
        entry_cursor_or_index = (s32)g_map_unit_ptrs;
        active_value = 0xB;
        group_row = (u8 *)g_legion_records;
        legion_stride_offset = 0;
        do {
            if ((*(u8 *)(D_801969B9 + legion_stride_offset)) & 1) {
                (*(s8 *)(D_801969C1 + (legion_stride_offset))) = stage_legion_get_movement_type(group_row);
                (*(s8 *)(D_801969C2 + (legion_stride_offset))) = (s8) (active_value - map_unit_count_legion_squads(((RuntimeUnit **)entry_cursor_or_index)[D_801969BA[legion_stride_offset]]));
            }
            group_row += 0xB;
            index += 1;
            legion_stride_offset += 0xB;
        } while (index < 0xA);
        boot_command_stream_resource_node_dispatch(0x021AE74C, 0, -0x11);
        /* === Starting inventory for stages 0x3F through 0x42 === */
        /*
         * Set the player soldier reserve to 30. Each enabled player squad gets item 0x1C in
         * its first empty slot if one exists. This scan uses all ten bytes regardless of
         * computed capacity.
         */
        if (stage_is_id_3f_to_42() != 0) {
            *(s8 *)((u32)D_80190F81) = 0x1E;
            entry_cursor_or_index = 0;
            active_value = 0x1C;
            cursor1 = (u8 *)((u32)D_801971FD);
            squad_flag_offset = 0;
            do {
                if ((*(u8 *)(D_801971F1 + (squad_flag_offset))) & 1) {
                    item_slot_index = 0;
                    item_slot_ptr = cursor1;
                    do {
                        item_slot_index++;
                        if (*item_slot_ptr == 0) {
                            *item_slot_ptr = active_value;
                            func_00130E60(0x1C, 1);
                            break;
                        }
                        item_slot_ptr++;
                    } while (item_slot_index < 10);
                }
                cursor1 += sizeof(SquadRecord);
                entry_cursor_or_index += 1;
                squad_flag_offset += 0x19;
            } while (entry_cursor_or_index < 0x1E);
            entry_cursor_or_index = 0;
            /*
             * For character IDs 1 through 99 in enabled player squads, account for all four
             * primary class defaults and all four stored overrides separately. Equal words are
             * passed twice.
             */
            squad_members_row = (u8 *)((u32)D_801971F2);
            equip_squad_offset = 0;
            do {
                if ((*(u8 *)(D_801971F1 + (equip_squad_offset))) & 1) {
                    squad_member_ptr = squad_members_row;
                    group_slot_or_end = (u32)(squad_members_row + 5);
                    do {
                        member_char_id = *squad_member_ptr;
                        if ((member_char_id != 0) & (member_char_id < 0x64U)) {
                            char_record_offset = member_char_id * 0x38;
                            class_equip_offset = (*(u8 *)(D_80193BD1 + (char_record_offset))) * 0x48;
                            inventory_add_and_equip_equipment((*(u16 *)(D_80187C42 + (class_equip_offset))));
                            inventory_add_and_equip_equipment((*(u16 *)(D_80187C44 + (class_equip_offset))));
                            inventory_add_and_equip_equipment((*(u16 *)(D_80187C46 + (class_equip_offset))));
                            inventory_add_and_equip_equipment((*(u16 *)(D_80187C48 + (class_equip_offset))));
                            inventory_add_and_equip_equipment((*(u16 *)(D_80193BEA + (char_record_offset))));
                            inventory_add_and_equip_equipment((*(u16 *)(D_80193BEC + (char_record_offset))));
                            inventory_add_and_equip_equipment((*(u16 *)(D_80193BEE + (char_record_offset))));
                            inventory_add_and_equip_equipment((*(u16 *)(D_80193BF0 + (char_record_offset))));
                        }
                        squad_member_ptr += 1;
                    } while ((s32)squad_member_ptr < (s32)group_slot_or_end);
                }
                squad_members_row += 0x19;
                entry_cursor_or_index += 1;
                equip_squad_offset += 0x19;
            } while (entry_cursor_or_index < 0x1E);
            /*
             * Stage 0x41 also adds unassigned characters. D_802172BC holds class and count
             * pairs terminated by class 0xFF. Each copy gets the same ID for both classes and
             * starts at the stage level.
             */
            if ((D_8018F481 == 0x41) && (*(u8 *)((u32)D_802172BC) != 0xFF)) {
                bonus_char_offset = 0;
                group_slot_or_end = (u32)D_802172BC + 1;
                bonus_class_ptr = (u8 *)((u32)D_802172BC);
                do {
                    entry_cursor_or_index = *(u8 *)group_slot_or_end;
                    bonus_class_id = *bonus_class_ptr;
                    spawn_copy_index = 0;
                    if (entry_cursor_or_index != 0) {
                        do {
                            /*
                             * Look for primary class zero starting at player row 1. The scan
                             * assumes there is room for the entire requested count.
                             */
                            new_character_index = 1;
                            if (*(u8 *)((u32)D_80193C09) != 0) {
                                free_char_offset = 0x38;
                                do {
                                    free_char_offset += 0x38;
                                    new_character_index += 1;
                                } while ((*(u8 *)(D_80193BD1 + (free_char_offset))) != 0);
                            }
                            new_character = &g_player_character_records[new_character_index];
                            new_character->record.primary_class_id = bonus_class_id;
                            new_character->record.secondary_class_id = bonus_class_id;
                            character_init_stats_to_level(&new_character->record, D_801F1035[0]);
                            new_character->record.equipment_slot_3 = 0;
                            new_character->record.equipment_slot_2 = 0;
                            new_character->record.equipment_slot_1 = 0;
                            new_character->record.equipment_slot_0 = 0;
                            new_character->record.fatigue = 0;
                            new_character->record.status_flags = 0;
                            character_assign_name(0, new_character_index & 0xFF);
                            new_character->field_34 = new_character_index;
                            new_character->field_37 = 0;
                            new_character->field_36 = 0;
                            new_character->experience = 0;
                            spawn_copy_index += 1;
                            inventory_add_and_equip_equipment(
                                g_class_records[new_character->record.primary_class_id].default_equipment_slot_0);
                            inventory_add_and_equip_equipment(
                                g_class_records[new_character->record.primary_class_id].default_equipment_slot_1);
                            inventory_add_and_equip_equipment(
                                g_class_records[new_character->record.primary_class_id].default_equipment_slot_2);
                            inventory_add_and_equip_equipment(
                                g_class_records[new_character->record.primary_class_id].default_equipment_slot_3);
                        } while (spawn_copy_index < (s32) entry_cursor_or_index);
                    }
                    bonus_char_offset += 2;
                    group_slot_or_end += 2;
                    bonus_class_ptr += 2;
                } while ((*(u8 *)(D_802172BC + (bonus_char_offset))) != 0xFF);
            }
            /*
             * Include the common last call when editing totals. Stages 0x3F and 0x40 grant
             * five of ID 1, two of ID 8 and two of ID 0x16 in mode zero.
             */
            if ((u32) (D_8018F481 - 0x3F) < 2U) {
                func_00130E60(1, 0);
                func_00130E60(1, 0);
                func_00130E60(1, 0);
                func_00130E60(1, 0);
                func_00130E60(1, 0);
                func_00130E60(8, 0);
                func_00130E60(8, 0);
                func_00130E60(0x16, 0);
                final_item_id = 0x16;
            } else {
                /*
                 * Stages 0x41 and 0x42 grant five each of IDs 2, 3, 4, 5 and 8, two of 0x15,
                 * three of 0x16 and two of 0x17.
                 */
                func_00130E60(2, 0);
                func_00130E60(2, 0);
                func_00130E60(2, 0);
                func_00130E60(2, 0);
                func_00130E60(2, 0);
                func_00130E60(3, 0);
                func_00130E60(3, 0);
                func_00130E60(3, 0);
                func_00130E60(3, 0);
                func_00130E60(3, 0);
                func_00130E60(4, 0);
                func_00130E60(4, 0);
                func_00130E60(4, 0);
                func_00130E60(4, 0);
                func_00130E60(4, 0);
                func_00130E60(5, 0);
                func_00130E60(5, 0);
                func_00130E60(5, 0);
                func_00130E60(5, 0);
                func_00130E60(5, 0);
                func_00130E60(8, 0);
                func_00130E60(8, 0);
                func_00130E60(8, 0);
                func_00130E60(8, 0);
                func_00130E60(8, 0);
                func_00130E60(0x15, 0);
                func_00130E60(0x15, 0);
                func_00130E60(0x16, 0);
                func_00130E60(0x16, 0);
                func_00130E60(0x16, 0);
                func_00130E60(0x17, 0);
                final_item_id = 0x17;
            }
            func_00130E60(final_item_id, 0);
        }
    }
    /*
     * Assignment to an enabled squad excludes a character from this recovery pass even before
     * deployment.
     */
    stage_rebuild_character_recovery_exclusions();
}
