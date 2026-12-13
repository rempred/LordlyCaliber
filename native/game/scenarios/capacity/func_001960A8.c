#include "game/map_unit.h"
#ifdef LC_ENEMY_CAPACITY
#include "enemy-capacity.h"
#define ENEMY_ROWS LC_ENEMY_SAVE_SOURCES
#else
#define ENEMY_ROWS 20
#endif
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/ovl03_terrain_height.h"
#include "game/stage_map_site.h"
#include "game/unit_record_lookup.h"

#include "game/boot_command_stream.h"
#include "game/character_record.h"
#include "game/character_template.h"
#include "game/record_name_selection.h"

extern unsigned char D_800E7AB9[];
extern unsigned char D_800E7AC6[];
extern unsigned char D_8018A9F2[];
extern unsigned char D_8018F481[];
extern u16 lc_stage_drops[];
extern u8 *lc_stage_resources[];
extern u16 lc_stage_resource_keys[];
extern u16 lc_stage_clock_hour;
extern float lc_stage_bounds[4];
extern unsigned char D_801936AC[];
extern unsigned char g_item_inventory[];
extern unsigned char g_stage_clock_minute[];
extern unsigned char D_80196A2F[];
extern unsigned char D_80196AA4[];
extern unsigned char g_equipment_inventory[];
extern unsigned char g_character_roster_order[];
extern unsigned char D_801E7E16[];

extern unsigned char D_801F0E0C[];
extern unsigned char D_801F0E0D[];
extern unsigned char D_801F0E18[];
extern unsigned char D_801F0E19[];
extern unsigned char D_801F0EBA[];
extern unsigned char D_801F0EBE[];
extern unsigned char D_801F0EBF[];
extern unsigned char D_801F0FE2[];
extern unsigned char D_801F1004[];
extern unsigned char D_801F1014[];
extern unsigned char D_801F1024[];
extern unsigned char D_801F1035[];
extern unsigned char D_801F1036[];
extern unsigned char D_801F1037[];
extern MapUnit g_map_unit_pool[];
extern unsigned char D_802172BC[];

extern const u8 lc_initial_name[17];
typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef double f64;
s32 func_0005c110(s32);
extern void func_00121DA8(MapUnit *unit);
void stage_rebuild_character_recovery_exclusions(void);
u8 stage_legion_get_movement_type(u8 *);
void map_unit_init_from_squad(s32);
s32 stage_is_id_3f_to_42(void);
extern void func_00130E60(u16, u8);
void inventory_add_and_equip_equipment(u16);
void scenario_init_squad_items_from_presets(u8, u8, u8, u8);
void func_801CC480(void *, f32, f32, f32, s32);
void memset_00023780(void *, s32);

static int map_flight(int type)
{
#ifdef LC_MOVEMENT
    return lc_movement_rule(type, 1);
#else
    return type == 1;
#endif
}

static void initialize_leader(CharacterRecord *record, u8 level)
{
    int i;
    u8 related = g_class_records[1].related_class_id;
    for (i = 0; i < sizeof(record->name); ++i) record->name[i] = lc_initial_name[i];
    record->primary_class_id = 1;
    record->secondary_class_id = related ? related : 1;
    record->level = level;
    character_init_stats_to_level(record, level);
}

static void give_class_equipment(const CharacterRecord *member)
{
    const CharacterClassRecord *cls = &g_class_records[member->primary_class_id];
    inventory_add_and_equip_equipment(cls->default_equipment_slot_0);
    inventory_add_and_equip_equipment(cls->default_equipment_slot_1);
    inventory_add_and_equip_equipment(cls->default_equipment_slot_2);
    inventory_add_and_equip_equipment(cls->default_equipment_slot_3);
}

static void supply_player_squads(void)
{
    int squad, slot;
    g_player_soldier_pool.reserve_count = 30;
    for (squad = 0; squad < SQUAD_RECORD_COUNT; ++squad) {
        SquadRecord *row = &g_squad_records[squad];
        if (!(row->flags & 1)) continue;
        for (slot = 0; slot < sizeof(row->items); ++slot) {
            if (row->items[slot]) continue;
            row->items[slot] = 28;
            func_00130E60(28, 1);
            break;
        }
    }
    for (squad = 0; squad < SQUAD_RECORD_COUNT; ++squad) {
        SquadRecord *row = &g_squad_records[squad];
        if (!(row->flags & 1)) continue;
        for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; ++slot) {
            u8 id = row->members[slot];
            if (id && id < PLAYER_CHARACTER_TABLE_COUNT) {
                CharacterRecord *member = &g_player_character_records[id].record;
                give_class_equipment(member);
                inventory_add_and_equip_equipment(member->equipment_slot_0);
                inventory_add_and_equip_equipment(member->equipment_slot_1);
                inventory_add_and_equip_equipment(member->equipment_slot_2);
                inventory_add_and_equip_equipment(member->equipment_slot_3);
            }
        }
    }
}

/* Each 18-byte placement begins with group, formation and squad number. */
typedef struct StagePlacement {
    u8 group, formation, squad;
    u8 template_high, template_low, x, z, scale, node, action;
    u8 tactic, preset, rare_drop, drop_high, drop_low, items[3];
} StagePlacement;

static void build_legions(const StagePlacement *rows, int count, u8 scenario)
{
    int index, slot = -1, next = 0, group = 0, players = 0, enemies = 9;
    for (index = 0; index < count; ++index, ++rows) {
        u8 squad = rows->squad;
        int enemy = squad >= SQUAD_RECORD_COUNT;
        LegionRecord *legion;
        if (!rows->group) continue;
        if (group != rows->group) {
            int i;
            group = rows->group;
            for (slot = 1; slot < 10 && (g_legion_records[slot].flags & 1); ++slot) {}
            if ((scenario == 0x40 || scenario == 0x42) && group == 4) slot = 0;
            if (slot >= 10) continue;
            legion = &g_legion_records[slot];
            legion->number = enemy ? ++enemies : ++players;
            legion->flags = enemy ? 0x81 : 1;
            legion->field_07 = 0;
            legion->formation = rows->formation;
            for (i = 0; i < SQUAD_MEMBER_SLOT_COUNT; ++i) legion->squads[i] = 0xff;
            legion->squads[0] = squad;
            next = 1;
            g_map_unit_ptrs[squad]->flags |= MAP_UNIT_FLAG_LEGION_FOLLOWER | MAP_UNIT_FLAG_LEGION_ANCHOR;
            g_squad_records[squad].flags |= 2;
            if (enemy) func_00121DA8(g_map_unit_ptrs[squad]);
        } else if (slot < 10 && next < SQUAD_MEMBER_SLOT_COUNT) {
            g_legion_records[slot].squads[next++] = squad;
            g_map_unit_ptrs[squad]->flags |= MAP_UNIT_FLAG_LEGION_FOLLOWER;
            g_squad_records[squad].flags &= ~2;
        }
    }
    for (index = 0; index < 10; ++index) {
        LegionRecord *legion = &g_legion_records[index];
        if (!(legion->flags & 1)) continue;
        legion->move_type = stage_legion_get_movement_type((u8 *)legion);
        legion->field_0A = 11 - map_unit_count_legion_squads(g_map_unit_ptrs[legion->squads[0]]);
    }
}

static void load_stage_parameters(const u8 *parameters)
{
    unsigned index;
    if (parameters) {
        unsigned key = D_801E7E16[12 * D_8018F481[0]];
        const u8 *resources = boot_command_stream_dispatch(0x021AF9F8, 0, -3, key);
        unsigned count = *resources++;
        D_801F0FE2[0] = count;
        for (index = 0; index < count; ++index, resources += 6) {
            D_801F1024[index] = resources[0];
            D_801F1004[index] = resources[1];
            D_801F1014[index] = resources[2];
            lc_stage_resource_keys[index] = (resources[3] == 1 ? 0x8000 : 0) +
                                            (resources[4] << 8) + resources[5];
        }
        boot_command_stream_resource_node_dispatch(0x021AF9F8, 0, -0x11);
        D_801F1035[0] = parameters[0];
        D_801F1036[0] = parameters[1];
        D_801F1037[0] = parameters[2];
        lc_stage_clock_hour = parameters[3];
        D_80196A2F[0] = 0;
        g_stage_clock_minute[0] = parameters[4];
        D_801F0E0C[0] = parameters[5] ? parameters[5] : 0xff;
        D_801F0E0D[0] = parameters[6];
    } else {
        D_801F1035[0] = 1;
    }
    D_80196AA4[0] = D_801936AC[0] = D_801F1035[0];
}

static void load_placements(StagePlacement *rows, int count, const CharacterTemplate *templates)
{
    int index, group = 0, x = 0, z = 0;
    float position[3];
    const float *bounds = lc_stage_bounds;
    for (index = 0; index < count; ++index) {
        const StagePlacement *row = &rows[index];
        unsigned id = (row->template_high << 8) | row->template_low;
        unsigned squad = row->squad;
        unsigned scenario = D_8018F481[0];
        MapUnit *unit;
        float scale;
        if (!row->group || group != row->group) {
            x = row->x;
            z = row->z;
            group = row->group;
        }
        if ((scenario == 0x15 && id == 0x1d6) || (scenario == 0x1b && id == 0x15e) ||
            (scenario == 0x2a && id == 0x174) || (scenario == 4 && id == 0x205))
            squad |= 0x80;
        func_001957D0(&templates[id - 1], squad);
        squad &= 0x7f;
        rows[index].squad = squad;
        g_squad_records[squad].field_0C = row->preset;
        g_squad_records[squad].field_17 = row->tactic - 1;
        map_unit_init_from_squad(squad);
        unit = g_map_unit_ptrs[squad];
        unit->eset_node_id = row->node;
        unit->bytes_bb[0] = row->action;
        if (!z) {
            if (group) func_0012EA80(x - 1, position);
            else func_0012EA80_row(x - 1, position);
        } else {
            position[0] = bounds[0] + (bounds[2] - bounds[0]) * x / 256.0f;
            position[2] = bounds[1] + (bounds[3] - bounds[1]) * z / 256.0f;
            position[1] = !group && map_flight(unit->unit_kind)
                ? func_000F3428(D_800E7AB9[0], position[0], position[2])
                : func_000F315C(D_800E7AB9[0], position[0], position[2]);
        }
        func_801CC480(unit, position[0], position[1], position[2], 0);
        if (unit->squad_index < SQUAD_RECORD_COUNT || unit->eset_node_id >= 20 ||
            (unit->eset_node_id >= 4 && D_801F0EBF[(unit->eset_node_id - 4) * 18] == 2)) {
            unit->flags &= ~MAP_UNIT_FLAG_ACTIVE;
            g_squad_records[squad].flags &= ~4;
        } else if (!group) {
            func_00121DA8(unit);
        }
        scale = (row->scale - 1) * 0.125f + (row->scale >= 3 ? -0.25f : 0.75f);
        unit->angle = unit->target_angle = scale;
        scenario_init_squad_items_from_presets(squad, row->items[0], row->items[1], row->items[2]);
        if (unit->squad_index >= SQUAD_RECORD_COUNT) {
            u16 drop = (row->drop_high << 8) | row->drop_low;
            lc_stage_drops[squad - SQUAD_RECORD_COUNT] = row->rare_drop ? drop | 0x8000 : drop;
        }
    }
    build_legions(rows, count, D_8018F481[0]);
}

static u8 *stage_section(u8 *data, unsigned section)
{
    s16 offset = (s16)((data[section * 2] << 8) | data[section * 2 + 1]);
    return offset ? data + offset : 0;
}

void func_001960A8(void)
{
    u8 *data = lc_stage_resources[D_800E7AC6[0]];
    u8 *section1 = stage_section(data, 1);
    u8 *nodes = stage_section(data, 2);
    u8 *groups = stage_section(data, 3);
    int index, scenario_flag_val, scratch_calc, final_item_id;
    load_stage_parameters(stage_section(data, 0));
    D_801F0E18[0] = groups ? groups[0] : 0;
    if (groups) {
        for (index = 0; index < groups[0] * 10; ++index)
            D_801F0E19[index] = groups[index + 1];
        D_801F0EBA[0] = D_801F0EBA[1] = 0;
    }
    if (nodes)
        for (index = 0; index < nodes[0] * 18; ++index)
            D_801F0EBE[index] = nodes[index + 1];
    if (stage_is_id_3f_to_42() != 0) {
        memset_00023780(&g_player_soldier_pool, sizeof(BattleSoldierPool));
        memset_00023780(g_player_character_records, PLAYER_CHARACTER_TABLE_COUNT * sizeof(CharacterRecord56));
        memset_00023780(g_squad_records, SQUAD_RECORD_COUNT * sizeof(SquadRecord));
        memset_00023780(g_legion_records, 10 * sizeof(LegionRecord));
        memset_00023780(g_character_roster_order, 0x64);
        memset_00023780(g_army_squad_order, 0x1E);
        memset_00023780(g_army_legion_order, 0xA);
        memset_00023780(g_item_inventory, 0xA0);
        memset_00023780(g_equipment_inventory, 0x458);
        memset_00023780(&g_scenario_soldier_pool, sizeof(BattleSoldierPool));
#ifdef LC_ENEMY_CAPACITY
        lc_enemy_reset();
#else
        memset_00023780(g_scenario_character_records, 100 * sizeof(CharacterRecord));
#endif
        memset_00023780(&g_squad_records[SQUAD_RECORD_COUNT], ENEMY_ROWS * sizeof(SquadRecord));
        memset_00023780(g_map_unit_pool, SQUAD_RECORD_COUNT * sizeof(MapUnit));
        for (index = 0; index < SQUAD_RECORD_COUNT; ++index)
            g_map_unit_ptrs[index] = &g_map_unit_pool[index];
        scenario_flag_val = D_8018F481[0];
        scratch_calc = (scenario_flag_val == 0x3F) | (scenario_flag_val == 0x41);
        scenario_flag_val = 1;
        if (scratch_calc == 0) {
            scenario_flag_val = 2;
        }
        D_8018A9F2[0] = scenario_flag_val;
    }
    g_scenario_soldier_pool.max_hp = g_class_records[1].base_max_hp;
    for (index = 1; index < D_801F1035[0]; ++index)
        g_scenario_soldier_pool.max_hp += 1 + g_class_records[1].max_hp_growth;

    memset_00023780(g_scenario_character_records, sizeof(CharacterRecord));
    initialize_leader(&g_scenario_character_records[0], D_801F1035[0]);
    g_scenario_character_records[0].equipment_slot_0 = 0;
    g_scenario_character_records[0].equipment_slot_1 = 0;
    g_scenario_character_records[0].equipment_slot_2 = 0;
    g_scenario_character_records[0].equipment_slot_3 = 0;
    g_scenario_character_records[0].fatigue = 0;
    g_scenario_character_records[0].status_flags = 0;
    if (stage_is_id_3f_to_42()) {
        g_player_soldier_pool.max_hp = g_scenario_soldier_pool.max_hp;
        memset_00023780(g_player_character_records, sizeof(CharacterRecord56));
        initialize_leader(&g_player_character_records[0].record, D_801F1035[0]);
    }
    memset_00023780(&g_map_unit_pool[SQUAD_RECORD_COUNT], ENEMY_ROWS * sizeof(MapUnit));
    for (index = SQUAD_RECORD_COUNT; index < SQUAD_RECORD_COUNT + ENEMY_ROWS; ++index)
        g_map_unit_ptrs[index] = &g_map_unit_pool[index];
    for (index = 0; index < 10; ++index) {
        if ((g_legion_records[index].flags & 0x81) == 0x81)
            g_legion_records[index].flags &= ~1;
    }
    if (section1 != 0) {
        const CharacterTemplate *templates = boot_command_stream_dispatch(0x021AE74C, 0, -3, 0);
        int count = func_0005c110(0x11) ? 0 : section1[0];
        load_placements((StagePlacement *)(section1 + 1), count, templates);
        boot_command_stream_resource_node_dispatch(0x021AE74C, 0, -0x11);
        if (stage_is_id_3f_to_42() != 0) {
            supply_player_squads();
            if (D_8018F481[0] == 0x41) {
                const u8 *bonus;
                for (bonus = D_802172BC; *bonus != 0xff; bonus += 2) {
                    int copy;
                    for (copy = 0; copy < bonus[1]; ++copy) {
                        CharacterRecord56 *player;
                        for (index = 1; index < PLAYER_CHARACTER_TABLE_COUNT; ++index)
                            if (!g_player_character_records[index].record.primary_class_id) break;
                        if (index == PLAYER_CHARACTER_TABLE_COUNT) break;
                        player = &g_player_character_records[index];
                        player->record.primary_class_id = player->record.secondary_class_id = bonus[0];
                        character_init_stats_to_level(&player->record, D_801F1035[0]);
                        player->record.equipment_slot_0 = player->record.equipment_slot_1 = 0;
                        player->record.equipment_slot_2 = player->record.equipment_slot_3 = 0;
                        player->record.fatigue = player->record.status_flags = 0;
                        character_assign_name(0, index);
                        player->field_34 = index;
                        player->field_37 = player->field_36 = player->experience = 0;
                        give_class_equipment(&player->record);
                    }
                }
            }
            if ((u32) (D_8018F481[0] - 0x3F) < 2U) {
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
    stage_rebuild_character_recovery_exclusions();
}
