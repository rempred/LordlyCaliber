/*
 * Stage map fatigue, camp commands and HP recovery.
 *
 * MapUnit.half_b6 is the shared travel and rest counter. Fatigue itself
 * lives on each character. Manual commands test the whole legion when
 * flag 0x40 is set. The automatic checks use a separate maximum for each
 * squad. Indices below 30 use the player character bank. Higher indices
 * use the scenario bank. Soldier HP uses the unit's player flag instead.
 *
 * Tune manual thresholds here alongside stage_map_cmd_enter_camp and
 * stage_map_cmd_exit_camp. For automatic entry, keep the travel cap and
 * the exact test for 100 in sync. The reserve sweep has its own rates.
 */
#include "common/types.h"
#include "game/army_records.h"
#include "game/character_record.h"
#include "game/map_unit.h"
#include "game/stage_map_command_data.h"
#include "game/stage_site.h"
#include "game/unit_record_lookup.h"

extern u8 D_801969BA[][11];
extern s32 D_801EB2E0;
extern u8 D_801F0C3C[];
extern u8 D_800E7AC3;
typedef struct { u8 value; } ClockByte;
extern struct {
    ClockByte hour, minute, other_hour, other_minute;
} gStageMapClock;
extern s32 D_801F0DE0;
extern u8 D_8018F481;
extern u16 g_player_soldier_hp_table[];
extern u8 D_80191010[];
extern u16 D_8019532C[];
extern u8 D_80195480[];

extern void stage_map_clear_all_unit_paths(void);
s32 map_unit_squad_has_item(void *u, s32 a);
s32 func_00131984(void);

static void stage_unit_apply_fatigue_state(u8 *unit, s32 mode);
static s32 stage_unit_tick_rest_recovery(u8 *u);
static s32 stage_unit_tick_fatigue(void *unit);
static u8 stage_unit_increment_fatigue(u8 *u);
static u8 stage_unit_recover_fatigue_and_hp(u8 *u);

const double D_801F0510 = -6.283185307179586;

/* === Manual camp checks === */
/*
 * Return 1 if the maximum fatigue for u reaches 10. Only IDs 1 through
 * 99 with HP count. A petrified character can qualify and an empty set
 * leaves the maximum at zero. The command separately rejects tiles
 * 8, 16, 17 and 18 in the selected unit's own cell.
 */
s32 stage_unit_has_fatigue_at_least_10(u8 *u) {
    MapUnit *unit = (MapUnit *)u;
    u8 max = 0;
    s32 i;
    s32 k;
    s32 id;
    u8 *l;

    if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
        for (i = 0; i < 5; i++) {
            id = g_squad_records[unit->squad_index].members[i];
            if (id != 0) {
                if (id < 100) {
                    if (unit->squad_index < 30) {
                        if (g_player_character_records[id].record.hp != 0 &&
                            max < g_player_character_records[id].record.fatigue) {
                            max = g_player_character_records[id].record.fatigue;
                        }
                    } else {
                        if (g_scenario_character_records[id].hp != 0 &&
                            max < g_scenario_character_records[id].fatigue) {
                            max = g_scenario_character_records[id].fatigue;
                        }
                    }
                }
            }
        }
    } else {
        /*
         * D_801969BA addresses the five squad IDs at +2 in each 11 byte row.
         * Skip 0xFF holes. A unit with flag 0x40 needs a valid legion row.
         */
        l = D_801969BA[func_0012E968(unit)];
        for (k = 0; k < 5; k++) {
            if (l[k] != 0xFF) {
                for (i = 0; i < 5; i++) {
                    id = g_squad_records[l[k]].members[i];
                    if (id != 0) {
                        if (id < 100) {
                            /* Use the requesting squad's bank for the entire legion. */
                            if (unit->squad_index < 30) {
                                if (g_player_character_records[id].record.hp != 0 &&
                                    max < g_player_character_records[id].record.fatigue) {
                                    max = g_player_character_records[id].record.fatigue;
                                }
                            } else {
                                if (g_scenario_character_records[id].hp != 0 &&
                                    max < g_scenario_character_records[id].fatigue) {
                                    max = g_scenario_character_records[id].fatigue;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return !(max < 10);
}

/*
 * Return 1 when u is stopped at a site with flag 0x02. For a legion,
 * test slot zero's movement and location only. This blocks manual camp
 * entry even if the selected member is away from the leader.
 */
s32 stage_unit_is_at_liberated_site(u8 *u) {
    s32 r = 0;
    MapUnit *l;
    if (!(((MapUnit *)u)->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
        if (!(((MapUnit *)u)->flags & MAP_UNIT_FLAG_MOVING)) {
            if (((MapUnit *)u)->location != -1) {
                if (g_stage_site_records[((MapUnit *)u)->location].flags & 2) {
                    r = 1;
                }
            }
        }
    } else {
        l = g_map_unit_ptrs[D_801969BA[func_0012E968(u)][0]];
        if (!(l->flags & MAP_UNIT_FLAG_MOVING)) {
            if (l->location != -1 && (g_stage_site_records[l->location].flags & 2)) {
                r = 1;
            }
        }
    }
    return r;
}

/*
 * Allow manual exit only below 90, using the same group and HP filters
 * as entry. One living character at 90 blocks the group. With no eligible
 * members the test succeeds.
 */
s32 stage_unit_fatigue_below_90(u8 *u) {
    MapUnit *unit = (MapUnit *)u;
    u8 max = 0;
    s32 i;
    s32 k;
    s32 id;
    u8 *l;

    if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
        for (i = 0; i < 5; i++) {
            id = g_squad_records[unit->squad_index].members[i];
            if (id != 0) {
                if (id < 100) {
                    if (unit->squad_index < 30) {
                        if (g_player_character_records[id].record.hp != 0 &&
                            max < g_player_character_records[id].record.fatigue) {
                            max = g_player_character_records[id].record.fatigue;
                        }
                    } else {
                        if (g_scenario_character_records[id].hp != 0 &&
                            max < g_scenario_character_records[id].fatigue) {
                            max = g_scenario_character_records[id].fatigue;
                        }
                    }
                }
            }
        }
    } else {
        /* Slot zero participates in the maximum along with the other four slots. */
        l = D_801969BA[func_0012E968(unit)];
        for (k = 0; k < 5; k++) {
            if (l[k] != 0xFF) {
                for (i = 0; i < 5; i++) {
                    id = g_squad_records[l[k]].members[i];
                    if (id != 0) {
                        if (id < 100) {
                            if (unit->squad_index < 30) {
                                if (g_player_character_records[id].record.hp != 0 &&
                                    max < g_player_character_records[id].record.fatigue) {
                                    max = g_player_character_records[id].record.fatigue;
                                }
                            } else {
                                if (g_scenario_character_records[id].hp != 0 &&
                                    max < g_scenario_character_records[id].fatigue) {
                                    max = g_scenario_character_records[id].fatigue;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return max < 90;
}

/* === Reserve sweep and map unit updates === */
/*
 * Visit up to ten character records, then tick every wakeable unit that
 * allows dormant processing. The caller can run several updates per map
 * step, but while D_801F105A is set only the first substep calls here.
 */
void stage_update_units_fatigue_and_recovery(void) {
    s32 i;
    MapUnit *u;
    s32 r;
    /* Starting at zero, the cursor covers both banks in 20 calls. */
    for (i = D_801EB2E0; i < D_801EB2E0 + 10; i++) {
        if (i >= 200) {
            break;
        }
        /*
         * stage_rebuild_character_recovery_exclusions marks index zero,
         * missing classes, zero HP and characters assigned to squads with
         * flag 1. D_801F0C3C starts at the second bank, so negative offsets
         * reach the player marks. A zero mark permits up to 4 HP restored
         * and 4 fatigue removed, with no separate status test here.
         */
        if (D_801F0C3C[i - 100] == 0) {
            if (i < 100) {
                if (g_player_character_records[i].record.fatigue >= 4) {
                    g_player_character_records[i].record.fatigue -= 4;
                } else {
                    g_player_character_records[i].record.fatigue = 0;
                }
                if (g_player_character_records[i].record.max_hp >= g_player_character_records[i].record.hp + 4) {
                    g_player_character_records[i].record.hp += 4;
                } else {
                    g_player_character_records[i].record.hp = g_player_character_records[i].record.max_hp;
                }
            } else {
                if (g_scenario_character_records[i - 100].fatigue >= 4) {
                    g_scenario_character_records[i - 100].fatigue -= 4;
                } else {
                    g_scenario_character_records[i - 100].fatigue = 0;
                }
                if (g_scenario_character_records[i - 100].max_hp >= g_scenario_character_records[i - 100].hp + 4) {
                    g_scenario_character_records[i - 100].hp += 4;
                } else {
                    g_scenario_character_records[i - 100].hp = g_scenario_character_records[i - 100].max_hp;
                }
            }
        }
    }
    D_801EB2E0 += 10;
    if (D_801EB2E0 >= 200) {
        D_801EB2E0 = 0;
    }
    /* A unit can be wakeable without being active. Such units can rest. */
    for (i = 0; i < g_map_unit_active_count; i++) {
        u = g_map_unit_ptrs[i];
        if (u->flags & MAP_UNIT_FLAG_WAKEABLE) {
            if (!(u->flags & MAP_UNIT_FLAG_NO_DORMANT)) {
                /*
                 * A tick returns -1 when no member pass ran, even if it
                 * moved the counter. Try rest before skipping the unit.
                 */
                r = stage_unit_tick_fatigue((u8 *)u);
                if (r == -1) {
                    r = stage_unit_tick_rest_recovery((u8 *)u);
                    if (r == -1) {
                        continue;
                    }
                }
                stage_unit_apply_fatigue_state((u8 *)u, r);
            }
        }
    }
}

/* === Automatic camp transitions === */
/*
 * Mode is the highest fatigue returned by a tick, with -1 for no update.
 * Only zero and exactly 100 trigger changes. Player squads below index
 * 30 queue requests for stage_map_dispatch_pending_unit_requests.
 * Other units change camp flags here after clearing all unit paths.
 */
static void stage_unit_apply_fatigue_state(u8 *unit, s32 mode)
{
    s32 i;
    u8 *members;
    u32 flags;
    if (mode == -1)
        return;
    if (mode == 0) {
        flags = *(u32 *)unit;
        /*
         * MAP_UNIT_FLAG_CLASH_ALT (0x20000) indicates camp.
         * Automatic exit affects only this unit. Manual exit can clear the legion.
         */
        if (flags & MAP_UNIT_FLAG_CLASH_ALT) {
            if ((flags & 8) && unit[4] < 30) {
                /* MapUnit.word_78 is a separate request word. 0x4000 requests exit. */
                *(u32 *)(unit + 0x78) |= 0x4000;
            } else {
                stage_map_clear_all_unit_paths();
                *(u32 *)unit &= ~0x20000;
            }
        }
    } else if (mode == 100) {
        flags = *(u32 *)unit;
        /* MAP_UNIT_FLAG_NO_DORMANT (0x1000) or an existing camp suppresses entry. */
        if (!(flags & 0x21000)) {
            if ((flags & 8) && unit[4] < 30) {
                if (flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
                    /*
                     * First match wins. A camped member requests entry for
                     * this unit. A pending entry stops the scan without a new
                     * request. Reaching the end also queues entry below.
                     */
                    members = D_801969BA[func_0012E968(unit)];
                    for (i = 0; i < 5; ++i) {
                        s32 id = members[i];
                        if (id != 255) {
                            MapUnit *member = g_map_unit_ptrs[id];
                            if (member->flags & MAP_UNIT_FLAG_CLASH_ALT) {
                                *(u32 *)(unit + 0x78) |= 0x2000;
                                break;
                            }
                            if (member->word_78 & 0x2000)
                                break;
                        }
                    }
                    if (i != 5)
                        return;
                } else {
                    /*
                     * Only solo player squads on this path test terrain.
                     * Read the selected map at map_cell (+0x14). Tiles 8 and
                     * 15 through 19 block entry. Manual entry omits 15 and 19.
                     */
                    u8 *selector = &D_800E7AC3;
                    u8 *map = *(u8 **)((u32)selector - *selector * -4 - 0x33);
                    s32 tile = map[*(s32 *)(unit + 0x14)];
                    if ((((u16)(tile & 0xFFFF) == 8) | ((u16)tile == 15)) ||
                        (((u32)(tile - 16) < 2) | ((u16)tile == 18)) || (u16)tile == 19)
                        return;
                }
                /* 0x2000 requests camp entry without changing the unit flags yet. */
                *(u32 *)(unit + 0x78) |= 0x2000;
            } else {
                stage_map_clear_all_unit_paths();
                if (!(*(u32 *)unit & 0x40)) {
                    *(u32 *)unit |= 0x20000;
                } else {
                    s32 member_index;
                    /* LegionRecord.squads starts at +2. Camp every occupied slot. */
                    LegionRecord *group = &g_legion_records[func_0012E968(unit)];
                    for (member_index = 0; member_index < 5; ++member_index) {
                        s32 id = *((u8 *)((u32)group + (u32)member_index) + 2);
                        if (id != 255)
                            g_map_unit_ptrs[id]->flags |= 0x20000;
                    }
                }
            }
        }
    }
}

/* === Shared counter and site recovery === */
/*
 * Check rest eligibility for u and count down half_b6. Return -1 until a
 * recovery fires, then return the highest remaining character fatigue.
 * A tick can use the unit's own site or the legion leader's site.
 */
static s32 stage_unit_tick_rest_recovery(u8 *u) {
    u8 rest = 0;
    s32 best = -1;
    u8 step;
    s32 recovered;
    MapLocation *location;
    MapUnit *leader;
    s32 rest_flags;
    /* Inactive units and campers can rest regardless of motion or site. */
    if (!(((MapUnit *)u)->flags & MAP_UNIT_FLAG_ACTIVE)) {
        goto recover;
    }
    if (((MapUnit *)u)->flags & MAP_UNIT_FLAG_CLASH_ALT) {
        goto recover;
    }
    /* Squad 30 bypasses both guards, even when location is -1. */
    if (((((MapUnit *)u)->flags & MAP_UNIT_FLAG_MOVING) || ((MapUnit *)u)->location == -1) && ((MapUnit *)u)->squad_index != 30) {
    } else {
        /*
         * MapLocation.flags at +0x1C overlaps StageSiteRecord.flags.
         * A player can rest with 0x02. Either side can use 0x04 here.
         */
        location = &D_801951B0[((MapUnit *)u)->location];
        if ((((MapUnit *)u)->flags & MAP_UNIT_FLAG_PLAYER) && (location->flags & 2)) {
            goto recover;
        }
        if (location->flags & 4) {
            goto recover;
        }
        /* The stage override covers 0x27, 0x2F, 0x30, 0x33, 0x3C and 0x3D. */
        if (func_00131984() != 0) {
            goto recover;
        }
    }
    /*
     * Both units must be stationary for the fallback. Match the leader's
     * site to the member's side, with no stage override in this branch.
     */
    if ((((MapUnit *)u)->flags & (MAP_UNIT_FLAG_MOVING | MAP_UNIT_FLAG_LEGION_FOLLOWER)) == MAP_UNIT_FLAG_LEGION_FOLLOWER) {
        leader = g_map_unit_ptrs[D_801969BA[func_0012E968(u)][0]];
        if (!(leader->flags & MAP_UNIT_FLAG_MOVING) && leader->location != -1) {
            location = &D_801951B0[leader->location];
            if (((MapUnit *)u)->flags & MAP_UNIT_FLAG_PLAYER) {
                rest_flags = location->flags & 2;
            } else {
                rest_flags = location->flags & 4;
            }
            if (rest_flags != 0) {
            recover:
                rest = 1;
            }
        }
    }
    if (rest == 1) {
        /* Item 0x1B doubles just the first subtraction. Extra copies do not stack. */
        step = 3;
        if (map_unit_squad_has_item(u, 0x1B) != 0) {
            step = 6;
        }
        /*
         * Equality leaves zero. A smaller counter heals once and resets
         * to 180, discarding the shortfall. From 180 this takes 61 daytime
         * calls at step 3 or 31 at step 6.
         */
        if (((MapUnit *)u)->half_b6 >= step) {
            ((MapUnit *)u)->half_b6 -= step;
        } else {
            ((MapUnit *)u)->half_b6 = 180;
            recovered = stage_unit_recover_fatigue_and_hp(u);
            if (best < recovered) {
                best = recovered;
            }
        }
        /*
         * Hours before 6 or from 18 onward take a second step of 2.
         * A reset in the first step therefore leaves 178 at night.
         */
        if ((u32)(gStageMapClock.hour.value - 6) >= 12) {
            if (((MapUnit *)u)->half_b6 >= 2) {
                ((MapUnit *)u)->half_b6 -= 2;
            } else {
                ((MapUnit *)u)->half_b6 = 180;
                recovered = stage_unit_recover_fatigue_and_hp(u);
                if (best < recovered) {
                    best = recovered;
                }
            }
        }
    }
    return best;
}

/*
 * Advance travel for an active moving unit outside camp in map state
 * zero, excluding squad 30. Return -1 without a fatigue increment pass,
 * otherwise the largest squad maximum from the passes that ran.
 */
static s32 stage_unit_tick_fatigue(void *unit)
{
    MapUnit *record = unit;
    u32 flags = record->flags;

    u32 step;
    s32 best = -1;
    s32 value;

    if (!(flags & 1)) return -1;
    if (flags & MAP_UNIT_FLAG_CLASH_ALT) return -1;
    if (D_801F0DE0) return -1;
    if (!(flags & MAP_UNIT_FLAG_MOVING) || record->squad_index == 0x1E)
        return -1;
    /* Only kind 1 outside a legion takes 3. Item 0x1A shifts either step to 1. */
    step = 2;
    if (!(flags & MAP_UNIT_FLAG_LEGION_FOLLOWER))
        step = record->unit_kind == 1 ? 3 : 2;
    if (map_unit_squad_has_item(record, 0x1A))
        step >>= 1;
    {
        s32 previous = record->half_b6;
        record->half_b6 = step + previous;
    }
    /*
     * Travel keeps the excess. Landing on 180 takes no action.
     * For example, 178 plus 2 waits until the next addition. After a
     * clash, func_00119454 adds 90 to this counter for the first unit
     * and also for the second unless the clash descriptor has 0x40.
     */
    if (record->half_b6 > 180) {
        record->half_b6 -= 180;
        value = stage_unit_increment_fatigue((u8 *)record);
        if (best < value)
            best = value;
    }
    /* The night step is independent of the item and repeats the strict test. */
    if (gStageMapClock.hour.value < 6 || gStageMapClock.hour.value >= 18) {
        ++record->half_b6;
        if (record->half_b6 > 180) {
            record->half_b6 -= 180;
            value = stage_unit_increment_fatigue((u8 *)record);
            if (best < value)
                best = value;
        }
    }
    return best;
}

/* === Per member changes === */
/*
 * Add one fatigue below the cap for each living, nonpetrified character
 * in u's squad. Return the maximum after the pass, or zero if none qualify.
 * Travel does not require a secondary class.
 */
static u8 stage_unit_increment_fatigue(u8 *u) {
    u8 max = 0;
    s32 i;
    for (i = 0; i < 5; i++) {
        s32 id = g_squad_records[((MapUnit *)u)->squad_index].members[i];
        if (id != 0) {
            if (id < 100) {
                u8 *fatigue;
                u16 *hp;
                if (((MapUnit *)u)->squad_index < 30) {
                    if (g_player_character_records[id].record.hp != 0 &&
                        !(g_player_character_records[id].record.status_flags & CHARACTER_STATUS_PETRIFIED)) {
                        fatigue = &g_player_character_records[id].record.fatigue;
                        hp = &g_player_character_records[id].record.hp;
                        goto tire;
                    }
                } else {
                    if (g_scenario_character_records[id].hp != 0 &&
                        !(g_scenario_character_records[id].status_flags & CHARACTER_STATUS_PETRIFIED)) {
                        fatigue = &g_scenario_character_records[id].fatigue;
                        hp = &g_scenario_character_records[id].hp;
                    tire:
                        if (*hp != 0) {
                            u32 cap = 100;
                            /*
                             * Stages 0x3F and 0x40 stop gains at 50.
                             * Existing values above the cap are retained.
                             */
                            if ((u32)(D_8018F481 - 0x3F) < 2) {
                                cap = 50;
                            }
                            if (*fatigue < cap) {
                                (*fatigue)++;
                            }
                            if (max < *fatigue) {
                                max = *fatigue;
                            }
                        }
                    }
                }
            }
        }
    }
    return max;
}

/*
 * Apply one recovery to u's five slots. Return the maximum remaining
 * fatigue among eligible characters. Soldiers only change HP, so a squad
 * with only soldiers returns zero even when some are still injured.
 */
static u8 stage_unit_recover_fatigue_and_hp(u8 *u) {
    u8 max = 0;
    s32 k;
    s32 c;
    u16 *p;
    u16 *cap;
    u8 *f;
    for (k = 0; k < 5; k++) {
        c = g_squad_records[((MapUnit *)u)->squad_index].members[k];
        if (c == 0) {
            continue;
        }
        if (c >= 100) {
            u16 m;
            u16 t;
            u16 v;
            /*
             * The biased tables take member IDs directly. Entry 99 is
             * the pool's max HP, just before soldier 100. Status mask 4
             * blocks healing, but zero HP alone does not.
             */
            if (((MapUnit *)u)->flags & MAP_UNIT_FLAG_PLAYER) {
                if (D_80191010[c] & 4) {
                    continue;
                }
                p = &g_player_soldier_hp_table[c];
                cap = &g_player_soldier_hp_table[99];
            } else {
                if (D_80195480[c] & 4) {
                    continue;
                }
                p = &D_8019532C[c];
                cap = &D_8019532C[99];
            }
            /*
             * Choose the first ceiling at least as high as current HP from
             * t, 2*t and m. Rest cannot cross a ceiling. With m = 100,
             * 32 reaches 33 and stays there, while 34 can reach 66.
             */
            m = *cap;
            t = m / 3;
            v = *p;
            if (t >= v) {
                *p = v + 1;
                if (t < *p) {
                    *p = t;
                }
            } else {
                s32 t2 = t * 2;
                if (t2 >= v) {
                    *p = v + 1;
                    if (t2 < *p) {
                        *p = t2;
                    }
                } else if (m >= v) {
                    *p = v + 1;
                    if (*cap < *p) {
                        *p = *cap;
                    }
                } else {
                    /* Bring an overfull soldier back to the pool maximum. */
                    *p = m;
                }
            }
            continue;
        }
        /*
         * Character recovery also requires a nonzero secondary class.
         * For AI orders, compare kind 25 in eset_evaluate_section3_condition.
         * It requires HP at least max and zero fatigue for living, nonpetrified
         * scenario characters without testing secondary class.
         */
        if (((MapUnit *)u)->squad_index < 30) {
            if (g_player_character_records[c].record.secondary_class_id == 0 ||
                g_player_character_records[c].record.hp == 0 ||
                (g_player_character_records[c].record.status_flags & CHARACTER_STATUS_PETRIFIED)) {
                continue;
            }
            f = &g_player_character_records[c].record.fatigue;
            p = &g_player_character_records[c].record.hp;
            cap = &g_player_character_records[c].record.max_hp;
        } else {
            if (g_scenario_character_records[c].secondary_class_id == 0 ||
                g_scenario_character_records[c].hp == 0 ||
                (g_scenario_character_records[c].status_flags & CHARACTER_STATUS_PETRIFIED)) {
                continue;
            }
            f = &g_scenario_character_records[c].fatigue;
            p = &g_scenario_character_records[c].hp;
            cap = &g_scenario_character_records[c].max_hp;
        }
        if (*p == 0) {
            continue;
        }
        /* Remove up to two fatigue even at full HP. Restore at most one HP. */
        if (*f >= 2) {
            *f -= 2;
        } else {
            *f = 0;
        }
        if (max < *f) {
            max = *f;
        }
        if (*p < *cap) {
            *p += 1;
            if (*cap < *p) {
                *p = *cap;
            }
        }
    }
    return max;
}
