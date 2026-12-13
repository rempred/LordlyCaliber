#include "game/army_records.h"
#include "game/character_record.h"
#include "game/map_unit.h"
#include "day_night_config.h"

extern u16 g_stage_clock_hour;
#if LC_EXPANDED_CAPACITY
extern u8 lc_enemy_types[];
#endif
extern void clear_unit_route(MapUnit *);
extern int stage_squad_get_movement_type(SquadRecord *);
extern u8 stage_legion_get_movement_type(LegionRecord *);
extern void refresh_unit_form(MapUnit *);

static const DayNightRuleEntry *transform(CharacterRecord *member, int day, int world);
static s32 find_squad_for_member(s32 start, s32 end, s32 entry);
static LegionRecord *refresh_squad(s32 index, s32 mode, SquadRecord *source, MapUnit **out_unit);
static void stop_unit_motion(MapUnit *unit, s32 clear_ac);
static s32 should_reset_wake_unit(MapUnit *unit);

void stage_update_day_night_class_forms(s32 mode)
{
    s32 entry, index;
    s32 is_day = (mode == 1) || (mode != 0 && mode != 3 && (u32)(g_stage_clock_hour - 6) < 12);
    SquadRecord *source;
    LegionRecord *group;
    MapUnit *unit;

    for (entry = 1; entry < PLAYER_CHARACTER_TABLE_COUNT; ++entry) {
        const DayNightRuleEntry *rule = transform(&g_player_character_records[entry].record,
                                                  is_day, mode == 3);
        if (!rule)
            continue;
        index = find_squad_for_member(0, 30, entry);
        if (index < 0)
            continue;

        source = &g_squad_records[index];
        group = refresh_squad(index, mode, source, &unit);
        if (mode == 3 || !(source->flags & 4))
            continue;

        if ((rule->flags & 1) && mode != 0) {
            if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) || (unit->flags & MAP_UNIT_FLAG_LEGION_ANCHOR)) {
                stop_unit_motion(unit, 1);
            } else if (group) {
                s32 member_index;
                for (member_index = 0; member_index < 5; ++member_index) {
                    u32 source_index = group->squads[member_index];
                    if (source_index != 0xFF)
                        stop_unit_motion(g_map_unit_ptrs[source_index], 0);
                }
            }
            if (mode < 2)
                unit->word_78 |= 0x80000;
        } else if ((rule->flags & 1) && mode == 0) {
            unit->word_78 |= 0x02000000;
        }

        if (mode < 2 && (unit->flags & MAP_UNIT_FLAG_WAKEABLE)) {
            refresh_unit_form(unit);
            if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) && mode == 0 && should_reset_wake_unit(unit)) {
                clear_unit_route(unit);
                unit->bytes_90[2] = 0;
                unit->bytes_90[1] = 0;
                unit->words_7c[1] = (u32)-1;
                unit->words_7c[2] = (u32)-1;
                unit->flags &= ~0x802000U;
                unit->flags |= 0x02000000;
            }
        }
    }

    if (mode == 3)
        return;

    for (entry = 1; entry < LC_SCENARIO_CHAR_COUNT; ++entry) {
#if LC_EXPANDED_CAPACITY
        if (lc_enemy_types[entry] != 1)
            continue;
#endif
        if (!transform(&g_scenario_character_records[entry], is_day, 0))
            continue;
        index = find_squad_for_member(SQUAD_RECORD_COUNT, LC_ENEMY_SQUAD_END, entry);
        if (index < 0)
            continue;
        source = &g_squad_records[index];
        refresh_squad(index, mode, source, &unit);
        if ((source->flags & 4) && mode < 2 && (unit->flags & MAP_UNIT_FLAG_WAKEABLE))
            refresh_unit_form(unit);
    }
}

/* First matching rule wins. The world map may keep a rule's night form. */
static const DayNightRuleEntry *transform(CharacterRecord *member, int day, int world)
{
    int index;
    if (member->primary_class_id == CLASS_ID_NONE)
        return 0;
    for (index = 0; index < LC_DAY_NIGHT_COUNT; ++index) {
        const DayNightRuleEntry *rule = &lc_day_night_rules[index];
        int use_day = world ? !(rule->flags & 4) : day;
        u8 from = use_day ? rule->night_class : rule->day_class;
        u8 to = use_day ? rule->day_class : rule->night_class;
        if (member->secondary_class_id != from)
            continue;
        if ((rule->flags & 2) && member->primary_class_id == from)
            member->primary_class_id = to;
        member->secondary_class_id = to;
        return rule;
    }
    return 0;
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

    source->field_18 = stage_squad_get_movement_type(source);
    if (mode < 3)
        unit->unit_kind = source->field_18;
    for (g = 0; g < 10; ++g) {
        LegionRecord *cand = &g_legion_records[g];
        if (!cand->flags)
            continue;
        for (slot = 0; slot < 5; ++slot) {
            if (cand->squads[slot] == index) {
                group = cand;
                group->move_type = stage_legion_get_movement_type(group);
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
    clear_unit_route(unit);
    unit->word_24 = 0;
    unit->bytes_90[2] = 0;
    unit->bytes_90[1] = 0;
    unit->words_7c[1] = (u32)-1;
    unit->words_7c[2] = (u32)-1;
    if (clear_ac)
        unit->flags &= ~0x2000U;
    if (unit->flags & MAP_UNIT_FLAG_NO_DORMANT) {
        unit->flags &= ~0x1000U;
        if (clear_ac)
            unit->floats_ac[0] = 0;
        unit->floats_ac[1] = 0;
        unit->bytes_b4[0] = 0;
    }
}

static s32 should_reset_wake_unit(MapUnit *unit)
{
    u8 squad = unit->squad_index;
    u8 id = g_squad_records[squad].members[0];
    const CharacterRecord *leader;
    if (!id)
        return 1;
    if (squad < SQUAD_RECORD_COUNT) {
        if (id >= PLAYER_CHARACTER_TABLE_COUNT)
            return 1;
        leader = &g_player_character_records[id].record;
    } else {
#if LC_EXPANDED_CAPACITY
        if (lc_enemy_types[id] == 2)
#else
        if (id >= PLAYER_CHARACTER_TABLE_COUNT)
#endif
            return 1;
        leader = &g_scenario_character_records[id];
    }
    return !leader->hp || (leader->status_flags & CHARACTER_STATUS_PETRIFIED);
}
