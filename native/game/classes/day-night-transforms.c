typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed int s32;

typedef struct SquadRecord {
    u8 number;
    u8 flags;
    u8 members[5];
    u8 positions[5];
    u8 field_0C;
    u8 items[10];
    u8 field_17;
    u8 field_18;
} SquadRecord;

typedef struct LegionRecord {
    u8 number;
    u8 flags;
    u8 squads[5];
    u8 field_07;
    u8 formation;
    u8 move_type;
    u8 field_0A;
} LegionRecord;

typedef struct MapUnit {
    u32 flags;
    u8 squad_index;
    u8 pad_05[3];
    float pos[3];
    s32 map_cell;
    float angle;
    float target_angle;
    u8 field_20;
    u8 pad_21[3];
    u32 word_24;
    float waypoint_pos[3];
    float floats_34[6];
    float dest_pos[3];
    u32 words_58[3];
    s32 home_tile;
    u32 runtime_68;
    u32 word_6c;
    s32 unit_kind;
    s32 location;
    u32 word_78;
    u32 words_7c[5];
    u8 bytes_90[3];
    u8 pad_93;
    float float_94;
    u8 byte_98;
    u8 pad_99[3];
    float float_9c;
    u32 runtime_a0[3];
    float floats_ac[2];
    u8 bytes_b4[2];
    u16 half_b6;
    u8 bytes_b8[2];
    u8 eset_node_id;
    u8 bytes_bb[5];
} MapUnit;

typedef char SquadRecord_size[(sizeof(SquadRecord) == 0x19) ? 1 : -1];
typedef char LegionRecord_size[(sizeof(LegionRecord) == 0x0B) ? 1 : -1];
typedef char MapUnit_size[(sizeof(MapUnit) == 0xC0) ? 1 : -1];

#include "day_night_config.h"

#define FIELD(p, type, offset) (*(type *)((u32)(p) + (offset)))

extern u16 g_stage_clock_hour;
extern u8 g_player_character_records[], g_scenario_character_records[];
extern SquadRecord g_squad_records[];
extern LegionRecord g_legion_records[];
extern MapUnit *g_map_unit_ptrs[];
extern u8 D_801971F2[];
extern u8 D_80193BD8[], D_80195578[];
#if LC_EXPANDED_CAPACITY
extern u8 lc_enemy_types[];
#endif
extern void func_0010746C(MapUnit *);
extern int func_00129068(u8 *);
extern u8 func_001291B4(u8 *);
extern void func_801F6C48(MapUnit *);

static s32 find_squad_for_member(s32 start, s32 end, s32 entry);
static LegionRecord *refresh_squad(s32 index, s32 mode, SquadRecord *source, MapUnit **out_unit);
static void stop_unit_motion(MapUnit *unit, s32 clear_ac);
static s32 should_reset_wake_unit(MapUnit *unit);

void func_0012FE58(s32 mode)
{
    s32 entry, rule_idx, index;
    s32 is_day = (mode == 1) || (mode != 0 && mode != 3 && (u32)(g_stage_clock_hour - 6) < 12);
    SquadRecord *source;
    LegionRecord *group;
    MapUnit *unit;

    for (entry = 1; entry < 100; ++entry) {
        u8 *character_bytes = g_player_character_records + entry * 56;
        if (!character_bytes[0x11])
            continue;
        for (rule_idx = 0; rule_idx < LC_DAY_NIGHT_COUNT; ++rule_idx) {
            const DayNightRuleEntry *r = &lc_day_night_rules[rule_idx];
            u8 old_cls, new_cls;
            s32 is_sleep_rule = (r->flags & 1) != 0;

            if (mode == 3) {
                old_cls = (r->flags & 4) ? r->day_class : r->night_class;
                new_cls = (r->flags & 4) ? r->night_class : r->day_class;
            } else {
                old_cls = is_day ? r->night_class : r->day_class;
                new_cls = is_day ? r->day_class : r->night_class;
            }
            if (character_bytes[0x12] != old_cls)
                continue;
            if ((r->flags & 2) && character_bytes[0x11] == old_cls)
                character_bytes[0x11] = new_cls;
            character_bytes[0x12] = new_cls;

            index = find_squad_for_member(0, 30, entry);
            if (index < 0)
                break;

            source = &g_squad_records[index];
            group = refresh_squad(index, mode, source, &unit);
            if (mode == 3 || !(source->flags & 4))
                break;

            if (is_sleep_rule && mode != 0) {
                if (!(unit->flags & 0x40) || (unit->flags & 0x80)) {
                    stop_unit_motion(unit, 1);
                } else if (group) {
                    s32 member_index;
                    for (member_index = 0; member_index < 5; ++member_index) {
                        u32 source_index = FIELD(group, u8, member_index + 2);
                        if (source_index != 0xFF)
                            stop_unit_motion(g_map_unit_ptrs[source_index], 0);
                    }
                }
                if (mode < 2)
                    unit->word_78 |= 0x80000;
            } else if (is_sleep_rule && mode == 0) {
                unit->word_78 |= 0x02000000;
            }

            if (mode < 2 && (unit->flags & 0x10)) {
                func_801F6C48(unit);
                if (!(unit->flags & 0x40) && mode == 0 && should_reset_wake_unit(unit)) {
                    func_0010746C(unit);
                    unit->bytes_90[2] = 0;
                    unit->bytes_90[1] = 0;
                    unit->words_7c[1] = (u32)-1;
                    unit->words_7c[2] = (u32)-1;
                    unit->flags &= ~0x802000U;
                    unit->flags |= 0x02000000;
                }
            }
            break;
        }
    }

    if (mode == 3)
        return;

    for (entry = 1; entry < LC_SCENARIO_CHAR_COUNT; ++entry) {
        u8 *enemy_bytes = g_scenario_character_records + entry * 52;
#if LC_EXPANDED_CAPACITY
        if (lc_enemy_types[entry] != 1)
            continue;
#endif
        if (!enemy_bytes[0x11])
            continue;
        for (rule_idx = 0; rule_idx < LC_DAY_NIGHT_COUNT; ++rule_idx) {
            const DayNightRuleEntry *r = &lc_day_night_rules[rule_idx];
            u8 old_cls = is_day ? r->night_class : r->day_class;
            u8 new_cls = is_day ? r->day_class : r->night_class;
            if (enemy_bytes[0x12] != old_cls)
                continue;
            if ((r->flags & 2) && enemy_bytes[0x11] == old_cls)
                enemy_bytes[0x11] = new_cls;
            enemy_bytes[0x12] = new_cls;

            index = find_squad_for_member(30, LC_ENEMY_SQUAD_END, entry);
            if (index < 0)
                break;

            source = &g_squad_records[index];
            refresh_squad(index, mode, source, &unit);
            if ((source->flags & 4) && mode < 2 && (unit->flags & 0x10))
                func_801F6C48(unit);
            break;
        }
    }
}

static s32 find_squad_for_member(s32 start, s32 end, s32 entry)
{
    s32 index, slot;
    for (index = start; index < end; ++index) {
        SquadRecord *s = &g_squad_records[index];
        if (!s->flags)
            continue;
        for (slot = 0; slot < 5; ++slot) {
            if (s->members[slot] == entry)
                return index;
        }
    }
    return -1;
}

static LegionRecord *refresh_squad(s32 index, s32 mode, SquadRecord *source, MapUnit **out_unit)
{
    s32 g, slot;
    LegionRecord *group = 0;
    MapUnit *unit = g_map_unit_ptrs[index];

    source->field_18 = func_00129068((u8 *)source);
    if (mode < 3)
        unit->unit_kind = source->field_18;
    for (g = 0; g < 10; ++g) {
        LegionRecord *cand = &g_legion_records[g];
        if (!cand->flags)
            continue;
        for (slot = 0; slot < 5; ++slot) {
            if (cand->squads[slot] == index) {
                group = cand;
                group->move_type = func_001291B4((u8 *)group);
                *out_unit = unit;
                return group;
            }
        }
    }
    *out_unit = unit;
    return 0;
}

static void stop_unit_motion(MapUnit *unit, s32 clear_ac)
{
    func_0010746C(unit);
    unit->word_24 = 0;
    unit->bytes_90[2] = 0;
    unit->bytes_90[1] = 0;
    unit->words_7c[1] = (u32)-1;
    unit->words_7c[2] = (u32)-1;
    if (clear_ac)
        unit->flags &= ~0x2000U;
    if (unit->flags & 0x1000) {
        unit->flags &= ~0x1000U;
        if (clear_ac)
            FIELD(unit, u32, 0xAC) = 0;
        FIELD(unit, u32, 0xB0) = 0;
        unit->bytes_b4[0] = 0;
    }
}

static s32 should_reset_wake_unit(MapUnit *unit)
{
    u32 source_index = unit->squad_index;
    s32 value = D_801971F2[source_index * 25];
    u8 *rec;
    if (value == 0)
        return 1;
    if (source_index < 30) {
        if (value >= 100)
            return 1;
        rec = D_80193BD8 + value * 56;
    } else {
#if LC_EXPANDED_CAPACITY
        if (lc_enemy_types[value] == 2)
            return 1;
#else
        if (value >= 100)
            return 1;
#endif
        rec = D_80195578 + value * 52;
    }
    return (FIELD(rec, u16, 0) == 0) || ((FIELD(rec, u8, 0x1B) & 4) != 0);
}
