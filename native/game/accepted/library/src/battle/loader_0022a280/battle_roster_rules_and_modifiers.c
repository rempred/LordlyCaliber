/*
 * Battle roster rules used during turn resolution and postbattle rewards.
 *
 * The 20 slots in g_battle_scene_context hold BattleRosterRecord values. These
 * routines update alignment and class state, count support from the two soldier
 * pools, select targets and supply percentage modifiers to the power calculations.
 * The signed tables below drive alignment, terrain, row and element adjustments.
 *
 * Tune the step limit of 5 in battle_compute_alignment_delta separately from the
 * seven group rules in D_801F6A04. Change row order in
 * battle_collect_column_target_candidates and scoring in
 * battle_select_candidate_by_targeting_mode or
 * battle_select_highest_threat_candidate. For class bonuses, follow the fallthroughs
 * in battle_compute_leader_class_bonus. The fatigue thresholds 70, 80 and 90 also
 * occur in the power and hit chance routines.
 */

#include "game/battle_roster_side_one.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/battle_roster_types.h"
#include "game/battle_scene.h"
#include "game/character_display_records.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/equipment_data.h"

typedef float f32;

/* === Roster views and rule tables === */

typedef struct BattleObj {
    u8 unk00[0x18];
    s32 unk18;
    u8 unk1C[0x28];
    s32 unk44;
} BattleObj;

/*
 * This view places the secondary class at +0x4C, the formation row at +0x58 and the
 * action word at +0x7C.
 */
typedef struct BattleUnit {
    struct BattleObj *obj;
    u8 unk04[0x1C];
    u16 hp;
    u16 maxHp;
    u16 str;
    u16 vit;
    u8 unk28[6];
    u16 dex;
    u8 unk30;
    u8 unk31[2];
    u8 unk33;
    u8 unk34[2];
    u16 items[4];
    u8 unk3E;
    u8 unk3F;
    u32 flags;
    u8 unk44[4];
    s32 unk48;
    s32 cls;
    s32 unk50;
    s32 lane;
    s32 unk58;
    u8 unk5C[0xC];
    s32 target;
    s32 actsUsed;
    s32 actsMax;
    u8 unk74[4];
    u8 actionKind;
    u8 unk79[3];
    s32 attack;
    s32 unk80;
    u8 unk84[0x10];
    s32 unk94;
    u8 unk98[0x60];
} AttackUnit;

/*
 * At D_801976D9, mode overlaps the clash terrain byte and flags overlaps side zero's
 * flags four bytes later. D_801976E9 holds side one's flags.
 */
typedef struct {
    unsigned char mode;
    unsigned char unk1[3];
    unsigned char flags;
} BattleMode;

/*
 * Signed pairs in D_801F69D0 and D_801F69E8 replace alignment and level differences.
 * D_801F6A00 adds a tactic term. D_801F6A04 supplies the separate group adjustment.
 */
extern s8 D_801F69D0[11][2];
extern s8 D_801F69E8[11][2];
extern s8 D_801F6A00[];
extern s8 D_801F6A04[7][2];
extern const double D_801F6CD0;
extern signed char g_battle_element_affinity_table[][5];
extern const double D_801F6D10;
extern const double D_801F6D18;
extern s8 g_battle_attack_row_modifiers[][3];
extern BattleMode D_801976D9;
extern unsigned char D_801976E9;
extern signed char D_801F6A44[][7];
extern s8 g_battle_terrain_movement_modifiers[7][27];
extern const double D_801F6D90;
extern const double D_801F6D98;
extern const double D_801F6DD8;
extern const double D_801F6DE0;
extern u8 D_801976DD;

s32 battle_get_clash_flag_08(void);
s32 battle_get_session_flags(void);
void *battle_roster_lookup_actor(unsigned int actor_index);
u16 battle_actor_find_weapon(void *u);
u8 *battle_get_active_side_legion_desc(int side);
int battle_count_soldiers_from_hp(int hp, int max_hp);
s32 rand(void);
void *battle_roster_find_actor_at_position(unsigned int lane, s32 row);
s32 battle_compute_physical_attack_power(BattleRosterRecord *a, BattleRosterRecord *b);
s32 battle_compute_dexterity_attack_power(BattleRosterRecord *a, BattleRosterRecord *b);
s32 battle_compute_magic_attack_power(BattleRosterRecord *a, BattleRosterRecord *b);
int battle_roster_find_actor_index(void *actor);
s32 battle_roster_xor_side_zero_checks(u8 a, u8 b);
u8 battle_formation_row_to_rank(s32 a);
int battle_actor_has_flag_10(void *record);
s32 func_002015C8(s32 a, s32 new_secondary_class_id, s32 c, s32 d);
void battle_actor_prepare_class_poses(u8 *actor_record, s32 new_secondary_class_id);
s32 battle_evaluate_playback_length(void *resource, s32 command, s32 *out);
void battle_command_insert_2_payload_words(s32, s32, void *, s32, s32);
void battle_command_insert_1_payload_word(s32, s32, void *, s32);
s32 battle_formation_row_to_world_x(s32 center_position);
f32 vec3_distance(f32 *center_position, f32 *actor_position);
s32 battle_actor_secondary_class_is_56_to_68_or_164(BattleUnit *actor);
s32 equipment_get_inflict_flags(s32 id);
u8 equipment_get_protect_flags(s32 id);

/* === Alignment changes === */

/*
 * Return the alignment change for a after defeating b. The caller adds this delta to
 * a. Missing records, clash flag 0x08, nonzero session flags and a side zero squad
 * index of 30 or more all give zero.
 *
 * Combine the two mapped differences with the tactic adjustment, limit the step to -5
 * through 5, then limit the resulting alignment to 0 through 100. Neither record is
 * changed here.
 */
s32 battle_compute_alignment_delta(BattleRosterRecord *a, BattleRosterRecord *b)
{
    s32 da;
    s32 dl;
    u32 i;
    u32 j;
    s32 v;
    if ((a == 0) | (b == 0)) {
        return 0;
    }
    /*
     * Exclude a on side one, a with primary class 0x51 through 0x53 and either actor
     * with secondary class 1.
     */
    if (battle_get_clash_flag_08() != 0 || battle_get_session_flags() != 0 || (u32)(a->primary_class_id.word - 0x51) < 3 || battle_actor_is_side_one(a) != 0 ||
        battle_actor_secondary_class_is_one(a) != 0 || battle_actor_secondary_class_is_one(b) != 0) {
        return 0;
    }
    if (g_battle_side0_source.squad_index >= 30) {
        return 0;
    }
    /*
     * Take the first threshold at or below the alignment difference. Without a match
     * the original difference survives.
     */
    da = a->alignment - b->alignment;
    for (i = 0; i < 11; i++) {
        if (da >= D_801F69D0[i][0]) {
            da = D_801F69D0[i][1];
            break;
        }
    }
    /*
     * The level comparison runs the other way. Take the first threshold at or above
     * the level difference, again retaining an unmatched difference.
     */
    dl = a->level - b->level;
    for (j = 0; j < 11; j++) {
        if (dl <= D_801F69E8[j][0]) {
            dl = D_801F69E8[j][1];
            break;
        }
    }
    /*
     * The signed word at scene +0x1C0 also selects the side zero tactic. It indexes
     * the signed bonus directly.
     */
    da += dl + D_801F6A00[*(s32 *)&g_battle_scene_context->field_01B4[0xC]];
    if (da > 5) {
        da = 5;
    }
    if (da < -5) {
        da = -5;
    }
    /* Near either endpoint the returned change can be smaller than the step. */
    v = a->alignment + da;
    if (v < 0) {
        v = 0;
    }
    if (v > 100) {
        v = 100;
    }
    return v - a->alignment;
}

/*
 * Adjust side zero alignments in place during rewards. Require clear clash flag 0x08,
 * zero session flags and a squad index below 30. Average occupied slots on that side
 * except secondary class 1. With no qualifying slots, leave the roster alone.
 */
void battle_adjust_side_zero_alignments(void)
{
    BattleRosterRecord *u;
    s32 n;
    s32 sum;
    s32 i;
    u32 k;
    s32 v;
    s32 d;
    if (battle_get_clash_flag_08() == 0 && battle_get_session_flags() == 0) {
        n = 0;
        if (g_battle_side0_source.squad_index < 30) {
            sum = 0;
            /* Actors with flags 0 or 1 still contribute to this first pass. */
            for (i = 0; i < 20; i++) {
                u = battle_roster_lookup_actor(i);
                if (u != 0 && battle_actor_is_side_one(u) == 0 && battle_actor_secondary_class_is_one(u) == 0) {
                    n++;
                    sum += u->alignment;
                }
            }
            if (n != 0) {
                /* Keep this integer mean fixed for the entire update pass. */
                sum /= n;
                for (i = 0; i < 20; i++) {
                    u = battle_roster_lookup_actor(i);
                    /*
                     * Only slots with both flags 0 and 1 clear can receive an
                     * adjustment.
                     */
                    if (battle_actor_is_absent_or_has_flag_0(u) == 0 && battle_actor_is_side_one(u) == 0 && battle_actor_secondary_class_is_one(u) == 0 &&
                        battle_actor_has_flag_1(u) == 0) {
                        d = sum - u->alignment;
                        /*
                         * Apply the first signed pair whose threshold is at most mean
                         * minus alignment. Clamp the sum to 0 through 100. No match
                         * leaves the old value.
                         */
                        for (k = 0; k < 7; k++) {
                            if (d >= D_801F6A04[k][0]) {
                                v = D_801F6A04[k][1] + u->alignment;
                                if (v < 0) {
                                    v = 0;
                                }
                                if (v > 100) {
                                    v = 100;
                                }
                                u->alignment = v;
                                break;
                            }
                        }
                    }
                }
            }
        }
    }
}

/* === Equipment element selection === */

/*
 * Return the element byte for record's first spellbook, or the first weapon if no
 * spellbook was found. With neither item or a selected element of 8, use the actor's
 * own element. An element of 8 on a spellbook bypasses the weapon search.
 */
int battle_actor_resolve_equipment_element(void *record)
{
    BattleRosterRecord *u = record;
    s32 r;
    s32 k;
    /* equipment_find_spellbook searches all four slots in order for category 23. */
    r = (u16)equipment_find_spellbook(u->equipment_slot_0, u->equipment_slot_1, u->equipment_slot_2, u->equipment_slot_3);
    if (r == 0) {
        r = battle_actor_find_weapon(u);
        if (r == 0) {
            goto none;
        }
    }
    k = equipment_get_element((u16)r);
    if ((u8)k == 8) {
    none:
        k = u->element;
    }
    return (u8)k;
}

/* === Legion support === */

/*
 * Count support from the first squad of the active legion. Use the player pool for
 * side zero and the scenario pool otherwise. Return zero when there is no qualifying
 * legion or soldier. Five slots contribute at most three soldiers each, for a maximum
 * of 15. The attack multiplier is applied separately in
 * battle_schedule_legion_support_attack.
 */
int battle_count_legion_support_soldiers(int side)
{
    BattleSideSource *source;
    BattleSoldierPool *pool;
    LegionRecord *support;
    u8 *member;
    u8 *end;
    int total;

    if (side == 0) {
        source = &g_battle_side0_source;
        pool = &g_player_soldier_pool;
    } else {
        source = &g_battle_side1_source;
        pool = &g_scenario_soldier_pool;
    }

    /*
     * The active legion lookup requires side flag 0x01. Exclude the acting squad and
     * require an absolute distance strictly below D_801F6CD0.
     */
    support = (LegionRecord *)battle_get_active_side_legion_desc(side);
    if (support && support->squads[0] != source->squad_index &&
        __builtin_fabs((double)source->distance) < D_801F6CD0) {
        total = 0;
        member = D_801971F2[support->squads[0]].members;
        end = member + 5;
        do {
            int index = *member;
            /* Zero is an empty slot. Soldier IDs begin at 100. */
            if (index == 0) {
                continue;
            }
            if (index < 100) {
                continue;
            }
            /*
             * IDs 100 through 219 map to the 120 pool entries. This loop assumes the
             * upper bound. Skip zero HP and status bit 0x04.
             */
            index -= 100;
            if (pool->hp[index] && !(pool->status_flags[index] & 4)) {
                /*
                 * Count chunks of max_hp / 3, rounding up to a maximum of three.
                 * Positive HP requires a nonzero chunk size.
                 */
                total += battle_count_soldiers_from_hp(pool->hp[index], pool->max_hp);
            }
        } while (++member < end);
        return total;
    }
    return 0;
}

/*
 * Return the side with the only active legion record. With both present, side one
 * wins only if its first member has higher INT. Ties go to side zero. This assumes at
 * least one active record.
 */
s32 battle_choose_legion_support_first_side(void)
{
    u8 *first_source = battle_get_active_side_legion_desc(0);
    u8 *second_source = battle_get_active_side_legion_desc(1);
    if (first_source != 0 && second_source == 0) {
        return 0;
    }
    if (first_source == 0 && second_source != 0) {
        return 1;
    }
    /*
     * Byte 2 is the first squad ID. Compare that squad's member 0 on each side,
     * independently of the support counts.
     */
    return g_player_character_records[g_squad_records[first_source[2]].members[0]].record.intelligence <
           g_scenario_character_records[g_squad_records[second_source[2]].members[0]].intelligence;
}

/* === Column search and target scoring === */

/*
 * Write up to three actor pointers to out and return their count. For each row, try
 * lane before its neighbors. Keep only the first eligible actor per column, excluding
 * absent slots and flags 0 and 12. The starting row determines the search direction.
 * No explicit side check runs here.
 */
s32 battle_collect_column_target_candidates(BattleRosterRecord **out, s32 start, s32 lane)
{
    BattleRosterRecord **p;
    BattleRosterRecord *c;
    BattleRosterRecord *r;
    BattleRosterRecord *l;
    s32 n;
    s32 row;
    s32 far;
    n = 0;
    l = 0;
    r = 0;
    c = 0;
    row = start;
    p = out;
    for (;;) {
        /*
         * Once a column has a candidate it stays filled while the other columns
         * advance.
         */
        if (c == 0) {
            c = battle_roster_find_actor_at_position(lane, row);
            if (battle_actor_is_absent_or_has_flag_0(c) || battle_actor_has_flag_12(c)) {
                c = 0;
            }
            if (c != 0) {
                *p++ = c;
                n++;
            }
        }
        if (r == 0 && l == 0) {
            r = battle_roster_find_actor_at_position(lane + 1, row);
            l = battle_roster_find_actor_at_position(lane - 1, row);
            if (battle_actor_is_absent_or_has_flag_0(r) || battle_actor_has_flag_12(r)) {
                r = 0;
            }
            if (battle_actor_is_absent_or_has_flag_0(l) || battle_actor_has_flag_12(l)) {
                l = 0;
            }
            /*
             * When both neighbors first qualify on the same row, a low bit of 1 puts
             * the right column first. Zero puts the left first.
             */
            if (r != 0 && l != 0) {
                if (rand() & 1) {
                    *p++ = r;
                    *p++ = l;
                } else {
                    *p++ = l;
                    *p++ = r;
                }
                n += 2;
            } else if (r != 0) {
                *p++ = r;
                n++;
            } else if (l != 0) {
                *p++ = l;
                n++;
            }
        } else if (r == 0) {
            r = battle_roster_find_actor_at_position(lane + 1, row);
            if (battle_actor_is_absent_or_has_flag_0(r) || battle_actor_has_flag_12(r)) {
                r = 0;
            }
            if (r != 0) {
                *p++ = r;
                n++;
            }
        } else if (l == 0) {
            l = battle_roster_find_actor_at_position(lane - 1, row);
            if (battle_actor_is_absent_or_has_flag_0(l) || battle_actor_has_flag_12(l)) {
                l = 0;
            }
            if (l != 0) {
                *p++ = l;
                n++;
            }
        }
        if (c != 0 && r != 0 && l != 0) {
            break;
        }
        /*
         * Rear starts walk 0, 1, 2 or 8, 7, 6. Front starts walk 2, 1, 0 or 6, 7, 8.
         * The final branch also handles other starts by stepping down toward 6.
         */
        if (start == 0) {
            if (++row >= 3) {
                break;
            }
        } else if (start == 2) {
            if (--row < 0) {
                break;
            }
        } else if (start == 6) {
            if (++row >= 9) {
                break;
            }
        } else if (--row < 6) {
            break;
        }
    }
    /*
     * An empty search from an outer lane gets a second pass in the far column. Stop
     * at the first qualifying actor there.
     */
    if (n == 0 && lane != 1) {
        far = lane == 0 ? 2 : 0;
        row = start;
        for (;;) {
            c = battle_roster_find_actor_at_position(far, row);
            if (battle_actor_is_absent_or_has_flag_0(c) || battle_actor_has_flag_12(c)) {
                c = 0;
            }
            if (c != 0) {
                out[n] = c;
                n++;
                break;
            }
            if (start == 0) {
                if (++row >= 3) {
                    break;
                }
            } else if (start == 2) {
                if (--row < 0) {
                    break;
                }
            } else if (start == 6) {
                if (++row >= 9) {
                    break;
                }
            } else if (--row < 6) {
                break;
            }
        }
    }
    return n;
}

/*
 * Return the candidate with the greatest threat or null if none wins. Score each as
 * (physical + magic + DEX power) times remaining actions, plus one. Each candidate
 * attacks a null target for scoring. The self argument is unused.
 */
BattleRosterRecord *battle_select_highest_threat_candidate(BattleRosterRecord *self, BattleRosterRecord **candidates, s32 candidate_count, u8 mode)
{
    s32 best_score = -9999;
    s32 best_index = -1;
    s32 candidate_index;
    s32 score;
    for (candidate_index = 0; candidate_index < candidate_count; candidate_index++) {
        score = battle_compute_physical_attack_power(candidates[candidate_index], 0) + battle_compute_magic_attack_power(candidates[candidate_index], 0) +
            battle_compute_dexterity_attack_power(candidates[candidate_index], 0);
        /*
         * There is no floor on the action difference. With no actions left the
         * initial score is still 1.
         */
        score *= candidates[candidate_index]->action_limit - candidates[candidate_index]->actions_used;
        score++;
        /*
         * Any nonzero mode zeros flag 1 scores. Modes 8, 10 and 4 also zero flags 3,
         * 4 and 2 respectively. A zero score can still win.
         */
        if (mode != 0 && battle_actor_has_flag_1(candidates[candidate_index])) {
            score = 0;
        } else if (mode == 8 && battle_actor_has_flag_3(candidates[candidate_index])) {
            score = 0;
        } else if (mode == 10 && battle_actor_has_flag_4(candidates[candidate_index])) {
            score = 0;
        } else if (mode == 4 && battle_actor_has_flag_2(candidates[candidate_index])) {
            score = 0;
        }
        /*
         * On equality a random low bit of 1 lets the new entry win the strict
         * comparison. Each successive tie gets a fresh draw.
         */
        if (score == best_score) {
            best_score = score - (rand() & 1);
        }
        if (best_score < score) {
            best_score = score;
            best_index = candidate_index;
        }
    }
    if (best_index < 0) {
        return 0;
    }
    return candidates[best_index];
}

/*
 * Return the first flag 9 actor among count rows. Otherwise draw a random row, or
 * return null when count is nonpositive.
 */
static inline BattleRosterRecord *first_flagged_or_random(BattleRosterRecord **rows, int count)
{
    BattleRosterRecord **slot;
    int index;

    for (index = 0; index < count; index++) {
        slot = &rows[index];
        if (battle_actor_has_flag_9(*slot)) {
            goto found;
        }
    }
    if (count <= 0) {
        return 0;
    }
    return rows[rand() % count];
    /* Keep the successful slot return after the random fallback in KMC. */
found:
    return *slot;
}

/*
 * Choose from rows using the source's tactic. Mode 0 draws randomly, 1 takes highest
 * current HP, 2 prefers flag 9 then draws, and 3 takes the largest computed attack
 * amount. The first maximum wins in modes 1 and 3. Unknown tactics return null.
 */
BattleRosterRecord *battle_select_candidate_by_targeting_mode(BattleRosterRecord *source, BattleRosterRecord **rows, int count)
{
    switch ((unsigned int)battle_actor_get_targeting_tactic(source)) {
    case 0:
        /* Mode 0 relies on a positive count from the caller. */
        return rows[rand() % count];
    case 1: {
        int index;
        int highest_hp = -9999;
        int best_index = -1;

        for (index = 0; index < count; index++) {
            int hp = rows[index]->hp;
            if (highest_hp < hp) {
                highest_hp = hp;
                best_index = index;
            }
        }
        if (best_index >= 0) {
            return rows[best_index];
        }
        return 0;
    }
    case 2:
        return first_flagged_or_random(rows, count);
    case 3: {
        int index;
        int best_score = -9999;
        int best_index = -1;

        for (index = 0; index < count; index++) {
            /*
             * Use the primary effect with ordinary resistance and a fresh variation
             * sample for each candidate. This comparison does not roll for a hit.
             */
            int score = battle_resolve_single_attack_amount(source, rows[index], 0, 0, 0);
            if (best_score < score) {
                best_score = score;
                best_index = index;
            }
        }
        if (best_index >= 0) {
            return rows[best_index];
        }
        return 0;
    }
    }
    return 0;
}

/* === Roster index selectors === */

/*
 * Search from the opposing front row, apply the actor's standard tactic and return
 * the chosen roster index or -1. The column search can randomize adjacent ties.
 */
int battle_select_front_row_first_target_index(BattleRosterRecord *actor)
{
    BattleRosterRecord *candidates[6];
    /* The mask chooses row 2 for side zero and row 6 otherwise. */
    int candidate_count = battle_collect_column_target_candidates(candidates, (-(battle_actor_is_side_zero(actor) == 0) & 6) | 2, actor->formation_column);
    if (candidate_count != 0) {
        return battle_roster_find_actor_index(battle_select_candidate_by_targeting_mode(actor, candidates, candidate_count));
    }
    return -1;
}

/*
 * For the kind 1 path, search from row 0 for side zero or 8 otherwise. Return the
 * index chosen by the actor's standard tactic, or -1 for no target.
 */
int battle_select_kind_1_target_index(BattleRosterRecord *actor)
{
    BattleRosterRecord *candidates[6];
    int candidate_count = battle_collect_column_target_candidates(candidates, (battle_actor_is_side_zero(actor) == 0) << 3, actor->formation_column);
    if (candidate_count != 0) {
        return battle_roster_find_actor_index(battle_select_candidate_by_targeting_mode(actor, candidates, candidate_count));
    }
    return -1;
}

/*
 * Return a roster index or -1 using the same rear first scan and tactic as the kind 1
 * selector. The actor's formation column supplies the starting lane.
 */
int battle_select_rear_row_first_target_index(BattleRosterRecord *actor)
{
    BattleRosterRecord *candidates[6];
    int candidate_count = battle_collect_column_target_candidates(candidates, (battle_actor_is_side_zero(actor) == 0) << 3, actor->formation_column);
    if (candidate_count == 0) {
        return -1;
    }
    return battle_roster_find_actor_index(battle_select_candidate_by_targeting_mode(actor, candidates, candidate_count));
}

/*
 * Use the actor's tactic to select from count rows. Tactic 2 prefers the first flag 9
 * actor. Otherwise tactics 0 through 3 use threat with the supplied effect mode.
 * Unrecognized tactics return null.
 */
static inline BattleRosterRecord *choose_candidate(BattleRosterRecord *actor,
                                                   BattleRosterRecord **rows,
                                                   int count, unsigned char mode)
{
    BattleRosterRecord **slot;
    int index;

    switch ((unsigned int)battle_actor_get_targeting_tactic(actor)) {
    case 0:
    case 1:
    case 3:
        return battle_select_highest_threat_candidate(actor, rows, count, mode);
    /* KMC places this return before the flag scan in the inlined selector. */
    found:
        return *slot;
    case 2:
        for (index = 0; index < count; index++) {
            slot = &rows[index];
            if (battle_actor_has_flag_9(*slot)) {
                goto found;
            }
        }
        return battle_select_highest_threat_candidate(actor, rows, count, mode);
    }
    return 0;
}

/*
 * Collect candidates from the rear of the opposing formation, then apply the priority
 * selector with mode. Return the roster index, or -1 when no target is selected.
 */
int battle_select_priority_threat_target_index(BattleRosterRecord *actor, unsigned char mode)
{
    BattleRosterRecord *rows[6];
    int count = battle_collect_column_target_candidates(rows, (!battle_actor_is_side_zero(actor)) << 3, actor->formation_column);

    if (count == 0) {
        return -1;
    }
    return battle_roster_find_actor_index(choose_candidate(actor, rows, count, mode));
}

/*
 * Search all 20 slots on record's side, including record itself, for the largest
 * recoverable HP percentage. Exclude absent actors, flags 0 and 12 and secondary
 * classes 45 through 48. Return the winning index or -1 when no candidate qualifies.
 */
s32 battle_select_target_by_recoverable_hp_ratio(void *record)
{
    BattleRosterRecord *actor = record;
    s32 actor_index = battle_roster_find_actor_index(actor);
    s32 best_score = -1;
    s32 best_index = -1;
    s32 candidate_index;
    BattleRosterRecord *candidate;
    s32 score;
    for (candidate_index = 0; candidate_index < 20; candidate_index++) {
        candidate = battle_roster_lookup_actor(candidate_index);
        if (candidate == 0) {
            continue;
        }
        if (battle_actor_is_absent_or_has_flag_0(candidate)) {
            continue;
        }
        if (battle_actor_has_flag_12(candidate)) {
            continue;
        }
        /*
         * The side predicates differ exactly when their XOR is set for two roster
         * actors.
         */
        if (battle_roster_xor_side_zero_checks(actor_index, candidate_index)) {
            continue;
        }
        if (battle_actor_secondary_class_is_45_to_48(candidate)) {
            continue;
        }
        /*
         * Request up to 999 HP. For secondary class 1, the gain stops at the current
         * soldier group capacity. Score gain as a percentage of HP after recovery,
         * using integer division with no zero divisor check.
         */
        score = battle_actor_limit_hp_gain(candidate, 999);
        score = score * 100 / (candidate->hp + score);
        /*
         * A score of zero can beat the initial -1. A random low bit of 1 replaces the
         * incumbent on a tie.
         */
        if (best_score == score) {
            best_score -= rand() & 1;
        }
        if (best_score < score) {
            best_score = score;
            best_index = candidate_index;
        }
    }
    return best_index;
}

/* === Class replacement and scheduling === */

/*
 * Give actor_record the new secondary class. Also change the primary class if the old
 * IDs matched. Replace all four items, recalculate the row action limit, copy the
 * body key to the actor and its first primary child, then prepare class poses.
 * Actions already used stay unchanged.
 */
inline void battle_roster_change_actor_secondary_class(void *actor_record, s32 new_secondary_class_id)
{
    BattleRosterRecord *actor = actor_record;
    BattleObj *primary_child;
    s32 body_resource_key;
    s32 resource_flag;
    if (actor->secondary_class_id.word == actor->primary_class_id.word) {
        actor->primary_class_id.word = new_secondary_class_id;
    }
    actor->secondary_class_id.word = new_secondary_class_id;
    /*
     * The resulting class pair selects defaults. A distinct primary class survives
     * the change and can affect the chosen items.
     */
    actor->equipment_slot_0 = class_get_default_equipment_slot_0((u8)actor->primary_class_id.word, (u8)new_secondary_class_id);
    actor->equipment_slot_1 = class_get_default_equipment_slot_1((u8)actor->primary_class_id.word, (u8)new_secondary_class_id);
    actor->equipment_slot_2 = class_get_default_equipment_slot_2((u8)actor->primary_class_id.word, (u8)new_secondary_class_id);
    actor->equipment_slot_3 = class_get_default_equipment_slot_3((u8)actor->primary_class_id.word, (u8)new_secondary_class_id);
    /*
     * The formation row maps to a rank for the class attack count. Rank 0 uses front,
     * 1 middle and the remaining ranks rear.
     */
    actor->action_limit = (u8)class_get_row_attack_count((u8)actor->primary_class_id.word, (u8)actor->secondary_class_id.word, battle_formation_row_to_rank(actor->formation_row));
    resource_flag = battle_actor_is_side_one(actor);
    /*
     * Side and flag 10 select the body variant. The first primary child must exist
     * for both key writes at +0x44 and +0x18.
     */
    body_resource_key = func_002015C8(actor->primary_class_id.word, new_secondary_class_id, resource_flag, battle_actor_has_flag_10(actor));
    primary_child = actor->primary_children[0];
    actor->body_resource_key = body_resource_key;
    primary_child->unk44 = body_resource_key;
    primary_child->unk18 = body_resource_key;
    battle_actor_prepare_class_poses((u8 *)actor, new_secondary_class_id);
}

/*
 * Apply new_class immediately in the scheduled path. Mirror the paired class update,
 * reload default equipment, recompute the limit without resetting actions used, and
 * refresh the actor and first child's body resources.
 */
static inline void change_secondary_class(BattleRosterRecord *actor, int new_class)
{
    BattleObj *child;
    int resource_flag;
    int resource_key;

    if (actor->secondary_class_id.word == actor->primary_class_id.word) {
        actor->primary_class_id.word = new_class;
    }
    actor->secondary_class_id.word = new_class;
    actor->equipment_slot_0 = class_get_default_equipment_slot_0(actor->primary_class_id.bytes.low, (u8)new_class);
    actor->equipment_slot_1 = class_get_default_equipment_slot_1(actor->primary_class_id.bytes.low, (u8)new_class);
    actor->equipment_slot_2 = class_get_default_equipment_slot_2(actor->primary_class_id.bytes.low, (u8)new_class);
    actor->equipment_slot_3 = class_get_default_equipment_slot_3(actor->primary_class_id.bytes.low, (u8)new_class);
    actor->action_limit = (u8)class_get_row_attack_count(actor->primary_class_id.bytes.low,
                                          actor->secondary_class_id.bytes.low,
                                          battle_formation_row_to_rank(actor->formation_row));
    resource_flag = battle_actor_is_side_one(actor);
    /* The lookup retains the low 12 bits of the selected resource entry. */
    resource_key = func_002015C8(actor->primary_class_id.word, new_class,
                              resource_flag, battle_actor_has_flag_10(actor));
    child = actor->primary_children[0];
    actor->body_resource_key = resource_key;
    child->unk44 = resource_key;
    child->unk18 = resource_key;
    battle_actor_prepare_class_poses((u8 *)actor, new_class);
}

/*
 * Advance time by the first child's playback lengths for 0x11 and 0x12. Queue command
 * 0x39 with new_class and the free slot, then 0x3A with that slot 35 ticks later.
 * Apply the class change now and set the actor's scheduled time to the second
 * command.
 */
void battle_schedule_and_apply_secondary_class_change(BattleRosterRecord *actor, int time, int new_class)
{
    int slot;
    u8 *resource = (u8 *)actor->primary_children[0] + 0x44;

    time += battle_evaluate_playback_length(resource, 0x11, 0);
    time += battle_evaluate_playback_length(resource, 0x12, 0);
    /*
     * A zero primary class identifies the first free slot. A full roster would pass
     * slot 20 to both commands without a separate failure branch.
     */
    for (slot = 0; slot < 20; ++slot) {
        BattleRosterRecord *row = &g_battle_scene_context->roster[slot];
        if (row->primary_class_id.word == 0) {
            break;
        }
    }
    battle_command_insert_2_payload_words(0x39, time, actor, new_class, slot);
    battle_command_insert_1_payload_word(0x3A, time + 35, actor, slot);
    change_secondary_class(actor, new_class);
    actor->scheduled_time = time + 35;
}

/* === Formation distance and basic modifiers === */

/*
 * Return the distance from the actor's row to row 4 divided by divisor, truncating to
 * an integer. The caller must supply a nonzero divisor. Only X varies, by 0x26 world
 * units per row.
 */
s32 battle_actor_scaled_distance_from_center_row(BattleRosterRecord *actor, s32 divisor)
{
    f32 center_position[3];
    f32 actor_position[3];
    center_position[0] = battle_formation_row_to_world_x(4);
    center_position[1] = 0.0f;
    center_position[2] = 0.0f;
    actor_position[0] = battle_formation_row_to_world_x(actor->formation_row);
    actor_position[1] = 0.0f;
    actor_position[2] = 0.0f;
    return vec3_distance(center_position, actor_position) / divisor;
}

/*
 * Return the actor's signed affinity adjustment. Keep elements 1 through 6. Map 9 and
 * 13 to 1, 10 and 14 to 2, 11 to 3 and 12 to 4. All remaining inputs use row zero.
 */
float battle_compute_element_affinity_adjustment(unsigned int element, BattleRosterRecord *actor)
{
    switch (element) {
    case 1: case 2: case 3: case 4: case 5: case 6:
        break;
    case 11:
        element = 3;
        break;
    case 12:
        element = 4;
        break;
    case 9: case 13:
        element = 1;
        break;
    case 10: case 14:
        element = 2;
        break;
    default:
        element = 0;
        break;
    }

    /*
     * Elements 5 and 6 use opposite alignment differences around 50, each with its
     * own external coefficient. Other elements use the actor's element as the column.
     */
    if (element == 5) {
        return (actor->alignment - 50) * D_801F6D10;
    }
    if (element == 6) {
        return (50 - actor->alignment) * D_801F6D18;
    }
    return g_battle_element_affinity_table[element][actor->element];
}

/*
 * Return the signed entry for this attack category and formation rank. The row word
 * is at +0x58 and byte +0x7F is the low byte of the action ID.
 */
s8 battle_get_attack_row_modifier(AttackUnit *actor)
{
    u8 formation_group = battle_formation_row_to_rank(actor->unk58);
    return g_battle_attack_row_modifiers[(u8)attack_get_category(((u8 *)actor)[0x7F])][formation_group];
}

/*
 * Return 5 against target secondary classes 56 through 68 or 164 if the actor's
 * secondary class is 20 or any item has inflict bit 0x01. Otherwise return zero.
 */
s32 battle_compute_class_or_equipment_attack_bonus(AttackUnit *actor, AttackUnit *target)
{
    s32 result = 0;
    if (battle_actor_secondary_class_is_56_to_68_or_164((BattleUnit *)target)) {
        if (actor->cls == 20) {
            result = 5;
        } else {
            u8 first = equipment_get_inflict_flags(actor->items[0]);
            u8 second = equipment_get_inflict_flags(actor->items[1]);
            u8 third = equipment_get_inflict_flags(actor->items[2]);
            u8 fourth = equipment_get_inflict_flags(actor->items[3]);
            /*
             * The four bytes are combined before testing, so multiple qualifying
             * items still give 5.
             */
            if ((first | second | third | fourth) & 1) {
                result = 5;
            }
        }
    }
    return result;
}

/*
 * Return 5 when the attacking actor has secondary class 56 through 68 or 164 and
 * target has secondary class 20 or protect bit 0x01 on any item. Return zero
 * otherwise. Defense checks the target's protect bytes in all four slots.
 */
s32 battle_compute_class_or_equipment_defense_bonus(AttackUnit *actor, AttackUnit *target)
{
    s32 result = 0;
    if (battle_actor_secondary_class_is_56_to_68_or_164((BattleUnit *)actor)) {
        if (target->cls == 20) {
            result = 5;
        } else if ((equipment_get_protect_flags(target->items[0]) | equipment_get_protect_flags(target->items[1]) | equipment_get_protect_flags(target->items[2]) |
                    equipment_get_protect_flags(target->items[3])) & 1) {
            result = 5;
        }
    }
    return result;
}

/* === Leader class bonuses === */

/*
 * Find the first flag 9 actor on u's side. Return zero for a missing leader, leader
 * flag 0 or recipient flag 1. Both class tests use secondary IDs. A qualifying pair
 * gives either 10 or 15 points. Only one award is returned.
 */
s32 battle_compute_leader_class_bonus(BattleRosterRecord *u)
{
    BattleRosterRecord *o;
    if (battle_actor_is_side_zero(u)) {
        o = battle_roster_find_first_side_zero_with_flag_9();
    } else {
        o = battle_roster_find_first_side_one_with_flag_9();
    }
    if (battle_actor_is_absent_or_has_flag_0(o)) {
        return 0;
    }
    if (battle_actor_has_flag_1(u)) {
        return 0;
    }
    /*
     * Case labels select leaders. The ranges inside them select recipients. Leaders
     * with a 15 point range test fall through on a miss to the next 10 point group.
     * The gotos also carry missed 10 point tests into later groups.
     */
    switch ((u32)o->secondary_class_id.word) {
        /*
         * Recipient IDs 0x45 through 0x4C get 10 from 0x09 or 15 from 0x18 and 0x5A.
         */
        case 0x09:
            if ((u32)(u->secondary_class_id.word - 0x45) < 8) {
                return 10;
            }
            goto check_class_4E;
        case 0x18:
        case 0x5A:
            if ((u32)(u->secondary_class_id.word - 0x45) < 8) {
                return 15;
            }
        case 0x0A:
        check_class_4E:
            /*
             * Recipients 0x4E through 0x50 get 10 here from 0x0A or earlier leaders.
             * Leaders 0x19 and 0x7B have a separate 15 point test below.
             */
            if ((u32)(u->secondary_class_id.word - 0x4E) < 3) {
                return 10;
            }
            goto check_class_38;
        case 0x19:
        case 0x7B:
            if ((u32)(u->secondary_class_id.word - 0x4E) < 3) {
                return 15;
            }
        case 0x0E:
        check_class_38:
            /*
             * Recipients 0x38 through 0x44 get 10 from 0x0E or earlier leaders and 15
             * from 0x1D.
             */
            if ((u32)(u->secondary_class_id.word - 0x38) < 13) {
                return 10;
            }
            goto check_class_list;
        case 0x1D:
            if ((u32)(u->secondary_class_id.word - 0x38) < 13) {
                return 15;
            }
        case 0x2B:
        case 0x36:
        check_class_list:
            /*
             * Leaders 0x2B and 0x36 check only the four IDs below. Earlier leaders
             * can also reach this 10 point return.
             */
            switch ((u32)u->secondary_class_id.word) {
                case 0x31:
                case 0x34:
                case 0x35:
                case 0x37:
                    return 10;
            }
            break;
        case 0x74:
            /* Leader 0x74 checks only that last group, for 15 points. */
            switch ((u32)u->secondary_class_id.word) {
                case 0x31:
                case 0x34:
                case 0x35:
                case 0x37:
                    return 15;
            }
            return 0;
    }
    return 0;
}

/* === Terrain and weapon elements === */

/*
 * Return 3 for terrain 15 or 19 when the actor's side has flag 0x08, else zero.
 * Terrain bit 0x80 forces 15. This check uses no modulo reduction.
 */
int battle_compute_terrain_defense_bonus(BattleRosterRecord *actor)
{
    unsigned char mode = (D_801976D9.mode & 0x80) ? 15 : D_801976D9.mode;

    if (mode != 15 && mode != 19)
        return 0;
    if (battle_actor_is_side_zero(actor) && (D_801976D9.flags & 8))
        return 3;
    if (battle_actor_is_side_one(actor) && (D_801976E9 & 8))
        return 3;
    return 0;
}

/*
 * Return the signed D_801F6A44 modifier for actor. The weapon element selects the row
 * and the effective attack element selects the column, even if a spellbook supplied
 * the latter.
 */
int battle_get_weapon_attack_element_modifier(BattleRosterRecord *actor)
{
    unsigned char element = attack_get_effective_element((unsigned char)actor->action_id,
                                         actor->equipment_slot_0, actor->equipment_slot_1,
                                         actor->equipment_slot_2, actor->equipment_slot_3);
    unsigned char row = equipment_get_element(battle_actor_find_weapon(actor));

    /*
     * Fold the attack ID's element into columns 0 through 6. The weapon row is used
     * directly.
     */
    switch (element) {
    case 1: case 2: case 3: case 4: case 5: case 6:
        break;
    case 11:
        element = 3;
        break;
    case 12:
        element = 4;
        break;
    case 9: case 13:
        element = 1;
        break;
    case 10: case 14:
        element = 2;
        break;
    default:
        element = 0;
        break;
    }
    return D_801F6A44[row][element];
}

/* === Physical and dexterity attack modifiers === */

/*
 * Return the actor's adjustment for the folded attack element. Use the signed
 * affinity table except for 5 and 6, which scale opposite alignment differences about
 * 50 using D_801F6D90 and D_801F6D98.
 */
static inline float battle_attack_element_adjustment(u32 element, BattleRosterRecord *actor)
{
    switch (element) {
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
        break;
    case 11:
        element = 3;
        break;
    case 12:
        element = 4;
        break;
    case 9:
    case 13:
        element = 1;
        break;
    case 10:
    case 14:
        element = 2;
        break;
    default:
        element = 0;
        break;
    }

    if (element == 5) {
        return (actor->alignment - 50) * D_801F6D90;
    }
    if (element == 6) {
        return (50 - actor->alignment) * D_801F6D98;
    }
    return g_battle_element_affinity_table[element][actor->element];
}

/*
 * Return a single 5 point attack bonus against target secondary classes 56 through 68
 * or 164 if actor has secondary class 20 or any inflict bit 0x01. A null target fails
 * the class test and yields zero.
 */
static inline int battle_attack_equipment_adjustment(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    int result = 0;

    if (battle_actor_secondary_class_is_56_to_68_or_164((BattleUnit *)target)) {
        if (actor->secondary_class_id.word == 20) {
            result = 5;
        } else {
            u8 slot0_flags = equipment_get_inflict_flags(actor->equipment_slot_0);
            u8 slot1_flags = equipment_get_inflict_flags(actor->equipment_slot_1);
            u8 slot2_flags = equipment_get_inflict_flags(actor->equipment_slot_2);
            u8 slot3_flags = equipment_get_inflict_flags(actor->equipment_slot_3);

            if ((slot0_flags | slot1_flags | slot2_flags | slot3_flags) & 1) {
                result = 5;
            }
        }
    }
    return result;
}

/*
 * Return the percentage adjustment used by both physical and DEX attack power. Add
 * terrain, actor affinity, attack row, equipment and leader points, then subtract
 * fatigue. Only the equipment test needs target. The float sum is uncapped.
 */
float battle_compute_physical_attack_modifier(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    u8 element = attack_get_effective_element((u8)actor->action_id, actor->equipment_slot_0,
                                              actor->equipment_slot_1, actor->equipment_slot_2,
                                              actor->equipment_slot_3);
    u32 movement_index = class_get_movement_type(actor->primary_class_id.bytes.low,
                                                 actor->secondary_class_id.bytes.low);
    u32 mode = 15;
    float adjustment;
    u8 formation;
    int fatigue_penalty;

    /*
     * Movement uses unsigned subtraction before modulo 7, including for zero. The
     * terrain column is 15 when bit 0x80 is set, otherwise the terrain byte modulo
     * 27.
     */
    movement_index = (movement_index - 1) % 7;
    if (!(D_801976D9.mode & 0x80)) {
        mode = D_801976D9.mode;
    }
    mode %= 27;

    adjustment = g_battle_terrain_movement_modifiers[movement_index][mode];
    adjustment += battle_attack_element_adjustment(element, actor);
    /*
     * Category comes from the action ID's low byte. Rank selects one of three columns
     * in the category row.
     */
    formation = battle_formation_row_to_rank(actor->formation_row);
    adjustment += g_battle_attack_row_modifiers[(u8)attack_get_category((u8)actor->action_id)][formation];
    adjustment += battle_attack_equipment_adjustment(actor, target);
    adjustment += battle_compute_leader_class_bonus(actor);

    /* Subtract 0 below fatigue 70, 5 at 70 to 79, 18 at 80 to 89 and 40 from 90. */
    if (actor == (void *)0 || actor->fatigue < 70) {
        fatigue_penalty = 0;
    } else if (actor->fatigue < 80) {
        fatigue_penalty = 5;
    } else if (actor->fatigue < 90) {
        fatigue_penalty = 18;
    } else {
        fatigue_penalty = 40;
    }
    return adjustment - fatigue_penalty;
}

/* === Target defense modifiers === */

/*
 * Return the defending unit's affinity for the incoming element. The same ID folding
 * selects table rows. For elements 5 and 6 this path uses its own coefficients
 * D_801F6DD8 and D_801F6DE0 on opposite differences from alignment 50.
 */
static inline float battle_defense_element_adjustment(u32 element, BattleRosterRecord *unit)
{
    switch (element) {
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
        break;
    case 11:
        element = 3;
        break;
    case 12:
        element = 4;
        break;
    case 9:
    case 13:
        element = 1;
        break;
    case 10:
    case 14:
        element = 2;
        break;
    default:
        element = 0;
        break;
    }

    if (element == 5) {
        return (unit->alignment - 50) * D_801F6DD8;
    }
    if (element == 6) {
        return (50 - unit->alignment) * D_801F6DE0;
    }
    return g_battle_element_affinity_table[element][unit->element];
}

/*
 * Return 5 when attacker has secondary class 56 through 68 or 164 and defender has
 * secondary class 20 or an item with protect bit 0x01. Return zero otherwise.
 * Multiple items cannot stack this bonus.
 */
static inline int battle_defense_equipment_adjustment(BattleRosterRecord *defender, BattleRosterRecord *attacker)
{
    int result = 0;

    if (battle_actor_secondary_class_is_56_to_68_or_164((BattleUnit *)attacker)) {
        if (defender->secondary_class_id.word == 20) {
            result = 5;
        } else {
            u8 slot0_flags = equipment_get_protect_flags(defender->equipment_slot_0);
            u8 slot1_flags = equipment_get_protect_flags(defender->equipment_slot_1);
            u8 slot2_flags = equipment_get_protect_flags(defender->equipment_slot_2);
            u8 slot3_flags = equipment_get_protect_flags(defender->equipment_slot_3);

            if ((slot0_flags | slot1_flags | slot2_flags | slot3_flags) & 1) {
                result = 5;
            }
        }
    }
    return result;
}

/*
 * Use mode_byte to test terrain 15 or 19 with bit 0x80 forcing 15. Return 3 for flag
 * 0x08 on the target's side, otherwise zero.
 */
static inline int battle_mode_adjustment(BattleRosterRecord *target, u8 mode_byte)
{
    u8 mode = (mode_byte & 0x80) ? 15 : mode_byte;

    if (mode != 15 && mode != 19) {
        return 0;
    }
    if (battle_actor_is_side_zero(target) && (D_801976DD & 8)) {
        return 3;
    }
    if (battle_actor_is_side_one(target) && (D_801976E9 & 8)) {
        return 3;
    }
    return 0;
}

/*
 * Return the percentage modifier for physical and magic defense, or zero for a null
 * attacker. Use the attacker's effective element against the target's movement,
 * affinity, equipment, leader and fatigue. Both the terrain table and a separate side
 * bonus contribute. There is no final clamp.
 */
float battle_compute_target_defense_modifier(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    u8 element;
    u32 movement_index;
    u32 mode;
    u8 mode_byte;
    float adjustment;
    int fatigue_penalty;

    if (actor == (void *)0) {
        return 0.0f;
    }

    element = attack_get_effective_element((u8)actor->action_id, actor->equipment_slot_0,
                                           actor->equipment_slot_1, actor->equipment_slot_2,
                                           actor->equipment_slot_3);
    movement_index = class_get_movement_type(target->primary_class_id.bytes.low,
                                             target->secondary_class_id.bytes.low);
    /*
     * As for attack, the target's movement type selects a row after unsigned
     * subtraction and modulo 7.
     */
    movement_index = (movement_index - 1) % 7;

    mode_byte = D_801976D9.mode;
    mode = 15;
    if (!(mode_byte & 0x80)) {
        mode = mode_byte;
    }
    mode %= 27;

    /*
     * Use the reduced column for the table but the original terrain byte for the
     * separate 3 point check.
     */
    adjustment = g_battle_terrain_movement_modifiers[movement_index][mode];
    adjustment += battle_mode_adjustment(target, mode_byte);
    adjustment += battle_defense_element_adjustment(element, target);
    adjustment += battle_defense_equipment_adjustment(target, actor);
    adjustment += battle_compute_leader_class_bonus(target);

    /* Defense repeats the 5, 18 and 40 point penalties at fatigue 70, 80 and 90. */
    if (target == (void *)0 || target->fatigue < 70) {
        fatigue_penalty = 0;
    } else if (target->fatigue < 80) {
        fatigue_penalty = 5;
    } else if (target->fatigue < 90) {
        fatigue_penalty = 18;
    } else {
        fatigue_penalty = 40;
    }
    return adjustment - fatigue_penalty;
}
