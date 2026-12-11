#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/ovl03_terrain_height.h"
#include "game/stage_map_site.h"
#include "game/unit_record_lookup.h"

#include "game/boot_command_stream.h"
#include "game/character_record.h"
#include "game/character_template.h"
#include "game/record_name_selection.h"

extern unsigned char D_8018F481_check1[];
extern unsigned char D_8018F481_check2[];
extern unsigned char D_8018F481_check3[];
extern unsigned char D_8018F481_check4[];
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
extern unsigned char D_8018F481[];
extern unsigned char D_80190F81[];
extern unsigned char D_80190F82[];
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
extern unsigned char D_801953F2[];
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
extern unsigned char D_801974DE[];
extern unsigned char g_character_roster_order[];
extern unsigned char D_801E7E16[];
extern unsigned char g_map_unit_ptrs[];
extern unsigned char D_801F0D24[];
extern unsigned char D_801F0D28[];
extern unsigned char D_801F0D98[];
extern unsigned char D_801F0E0C[];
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
extern unsigned char D_801F0FE4[];
extern unsigned char D_801F1004[];
extern unsigned char D_801F1014[];
extern unsigned char D_801F1024[];
extern unsigned char D_801F1035[];
extern unsigned char D_801F1036[];
extern unsigned char D_801F1037[];
extern unsigned char g_map_unit_pool[];
extern unsigned char D_801F2640[];
extern unsigned char D_801F2700[];
extern unsigned char D_802172BC[];
extern unsigned char D_802172D0[];

typedef struct LoaderBytes17 { unsigned char bytes[17]; } LoaderBytes17;
extern LoaderBytes17 D_80195560_copy, D_80193BC0_copy, D_802172D0_copy_a, D_802172D0_copy_b;
typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef double f64;
typedef struct RuntimeUnit RuntimeUnit;
s32 func_0005c110(s32);
extern void func_00121DA8(RuntimeUnit *unit);
void func_00128E80(void);
u8 stage_legion_get_movement_type(u8 *);
void map_unit_init_from_squad(s32);
s32 func_00130794(void);
extern void func_00130E60(u16, u8);
void inventory_add_and_equip_equipment(u16);
void func_00195D9C(u8, u8, u8, u8);
void func_801CC480(void *, f32, f32, f32, s32);
void memset_00023780(void *, s32);

void func_001960A8(void) {
    f32 position[3];
    f32 divisor;
    f32 maxX, maxY, firstMaxY, firstMaxX;
    void *bounds;
    s32 count;
    u8 *section1;
    u8 *templates;
    s32 priorGroup;
    s32 placementX;
    s32 index;
    void *cursor0;
    void *cursor1;
    s16 offset;
    s32 hi, lo;
    s32 saved_legion_members_base;
    s32 flagComparison;
    s32 activeValue;
    u8 headerScenario;
    s32 resourceOne, resourceMask;
    u16 *healthLevel;
    s32 dropValue;
    s32 healthValue;
    void *rowDrops;
    u16 templateId;
    s32 scenarioId;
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
    s32 drop_entry_offset;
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
    void *stage_data_header;
    void *resource_stream;
    void *section0_cursor;

    stage_data_header = (*(void **)((s8 *)(((*(u8 *)((u32)D_800E7AC6) * 4) + ((u32)D_800E7AC6))) + (-0x36)));
    offset = (*(s16 *)((s8 *)(stage_data_header) + (0)));
    section0_cursor = 0;
    if (offset != 0) {
        section0_cursor = stage_data_header + offset;
    }
    offset = (*(s16 *)((s8 *)(stage_data_header) + (2)));
    section1 = 0;
    if (offset != 0) {
        section1 = stage_data_header + offset;
    }
    offset = (*(s16 *)((s8 *)(stage_data_header) + (4)));
    cursor0 = 0;
    if (offset != 0) {
        cursor0 = stage_data_header + offset;
    }
    offset = (*(s16 *)((s8 *)(stage_data_header) + (6)));
    cursor1 = 0;
    if (offset != 0) {
        cursor1 = stage_data_header + offset;
    }
    if (section0_cursor != 0) {
        headerScenario = *(u8 *)D_8018F481;
        scratch_calc = headerScenario << 1;
        scratch_calc += headerScenario;
        scratch_calc <<= 2;
        resource_stream = boot_command_stream_dispatch(0x021AF9F8, 0, -3, *(u8 *)(D_801E7E16 + scratch_calc));
        index = 0;
        stream_byte_val = *(u8 *)resource_stream++;
        *(u8 *)((u32)D_801F0FE2) = stream_byte_val;
        if (stream_byte_val != 0) {
            resourceOne = 1;
            resourceMask = 0x8000;
            resource_table_base = (u16 *)(D_801F0FE2 + 2);
            resource_entry_ptr = resource_table_base;
            do {
                *(u8 *)(((u32)D_801F1024) + index) = *(u8 *)resource_stream++;
                *(u8 *)(((u32)D_801F1004) + index) = *(u8 *)resource_stream++;
                *(u8 *)(((u32)D_801F1014) + index) = *(u8 *)resource_stream++;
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
        *(u8 *)D_801F1035 = *(u8 *)section0_cursor++;
        *(u8 *)D_801F1036 = *(u8 *)section0_cursor++;
        *(u8 *)D_801F1037 = *(u8 *)section0_cursor++;
        *(s16 *)g_stage_clock_hour = *(u8 *)section0_cursor++;
        stream_byte_val = *(u8 *)section0_cursor++;
        *(u8 *)D_80196A2F = 0;
        *(u8 *)g_stage_clock_minute = stream_byte_val;
        header_param_byte = *(u8 *)section0_cursor;
        *(u8 *)D_801F0E0C = header_param_byte;
        *(u8 *)D_801F0E0D = *((u8 *)section0_cursor + 1);
        if (header_param_byte == 0) {
            *(u8 *)0x801F0E0C = 0xFF;
        }
    } else {
        (*(u8 *)((s8 *)((void *)((u32)D_801F1035)) + (0))) = 1U;
    }
    section3_offset = (u32)D_801F1035;
    stage_level_byte = *(u8 *)section3_offset;
    *(u8 *)((u32)D_80196AA4) = stage_level_byte;
    *(u8 *)((u32)D_801936AC) = stage_level_byte;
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
    if (func_00130794() != 0) {
        memset_00023780((void *)((u32)&g_player_soldier_pool), 0x16C);
        memset_00023780((void *)((u32)g_player_character_records), 0x15E0);
        memset_00023780((void *)((u32)g_squad_records), 0x2EE);
        memset_00023780((void *)((u32)g_legion_records), 0x6E);
        memset_00023780((void *)((u32)g_character_roster_order), 0x64);
        memset_00023780((void *)((u32)g_army_squad_order), 0x1E);
        memset_00023780((void *)((u32)g_army_legion_order), 0xA);
        memset_00023780((void *)((u32)g_item_inventory), 0xA0);
        memset_00023780((void *)((u32)g_equipment_inventory), 0x458);
        memset_00023780((void *)((u32)&g_scenario_soldier_pool), 0x16C);
        memset_00023780((void *)((u32)g_scenario_character_records), 0x1450);
        memset_00023780((void *)((u32)g_squad_records + 0x2EE), 0x1F4);
        memset_00023780((void *)((u32)g_map_unit_pool), 0x1680);
        memset_00023780((void *)((u32)g_map_unit_ptrs), 0x78);
        index = 0x1D;
        cursor0 = (s32 *)((u32)g_map_unit_ptrs + 0x74);
        player_unit_addr = ((u32)g_map_unit_pool + 0x15C0);
        do {
            *(s32 *)cursor0 = player_unit_addr;
            cursor0 -= 4;
            index -= 1;
            player_unit_addr -= 0xC0;
        } while (index >= 0);
        scenario_flag_val = *(u8 *)((u32)D_8018F481);
        scratch_calc = (scenario_flag_val == 0x3F) | (scenario_flag_val == 0x41);
        scenario_flag_val = 1;
        if (scratch_calc == 0) {
            scenario_flag_val = 2;
        }
        *(s8 *)((u32)D_8018A9F2) = scenario_flag_val;
    }
    resource_stream = D_80187C64;
    if (resource_stream) {
        stream_byte_val = *(u16 *)resource_stream;
    } else {
        stream_byte_val = *(u16 *)resource_stream;
    }
    healthLevel = (u16 *)D_801F1035;
    scratch_calc = *(u8 *)healthLevel;
    work_value = (s32)D_801953F2;
    *(u16 *)work_value = stream_byte_val;
    if ((u32)scratch_calc >= 2) {
        index = 0;
        if (scratch_calc - 1 > 0) {
            resource_stream = (void *)(s32)*(u8 *)(resource_stream + 2);
health_iteration:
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
            if (scratch_calc) goto health_iteration;
        }
    }
    if (func_00130794() != 0) {
        *(u16 *)((u32)D_80190F82) = *(u16 *)((u32)D_801953F2);
    }
    /* Initialize slot zero with the scene's class and level inputs. */
    memset_00023780((void *)((u32)g_scenario_character_records), 0x34);
    secondary_class_id_52 = *(u8 *)((u32)D_80187CA1);
    D_80195560_copy = D_802172D0_copy_a;
    *(s8 *)((u32)D_80195571) = 1;
    if (secondary_class_id_52 == 0) {
        secondary_class_id_52 = 1;
    }
    starting_level_52 = (*(u8 *)((s8 *)((void *)((u32)D_801F1035)) + (0)));
    character_init_stats_to_level(&g_scenario_character_records[0], (*(u8 *)((u32)D_80195572) = secondary_class_id_52, *(u8 *)((u32)D_80195573) = starting_level_52));
    *(s16 *)((u32)D_8019558A) = 0;
    *(s16 *)((u32)D_8019558C) = 0;
    *(s16 *)((u32)D_8019558E) = 0;
    *(s16 *)((u32)D_80195590) = 0;
    *(s8 *)((u32)D_80195592) = 0;
    *(s8 *)((u32)D_80195593) = 0;
    if (func_00130794() != 0) {
        memset_00023780((void *)((u32)g_player_character_records), 0x38);
        secondary_class_id_56 = *(u8 *)((u32)D_80187CA1_second);
        D_80193BC0_copy = D_802172D0_copy_b;
        *(s8 *)((u32)D_80193BD1) = 1;
        if (secondary_class_id_56 == 0) {
            secondary_class_id_56 = 1;
        }
        starting_level_56 = (*(u8 *)((s8 *)((void *)((u32)D_801F1035_second)) + (0)));
        character_init_stats_to_level(&g_player_character_records[0].record, (*(u8 *)((u32)D_80193BD2) = secondary_class_id_56, *(u8 *)((u32)D_80193BD3) = starting_level_56));
    }
    enemy_unit_addr = ((u32)D_801F2700);
    memset_00023780((void *)((u32)D_801F2700), 0xF00);
    cursor0 = (s32 *)((u32)D_801F0D28);
    memset_00023780((void *)((u32)D_801F0D28), 0x50);
    index = 0x1E;
    do {
        *(s32 *)cursor0 = enemy_unit_addr;
        cursor0 += 4;
        index += 1;
        enemy_unit_addr += 0xC0;
    } while (index < 0x32);
    index = 0;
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
    if (section1 != 0) {
        priorGroup = 0;
        placementX = 0;
        template_stream = boot_command_stream_dispatch(0x021AE74C, 0, -3, 0U);
        raw_row_count = *section1;
        legion_slot_index = 0;
        group_slot_or_end = 0;
        count = (s32) raw_row_count;
        placement_y_or_enemy_count = 0;
        templates = template_stream;
        section1 += 1;
        active_row_count = raw_row_count & (0 - (func_0005c110(0x11) == 0));
        entry_cursor_or_index = (s32)section1;
        active_group_id = 0;
        index = 0;
        count = active_row_count;
        if (active_row_count != 0) {
            bounds = (f32 *)D_801F0D98;
            divisor = 256.0f;
            rowDrops = D_8019367C;
            cursor0 = (void *)(entry_cursor_or_index + 2);
first_row:
            {
                row_group_id = *(u8 *)entry_cursor_or_index;
                if (row_group_id != 0) {
                    if (active_group_id != row_group_id) {
                        placementX = ((u8 *)cursor0)[3];
                        placement_y_or_enemy_count = ((u8 *)cursor0)[4];
                        active_group_id = row_group_id;
                    }
                } else {
                    active_group_id = 0;
                }
                work_value = ((u8 *)cursor0)[1] << 8;
                templateId = ((u8 *)cursor0)[2] | work_value;
                scenarioId = *(u8 *)D_8018F481_check1;
                if ((scenarioId == 0x15) & (templateId == 0x1D6)) {
                    (*(u8 *)((s8 *)(cursor0) + (0))) |= 0x80;
                }
                scenarioId = *(u8 *)D_8018F481_check2;
                if ((scenarioId == 0x1B) & (templateId == 0x15E)) {
                    (*(u8 *)((s8 *)(cursor0) + (0))) |= 0x80;
                }
                scenarioId = *(u8 *)D_8018F481_check3;
                if ((scenarioId == 0x2A) & (templateId == 0x174)) {
                    (*(u8 *)((s8 *)(cursor0) + (0))) |= 0x80;
                }
                scenarioId = *(u8 *)D_8018F481_check4;
                if ((scenarioId == 4) & (templateId == 0x205)) {
                    (*(u8 *)((s8 *)(cursor0) + (0))) |= 0x80;
                }
                func_001957D0((const CharacterTemplate *)(templates + (templateId - 1) * 0x23),
                              *(u8 *)cursor0);
                unit_slot_id = (*(u8 *)((s8 *)(cursor0) + (0))) & 0x7F;
                (*(u8 *)((s8 *)(cursor0) + (0))) = unit_slot_id;
                (*(u8 *)(D_801971FC + ((unit_slot_id * 0x19)))) = (u8) (*(u8 *)((s8 *)(cursor0) + (9)));
                (*(s8 *)(D_80197207 + (((*(u8 *)((s8 *)(cursor0) + (0))) * 0x19)))) = (s8) ((*(u8 *)((s8 *)(cursor0) + (8))) - 1);
                map_unit_init_from_squad((*(u8 *)((s8 *)(cursor0) + (0))));
                cursor1 = (*(void **)((s8 *)((((*(u8 *)((s8 *)(cursor0) + (0))) * 4) + 0x801F0000)) + (0xCB0)));
                (*(u8 *)((s8 *)(cursor1) + (0xBA))) = (u8) (*(u8 *)((s8 *)(cursor0) + (6)));
                (*(u8 *)((s8 *)(cursor1) + (0xBB))) = (u8) (*(u8 *)((s8 *)(cursor0) + (7)));
                if (active_group_id == 0) {
                    if ((*(u8 *)((s8 *)(cursor0) + (4))) == 0) {
                        func_0012EA80_row((*(u8 *)((s8 *)(cursor0) + (3))) - 1, position);
                    } else {
                        firstMaxX = ((f32 *)bounds)[2];
                        bounds_min_x = ((f32 *)bounds)[0];
                        firstMaxX -= bounds_min_x;
                        firstMaxX *= (f32) (*(u8 *)((s8 *)(cursor0) + (3)));
                        firstMaxX /= divisor;
                        row_pos_x = bounds_min_x + firstMaxX;
                        firstMaxY = ((f32 *)bounds)[3];
                        bounds_min_y = ((f32 *)bounds)[1];
                        firstMaxY -= bounds_min_y;
                        position[0] = row_pos_x;
                        firstMaxY *= (f32) (*(u8 *)((s8 *)(cursor0) + (4)));
                        firstMaxY /= divisor;
                        row_pos_z = bounds_min_y + firstMaxY;
                        position[2] = row_pos_z;
                        if ((*(s32 *)((s8 *)(cursor1) + (0x70))) == 1) {
                            position[1] = func_000F3428(*(u8 *)((u32)D_800E7AB9), row_pos_x, row_pos_z);
                        } else {
                            position[1] = func_000F315C(*(u8 *)((u32)D_800E7AB9), row_pos_x, row_pos_z);
                        }
                    }
                } else if (placement_y_or_enemy_count == 0) {
                    func_0012EA80(placementX - 1, position);
                } else {
                    /* KMC barrier: preserve register allocation and float scheduling for group placement. */
                    do {
                        maxX = ((f32 *)bounds)[2];
                        group_min_x = ((f32 *)bounds)[0];
                        group_pos_x = group_min_x + (((maxX - group_min_x) * (f32) placementX) / divisor);
                        group_min_y = ((f32 *)bounds)[1];
                        maxY = ((f32 *)bounds)[3];
                        group_pos_z = group_min_y + (((maxY - group_min_y) * (f32) placement_y_or_enemy_count) / divisor);
                    } while (0);
                    position[1] = func_000F315C(*(u8 *)((u32)D_800E7AB9), position[0] = group_pos_x, position[2] = group_pos_z);
                }
                /* Always zero; these live inputs preserve seven unused KMC spill slots. */
                func_801CC480(cursor1, position[0], position[1], position[2],
                    (((u32)index << 1) | ((u32)cursor0 << 1) | ((u32)cursor1 << 1) |
                     ((u32)entry_cursor_or_index << 1) | ((u32)templates << 1) | ((u32)count << 1) |
                     ((u32)active_group_id << 1) | ((u32)bounds << 1)) & 1U);
                if (((u8) (*(u8 *)((s8 *)(cursor1) + (4))) < 0x1EU) || ((unit_behavior_id = (*(u8 *)((s8 *)(cursor1) + (0xBA))), ((unit_behavior_id < 4U) == 0)) && ((unit_behavior_id >= 0x14U) || ((unit_behavior_id -= 4), (*(u8 *)(D_801F0EBF + (((unit_behavior_id << 3) + unit_behavior_id) << 1))) == 2)))) {
                    (*(s32 *)((s8 *)(cursor1) + (0))) = (s32) ((*(s32 *)((s8 *)(cursor1) + (0))) & ~1);
                    inactive_squad_offset = (*(u8 *)((s8 *)(cursor0) + (0))) * 0x19;
                    (*(s8 *)(D_801971F1 + (inactive_squad_offset))) = (s8) ((*(u8 *)(D_801971F1 + (inactive_squad_offset))) & 0xFB);
                } else if (*(u8 *)entry_cursor_or_index == 0) {
                    func_00121DA8(cursor1);
                }
                unit_scale_code = (*(u8 *)((s8 *)(cursor0) + (5)));
                if (unit_scale_code >= 3U) {
                    unit_scale = ((f32) (unit_scale_code - 1) * 0.125f) - 0.25f;
                } else {
                    unit_scale = ((f32) (unit_scale_code - 1) * 0.125f) + 0.75f;
                }
                (*(f32 *)((s8 *)(cursor1) + (0x18))) = unit_scale;
                (*(f32 *)((s8 *)(cursor1) + (0x1C))) = unit_scale;
                func_00195D9C((*(u8 *)((s8 *)(cursor0) + (0))), (*(u8 *)((s8 *)(cursor0) + (0xD))), (*(u8 *)((s8 *)(cursor0) + (0xE))), (*(u8 *)((s8 *)(cursor0) + (0xF))));
                if ((u8) (*(u8 *)((s8 *)(cursor1) + (4))) >= 0x1EU) {
                    index += 1;
                    work_value = ((u8 *)cursor0)[0xC];
                    dropValue = work_value | (((u8 *)cursor0)[0xB] << 8);
                    ((s16 *)rowDrops)[((u8 *)cursor0)[0]] = dropValue;
                    if ((*(u8 *)((s8 *)(cursor0) + (0xA))) != 0) {
                        drop_entry_offset = (*(u8 *)((s8 *)(cursor0) + (0))) * 2;
                        (*(u16 *)((s8 *)(drop_entry_offset) + (((u32)rowDrops)))) = (u16) ((*(u16 *)((s8 *)(drop_entry_offset) + (((u32)rowDrops)))) | 0x8000);
                    }
                } else {
                    index += 1;
                }
                cursor0 += 0x12;
                entry_cursor_or_index += 0x12;
            }
            if (index < count) goto first_row;
        }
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
                    row_unit_slot = (*(u8 *)((s8 *)(cursor0) + (0)));
                    is_enemy_unit = row_unit_slot >= 0x1EU;
                    if (legion_group_id != priorGroup) {
                        priorGroup = (s32) legion_group_id;
                        group_slot_or_end = 0;
                        if (is_enemy_unit & 0xFF) {
                            placement_y_or_enemy_count += 1;
                        } else {
                            player_legion_count += 1;
                        }
                        work_value = 1;
                        legion_scan_offset = 0xB;
loop_105:
                        if ((*(u8 *)(D_801969B9 + (legion_scan_offset))) & 1) {
                            work_value += 1;
                            legion_scan_offset += 0xB;
                            if (work_value >= 0xA) {
                                legion_slot_index = -1;
                            } else {
                                goto loop_105;
                            }
                        } else {
                            legion_slot_index = work_value;
                        }
                        legion_scenario_id = *(u8 *)((u32)D_8018F481);
                        scratch_calc = (legion_scenario_id == 0x40) | (legion_scenario_id == 0x42);
                        if (scratch_calc != 0) {
                            legion_slot_index &= 0 - (*(u8 *)entry_cursor_or_index != 4);
                        }
                        legion_slot_twice = legion_slot_index * 2;
                        (*(u8 *)(D_801969B9 + ((((legion_slot_twice + legion_slot_index) * 4) - legion_slot_index)))) = (is_enemy_unit & 0xFF) ? 0x81 : 1;
                        legion_entry_offset = legion_slot_index * 0xB;
                        (*(s8 *)(D_801969BF + (legion_entry_offset))) = 0;
                        stream_byte_val = *(u8 *)((s8 *)cursor0 - 1);
                        (*(u8 *)(D_801969BA + (legion_entry_offset))) = (u32)cursor1;
                        (*(u8 *)(D_801969BB + (legion_entry_offset))) = (u32)cursor1;
                        (*(u8 *)(D_801969BC + (legion_entry_offset))) = (u32)cursor1;
                        (*(u8 *)(D_801969BD + (legion_entry_offset))) = (u32)cursor1;
                        (*(u8 *)(D_801969BE + (legion_entry_offset))) = (u32)cursor1;
                        (*(u8 *)(D_801969C0 + (legion_entry_offset))) = stream_byte_val;
                        *(u8 *)(legion_entry_offset + legion_members_base + group_slot_or_end) = (*(u8 *)((s8 *)(cursor0) + (0)));
                        group_slot_or_end += 1;
                        if (is_enemy_unit & 0xFF) {
                            (*(s8 *)((u8 *)g_legion_records + (legion_entry_offset))) = placement_y_or_enemy_count;
                        } else {
                            (*(s8 *)((u8 *)g_legion_records + (legion_entry_offset))) = player_legion_count;
                        }
                        leader_unit_flags = (*(s32 **)((s8 *)(((*(u8 *)((s8 *)(cursor0) + (0))) * 4)) + (((u32)bounds))));
                        *leader_unit_flags |= 0x40;
                        leader_unit_state = (*(s32 **)((s8 *)(((*(u8 *)((s8 *)(cursor0) + (0))) * 4)) + (((u32)bounds))));
                        *leader_unit_state |= 0x80;
                        leader_squad_offset = (*(u8 *)((s8 *)(cursor0) + (0))) * 0x19;
                        (*(s8 *)(D_801971F1 + (leader_squad_offset))) = (s8) ((*(u8 *)(D_801971F1 + (leader_squad_offset))) | 2);
                        if (is_enemy_unit & 0xFF) {
                            saved_legion_members_base = legion_members_base;
                            func_00121DA8((*(void **)((s8 *)(((*(u8 *)((s8 *)(cursor0) + (0))) * 4)) + (((u32)bounds)))));
                            goto block_118;
                        } else {
                            goto block_118;
                        }
                    } else {
                        *(u8 *)((legion_slot_index * 0xB) + legion_members_base + group_slot_or_end) = row_unit_slot;
                        member_unit_flags = (*(s32 **)((s8 *)(((*(u8 *)((s8 *)(cursor0) + (0))) * 4)) + (((u32)bounds))));
                        *member_unit_flags |= 0x40;
                        member_squad_offset = (*(u8 *)((s8 *)(cursor0) + (0))) * 0x19;
                        group_slot_or_end += 1;
                        (*(s8 *)(D_801971F1 + (member_squad_offset))) = (s8) ((*(u8 *)(D_801971F1 + (member_squad_offset))) & 0xFD);
                        goto block_118;
                    }
                } else {
block_118:
                    index += 1;
                }
                cursor0 += 0x12;
                entry_cursor_or_index += 0x12;
            } while (index < count);
        }
        index = 0;
        entry_cursor_or_index = (s32)g_map_unit_ptrs;
        activeValue = 0xB;
        group_row = (u8 *)g_legion_records;
        legion_stride_offset = 0;
        do {
            if ((*(u8 *)(D_801969B9 + legion_stride_offset)) & 1) {
                (*(s8 *)(D_801969C1 + (legion_stride_offset))) = stage_legion_get_movement_type(group_row);
                (*(s8 *)(D_801969C2 + (legion_stride_offset))) = (s8) (activeValue - func_0012E8EC((*(RuntimeUnit **)((s8 *)(((*(u8 *)(D_801969BA + (legion_stride_offset))) * 4)) + (((u32)entry_cursor_or_index))))));
            }
            group_row += 0xB;
            index += 1;
            legion_stride_offset += 0xB;
        } while (index < 0xA);
        boot_command_stream_resource_node_dispatch(0x021AE74C, 0, -0x11);
        if (func_00130794() != 0) {
            *(s8 *)((u32)D_80190F81) = 0x1E;
            entry_cursor_or_index = 0;
            activeValue = 0x1C;
            cursor1 = (u8 *)((u32)D_801971FD);
            squad_flag_offset = 0;
            do {
                if ((*(u8 *)(D_801971F1 + (squad_flag_offset))) & 1) {
                    item_slot_index = 0;
                    item_slot_ptr = cursor1;
loop_130:
                    item_slot_index += 1;
                    if (*item_slot_ptr == 0) {
                        *item_slot_ptr = activeValue;
                        func_00130E60(0x1C, 1);
                        cursor1 += 0x19;
                    } else {
                        item_slot_ptr += 1;
                        if (item_slot_index >= 0xA) {
                            goto block_133;
                        }
                        goto loop_130;
                    }
                } else {
block_133:
                    cursor1 += 0x19;
                }
                entry_cursor_or_index += 1;
                squad_flag_offset += 0x19;
            } while (entry_cursor_or_index < 0x1E);
            entry_cursor_or_index = 0;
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
            if ((*(u8 *)((u32)D_8018F481) == 0x41) && (*(u8 *)((u32)D_802172BC) != 0xFF)) {
                bonus_char_offset = 0;
                group_slot_or_end = (u32)D_802172BC + 1;
                bonus_class_ptr = (u8 *)((u32)D_802172BC);
                do {
                    entry_cursor_or_index = *(u8 *)group_slot_or_end;
                    bonus_class_id = *bonus_class_ptr;
                    spawn_copy_index = 0;
                    if (entry_cursor_or_index != 0) {
                        do {
                            new_character_index = 1;
                            if (*(u8 *)((u32)D_80193C09) != 0) {
                                free_char_offset = 0x38;
                                do {
                                    free_char_offset += 0x38;
                                    new_character_index += 1;
                                } while ((*(u8 *)(D_80193BD1 + (free_char_offset))) != 0);
                            }
                            new_character = &g_player_character_records[new_character_index];
                            (*(u8 *)((s8 *)(new_character) + (0x11))) = bonus_class_id;
                            (*(u8 *)((s8 *)(new_character) + (0x12))) = bonus_class_id;
                            character_init_stats_to_level(&new_character->record, (*(u8 *)((s8 *)((void *)((u32)D_801F1035)) + (0))));
                            (*(s16 *)((s8 *)(new_character) + (0x30))) = 0;
                            (*(s16 *)((s8 *)(new_character) + (0x2E))) = 0;
                            (*(s16 *)((s8 *)(new_character) + (0x2C))) = 0;
                            (*(s16 *)((s8 *)(new_character) + (0x2A))) = 0;
                            (*(s8 *)((s8 *)(new_character) + (0x32))) = 0;
                            (*(s8 *)((s8 *)(new_character) + (0x33))) = 0;
                            character_assign_name(0, new_character_index & 0xFF);
                            (*(s8 *)((s8 *)(new_character) + (0x34))) = new_character_index;
                            (*(s8 *)((s8 *)(new_character) + (0x37))) = 0;
                            (*(s8 *)((s8 *)(new_character) + (0x36))) = 0;
                            (*(s8 *)((s8 *)(new_character) + (0x35))) = 0;
                            spawn_copy_index += 1;
                            inventory_add_and_equip_equipment((*(u16 *)((u8 *)0x80187C42 + (((*(u8 *)((s8 *)(new_character) + (0x11))) * 0x48)))));
                            inventory_add_and_equip_equipment((*(u16 *)((u8 *)0x80187C44 + (((*(u8 *)((s8 *)(new_character) + (0x11))) * 0x48)))));
                            inventory_add_and_equip_equipment((*(u16 *)((u8 *)0x80187C46 + (((*(u8 *)((s8 *)(new_character) + (0x11))) * 0x48)))));
                            inventory_add_and_equip_equipment((*(u16 *)((u8 *)0x80187C48 + (((*(u8 *)((s8 *)(new_character) + (0x11))) * 0x48)))));
                        } while (spawn_copy_index < (s32) entry_cursor_or_index);
                    }
                    bonus_char_offset += 2;
                    group_slot_or_end += 2;
                    bonus_class_ptr += 2;
                } while ((*(u8 *)(D_802172BC + (bonus_char_offset))) != 0xFF);
            }
            if ((u32) (*(u8 *)((u32)D_8018F481) - 0x3F) < 2U) {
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
    func_00128E80();
}
