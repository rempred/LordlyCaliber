/* Authored from US Rev 0 ROM 00133700/00133944. Original eligibility, cycle
 * thresholds, item bonuses and native recovery/gain services are retained.
 * Per-type rates replace the hard-coded Sky/ground and rest increments. */
#include "game/army_records.h"
#include "game/map_unit.h"
#include "game/stage_site.h"
extern int lc_movement_rule(unsigned int, unsigned int);
extern u8 lc_cycle_hour[];
extern int lc_cycle_pause;
extern u16 lc_cycle_fatigue_period, lc_cycle_rest_period;
extern int lc_cycle_has_item(void *, int), lc_cycle_town_rest(void *), lc_cycle_group(void *);
extern int lc_cycle_gain(void *), lc_cycle_recover(void *);

static int rest_allowed(MapUnit *unit) {
    u32 flags = unit->flags;
    int town = unit->location;
    if (!(flags & MAP_UNIT_FLAG_ACTIVE) || (flags & MAP_UNIT_FLAG_CLASH_ALT))
        return 1;
    if ((!(flags & MAP_UNIT_FLAG_MOVING) && town != -1) || unit->squad_index == 30) {
        StageSiteRecord *site = &g_stage_site_records[town];
        u8 sf = site->field_06[23];
        if (((flags & MAP_UNIT_FLAG_PLAYER) && (sf & 2)) || (sf & 4) || lc_cycle_town_rest(site))
            return 1;
    }
    if ((flags & (MAP_UNIT_FLAG_MOVING | MAP_UNIT_FLAG_LEGION_FOLLOWER)) ==
        MAP_UNIT_FLAG_LEGION_FOLLOWER) {
        int group = lc_cycle_group(unit);
        MapUnit *leader = g_map_unit_ptrs[g_legion_records[group].squads[0]];
        if (!(leader->flags & MAP_UNIT_FLAG_MOVING)) {
            int site = leader->location;
            if (site == -1)
                return 1;
            return (g_stage_site_records[site].field_06[23] &
                    ((flags & MAP_UNIT_FLAG_PLAYER) ? 2 : 4)) != 0;
        }
    }
    return 0;
}
static int night(void) {
    return (unsigned int)(*lc_cycle_hour - 6) >= 12;
}
static int gain_step(MapUnit *unit, int amount, int period, int result) {
    u16 value = (u16)(unit->half_b6 + amount);
    unit->half_b6 = value;
    if (value > period) {
        int got;
        unit->half_b6 = (u16)(value - period);
        got = (u8)lc_cycle_gain(unit);
        if (got > result)
            result = got;
    }
    return result;
}
static int recover_step(MapUnit *unit, int amount, int period, int result) {
    u16 value = unit->half_b6;
    if (value < amount) {
        int got;
        unit->half_b6 = (u16)period;
        got = (u8)lc_cycle_recover(unit);
        if (got > result)
            result = got;
    } else
        unit->half_b6 = (u16)(value - amount);
    return result;
}
int func_00133944(MapUnit *unit) {
    u32 flags = unit->flags;
    int type, step, result = -1, period;
    if (!(flags & MAP_UNIT_FLAG_ACTIVE) || (flags & MAP_UNIT_FLAG_CLASH_ALT) || lc_cycle_pause ||
        !(flags & MAP_UNIT_FLAG_MOVING) || unit->squad_index == 30)
        return -1;
    type = unit->unit_kind;
    step = lc_movement_rule(type, (flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) ? 7 : 6);
    if (lc_cycle_has_item(unit, 26))
        step >>= 1;
    /* These retained immediate operands carry Tools' global cycle settings. */
    period = lc_cycle_fatigue_period - 1;
    result = gain_step(unit, step, period, result);
    if (night())
        result = gain_step(unit, lc_movement_rule(type, 8), period, result);
    return result;
}
int func_00133700(MapUnit *unit) {
    int type, step, result = -1, period;
    if (!rest_allowed(unit))
        return -1;
    type = unit->unit_kind;
    step = lc_movement_rule(type, 9);
    if (lc_cycle_has_item(unit, 27))
        step *= 2;
    period = lc_cycle_rest_period;
    result = recover_step(unit, step, period, result);
    if (night())
        result = recover_step(unit, lc_movement_rule(type, 10), period, result);
    return result;
}
