/*
 * Stage map request priority, stronghold transfers and the two sides of a battle.
 * RequestUnit views the same unit as MapUnit. Its pending mask at +0x78 is separate
 * from flags at +0x00. The argument at +0x7C can name another unit, a site or a timed
 * action. D_801F0DE0.request preserves the selection across camera actions.
 *
 * To tune contact, start with func_0010A128. To tune a stronghold contest, follow
 * requests 0x40 and 0x10000 here. The score bands live in func_0012FBB8. Camera action
 * 0x11 repeats the transfer in func_0010DDB4. Both liberation and capture set site flag
 * 0x02, which the victory reward helpers count.
 *
 * BattleClashDescriptor carries terrain, hour and two BattleSideSource records into
 * battle. The separate result bytes D_80193672 and D_80193673 drive pushback and first
 * member checks on return.
 */
#include "common/types.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/character_record.h"
#include "game/map_unit.h"
#include "game/runtime_unit_source.h"
#include "game/sound_channel.h"
#include "game/sound_channel_services.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_command_data.h"
#include "game/stage_map_overlay_load.h"
#include "game/stage_map_requests.h"
#include "game/stage_map_site.h"
#include "game/stage_site.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"

struct DeploymentUnit;

typedef float f32;

/*
 * Current site (+0x74) can differ from the pending target. Fields +0x80 and +0x84 track
 * the explicit order and acquired pursuit target respectively.
 */
typedef struct Q7Unit {
    u32 flags;
    u8 source_index;
    u8 pad05[3];
    f32 x, y, z;
    u8 pad14[0x60];
    s32 current_site;
    u32 pending;
    s32 target;
    s32 field80, field84;
    u8 pad88[8];
    u8 field90, field91, field92;
} RequestUnit;

typedef struct { s32 active, unit_index, target; } MapRequest;

typedef struct { s32 state; s32 pad04[6]; MapRequest request; } MapState;

typedef struct RuntimeUnit RuntimeUnit;

extern MapState D_801F0DE0;
extern s32 D_801F3658;
extern void *D_8018F58C;
extern u8 D_800E9C16[];
extern u8 D_801F365D;
extern u8 D_801F3674;
extern s8 D_801F3680;
extern s16 D_801F36D0;
extern struct { void *primary; MapLocation *secondary; } D_8018F500;
extern f32 D_801F3A38;
extern const double D_801EE3A0;
extern const double D_801EE3A8;
extern SoundChannel D_800EB1F0;
extern const double D_801EE3B0;
extern u16 g_stage_clock_hour;
extern u8 D_801976D9;
extern u8 D_801976DA;
extern u8 D_801976DD;
extern u8 D_801976E9;
extern u32 D_801976E0;
extern u32 D_801976E4;
extern u32 D_801976EC;
extern u32 D_801976F0;
extern u8 D_80193670;
extern MapUnit *D_801F0D28;
extern u8 D_800E7AC3;
extern u16 D_801F36D8[][32];
extern double D_801EE3B8;
extern double D_801EE3C0;
extern s8 D_801F1039[];
extern u16 D_801F1042[];
extern u8 D_801F1052[];
extern volatile s32 D_801F0E04;
extern volatile s32 D_801F0E00;
extern u8 D_80193672;
extern u8 D_80193673;
extern CharacterRecord56 D_80193BC0_copy[];
extern CharacterRecord D_80195560_copy[];
extern u8 D_801971F1[];
extern u8 D_801971FD[];
extern u8 D_80193AC2[];
extern u8 g_item_inventory[];
extern u8 D_801939CC;
extern u8 D_8018F481;
extern u8 D_801974DF;
extern u16 D_801F1060[];
extern RuntimeUnit *D_801F0D2C;
extern u8 D_801971F2[][25];
extern u8 D_80197208[][25];
extern u8 D_801969BA[][11];
extern u8 D_801969C1[][11];
extern u8 D_801969C2[][11];
extern u16 D_80195578[][26];
extern u16 D_80193BD8[][28];
extern u16 D_80193BD6[][28];
extern u16 D_8019532C[];

extern s32 func_0004813C(s32);
extern s32 func_0005c110(s32);
extern void map_unit_leave_or_disband_legion(struct DeploymentUnit *);
extern void map_unit_trim_legion_to_soldier_capacity(struct DeploymentUnit *);
extern s32 func_0012FBB8(s32, s32);
extern void stage_site_penalize_chaos_frame(s32);
extern void stage_map_clear_all_unit_paths(void);
extern void func_0013A3D8(RequestUnit *, s32);
extern void func_0015DF10(u32);
extern float func_0002d3e0(float, float);
extern int func_0013A268(float, float);
extern int func_801DD208(void);
extern void func_801B2D2C(RuntimeUnit *);
extern void func_800EA604(SoundChannel *, s32);
extern void func_801C45CC(RuntimeUnit *);
extern void func_801D6218(RuntimeUnit *);
extern void func_801B2B78(RuntimeUnit *);
extern s32 func_801DA228(RuntimeUnit *);
extern void D_801D2A14(s32 a, s32 b, s32 c);
extern void D_801B2D2C(void *unit);
extern void map_unit_defeat_and_cleanup(struct RuntimeUnit *);
extern u32 stage_map_calc_squad_item_capacity(s32);
extern s32 func_8016B738(s32);
extern void func_80186190(s32, s32);
extern s32 func_80186210(s32);
extern void func_801F69FC(RuntimeUnit *);
extern s32 stage_squad_has_living_member(s32);
extern s32 stage_squad_all_living_members_petrified(s32);
extern void func_00127154(s32, s32, s32);
extern s32 map_unit_reset_to_node_1_if_first_member_unavailable(RuntimeUnit *);
extern int stage_squad_get_movement_type(u8 *);
extern u8 stage_legion_get_movement_type(u8 *);

void func_00118644(u8 source_index, s32 location);

/*
 * SHOW_REQUEST takes a camera action code. State 9 instead uses D_801F36D0 for the
 * dialog ID and D_801F3680 for the action on reply.
 */
#define MAP_MODE D_800E9C16[0]
#define START_REQUEST(index) (D_801F0DE0.request.active = 1, D_801F0DE0.request.unit_index = (index))
#define SHOW_REQUEST(subject, id) stage_map_begin_camera_action((subject)->x, (subject)->y, (subject)->z, D_8018F58C, (id))
#define SQUARE(n) ((n) * (n))
#define DISTANCE_SQ(unit, x0, z0) (SQUARE((unit)->x - (x0)) + SQUARE((unit)->z - (z0)))

/* === Pending unit requests === */
/*
 * Consume the request on this unit. Set the same bit in the status word if the first
 * member fails the HP test or is petrified. A ready member leaves the prior status bit
 * alone.
 */
/* Keep the completion in each mode path. KMC then annuls the mask load
 * in the delay slot when the mode-1 updates run. */
static inline void finish_pending_02000000(RequestUnit *unit)
{
    unit->pending &= ~0x02000000;
    if (!func_0012DA10(unit) || func_0012DA9C(unit)) {
        unit->flags |= 0x02000000;
    }
}

/*
 * Check player units in pointer order and requests in branch order. A handled request
 * ends the first pass. Rejected requests can be dropped while scanning continues. Only
 * an idle map with no active or handled request enters the opposing site pass.
 *
 * Mode 2 often defers work to a camera callback. Mode 1 often opens a dialog and mode 0
 * applies the change directly. The individual guards matter, especially for encounters
 * and site events.
 */
void stage_map_dispatch_pending_unit_requests(void)
{
    s32 nearby_index;
    s32 unit_index, other_index, handled = 0;
    RequestUnit *unit, *other;
    float dx, dz, distance_sq;
    f32 point[3], radius;

    /* Service at most one pending request from the first scan. */
    for (unit_index = 0; unit_index < g_map_unit_active_count; unit_index++) {
        unit = (RequestUnit *)g_map_unit_ptrs[unit_index];
        if (!(unit->flags & 8)) {
            continue;
        }
        /*
         * Dropping either ACTIVE or WAKEABLE discards the queue. Missing 0x20 alone
         * preserves it.
         */
        if ((unit->flags & 0x11) != 0x11) {
            unit->pending = 0;
            continue;
        }
        if (!(unit->flags & 0x20)) {
            continue;
        }
        /*
         * Status 0x200000 with 0x20 and without displacement takes priority even when
         * the pending mask is empty.
         */
        if ((unit->flags & 0x201020) == 0x200020 && !D_801F0DE0.request.active) {
            if (MAP_MODE == 1 || MAP_MODE == 2) {
                D_801F0DE0.state = 9;
                D_801F365D |= 1;
                D_8018F500.primary = map_unit_get_squad_leader_or_first_member(unit);
                D_801F3680 = 5;
                D_801F36D0 = 0x1A;
                D_801F3674 = 2;
                /*
                 * The speaker comes from this scan entry but selection comes from the
                 * stored request.
                 */
                D_801F3658 = D_801F0DE0.request.unit_index;
            } else {
                func_0015DF10(0x17C);
                unit->flags &= ~0x20;
            }
            handled = 1;
            break;
        } else if (!unit->pending) {
            continue;
        } else if (unit->pending & 0x8000) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            /*
             * 0x8000 takes priority over capacity loss. Action 0x22 defers the
             * membership change.
             */
            if (MAP_MODE == 2) {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0x22);
            } else {
                if (MAP_MODE == 1) {
                    D_801F0DE0.state = 9;
                    D_801F365D |= 1;
                    /*
                     * For an anchor, petrification selects 0x7B in place of 0x17. Other
                     * members get 0x1F. All three use the legion lead for the speaker
                     * lookup.
                     */
                    if (unit->flags & 0x80) {
                        if (func_0012DA9C(unit) == 0)
                            D_801F36D0 = 0x17;
                        else
                            D_801F36D0 = 0x7B;
                    } else {
                        D_801F36D0 = 0x1F;
                    }
                    D_8018F500.primary = map_unit_get_squad_leader_or_first_member(g_map_unit_ptrs[g_legion_records[func_0012E968(unit)].squads[0]]);
                    D_801F3674 = 2;
                    D_801F3680 = -1;
                }
                unit->pending &= ~0x8000;
                /*
                 * An anchor disbands the row and resets all occupied squads. A follower
                 * leaves alone and later slots shift left.
                 */
                map_unit_leave_or_disband_legion((struct DeploymentUnit *)unit);
            }
            handled = 1;
            break;
        } else if (unit->pending & 0x40000) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            /*
             * 0x40000 trims excess followers starting at slot 4, skipping empty slots.
             * Mode 2 delegates to action 0x25.
             */
            if (MAP_MODE == 2) {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0x25);
            } else {
                if (MAP_MODE == 1) {
                    D_801F0DE0.state = 9;
                    D_801F36D0 = 0x1F;
                    D_801F365D |= 1;
                    D_8018F500.primary = map_unit_get_squad_leader_or_first_member(unit);
                    D_801F3674 = 2;
                    D_801F3680 = -1;
                }
                unit->pending &= ~0x40000;
                map_unit_trim_legion_to_soldier_capacity((struct DeploymentUnit *)unit);
            }
            handled = 1;
            break;
        } else if (unit->pending & 0x20000) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            /*
             * Prepare the site form before testing story request 2. The target here is
             * a site index.
             */
            func_00118644(unit->source_index, unit->target);
            if ((unit->flags & 8) && func_0004813C(2)) {
                START_REQUEST(unit_index);
                D_801F0DE0.request.target = unit->target;
                SHOW_REQUEST(unit, 0x23);
            } else {
                unit->pending &= ~0x20000;
            }
            handled = 1;
            break;
        } else if (unit->pending & 0x80000) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            /*
             * stage_update_day_night_class_forms can queue 0x80000 and 0x02000000. Both
             * camera paths require first member HP.
             */
            if (MAP_MODE == 2 && func_0012DA10(unit)) {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0x26);
            } else {
                if (MAP_MODE == 1) {
                    D_801F36D0 = 0x21;
                    D_801F3674 = 2;
                    D_801F0DE0.state = 9;
                    D_801F3680 = -1;
                    D_801F365D |= 1;
                    D_8018F500.primary = map_unit_get_squad_leader_or_first_member(unit);
                }
                unit->pending &= ~0x80000;
            }
            handled = 1;
            break;
        } else if (unit->pending & 0x2000000) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            if (MAP_MODE == 2 && func_0012DA10(unit)) {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0x32);
            } else if (MAP_MODE == 1) {
                D_801F36D0 = 0x79;
                D_801F3674 = 2;
                D_801F0DE0.state = 9;
                D_801F3680 = -1;
                D_801F365D |= 1;
                D_8018F500.primary = map_unit_get_squad_leader_or_first_member(unit);
                finish_pending_02000000(unit);
            } else {
                finish_pending_02000000(unit);
            }
            handled = 1;
            break;
        } else if (unit->pending & 0x100000) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            /*
             * Mode zero resets the route and clears the eligibility bit without
             * starting a camera action.
             */
            if (MAP_MODE == 0) {
                func_0010746C(unit);
                unit->flags &= ~0x20;
            } else {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0x27);
            }
            handled = 1;
            break;
        } else if (func_0005c110(0x24)) {
            /*
             * Flag 0x24 suppresses all lower priority branches for this unit, including
             * contact.
             */
            continue;
        } else if (unit->pending & 0x10) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            /*
             * func_0010A128 sets 0x10 on both units. The opponent must be inside the
             * outer search disk and strictly within D_801F3A38 / 2 of the player. Both
             * exclude displacement and 0x200000. The player's queue and map state must
             * be clear. Camera 0x0F receives the paired indices.
             */
            START_REQUEST(unit_index);
            D_801F0DE0.request.target = unit->target;
            SHOW_REQUEST(unit, 0xF);
            handled = 1;
            break;
        } else if (unit->pending & 0x200000) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            D_801F0DE0.request.unit_index = unit_index;
            D_801F0DE0.request.target = unit->target;
            /*
             * Timed action 0x200000 passes the same stored argument through camera 0x2B
             * or dialog action 14.
             */
            if (MAP_MODE == 2) {
                START_REQUEST(unit_index);
                D_801F0DE0.request.target = unit->target;
                SHOW_REQUEST(unit, 0x2B);
            } else {
                unit->pending &= ~0x200000;
                if (MAP_MODE == 1) {
                    D_801F0DE0.state = 9;
                    D_801F36D0 = 0x2C;
                    D_801F365D |= 1;
                    D_8018F500.primary = map_unit_get_squad_leader_or_first_member(unit);
                    D_801F3680 = 0xE;
                    D_801F3674 = 2;
                } else {
                    /*
                     * The low nibble selects the slot. A free slot gets 300 ticks, or
                     * 600 with a nonzero high nibble. Drop the path, movement modes and
                     * both targets afterwards.
                     */
                    func_0013A3D8(unit, (u8)unit->target);
                    func_001072B8(unit);
                    unit->field84 = -1;
                    unit->field90 = 0;
                    unit->field92 = 0;
                    unit->field91 = 0;
                    unit->field80 = -1;
                    unit->flags &= ~0x800000;
                }
            }
            handled = 1;
            break;
        } else if (unit->pending & 1) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            /*
             * Arrival bit 1 can start camera 0x0B, open dialog 0x1C or simply be
             * consumed.
             */
            if (MAP_MODE == 2) {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0xB);
            } else if (MAP_MODE == 1) {
                unit->pending &= ~1;
                D_801F3680 = -1;
                D_801F36D0 = 0x1C;
                D_801F0DE0.state = 9;
                D_801F3674 = 2;
                D_8018F500.primary = map_unit_get_squad_leader_or_first_member(unit);
                D_801F365D |= 1;
            } else {
                unit->pending &= ~1;
            }
            handled = 1;
            break;
        } else if (unit->pending & 0x2000) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            /*
             * Automatic camp entry can be queued at fatigue 100. The fatigue producer
             * checks terrain and legion state before this branch.
             */
            if (MAP_MODE == 2) {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0x1E);
            } else {
                unit->pending &= ~0x2000;
                stage_map_clear_all_unit_paths();
                if (!(unit->flags & 0x40)) {
                    unit->flags |= 0x20000;
                    D_8018F500.primary = map_unit_get_squad_leader_or_first_member(unit);
                } else {
                    LegionRecord *row = &g_legion_records[func_0012E968(unit)];
                    s32 slot;
                    /*
                     * Set camp on every occupied slot including the lead. The row uses
                     * 0xFF for a hole.
                     */
                    for (slot = 0; slot < 5; slot++) {
                        if (row->squads[slot] != 0xFF)
                            g_map_unit_ptrs[row->squads[slot]]->flags |= 0x20000;
                    }
                    D_8018F500.primary = map_unit_get_squad_leader_or_first_member(g_map_unit_ptrs[row->squads[0]]);
                }
                if (MAP_MODE == 1) {
                    D_801F0DE0.state = 9;
                    D_801F36D0 = 0x11;
                    D_801F3680 = -1;
                    D_801F3674 = 2;
                    D_801F365D |= 1;
                }
            }
            handled = 1;
            break;
        } else if (unit->pending & 0x4000) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            if (MAP_MODE == 2) {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0x1F);
            } else {
                /*
                 * Recovery to zero can queue exit. This immediate path clears camp only
                 * on the requesting squad.
                 */
                unit->pending &= ~0x4000;
                D_8018F500.primary = map_unit_get_squad_leader_or_first_member(unit);
                stage_map_clear_all_unit_paths();
                unit->flags &= ~0x20000;
                if (MAP_MODE == 1) {
                    D_801F36D0 = 0x12;
                    D_801F3680 = -1;
                    D_801F0DE0.state = 9;
                    D_801F3674 = 2;
                    D_801F365D |= 1;
                }
            }
            handled = 1;
            break;
        } else if (unit->pending & 0x40) {
            /*
             * A liberated current site cancels the request before the target site's
             * coordinates are read.
             */
            if (unit->current_site != -1 && (D_801951B0[unit->current_site].flags & 2)) {
                unit->pending &= ~0x40;
                continue;
            }
            func_0012EA80(unit->target, point);
            /*
             * A nonplayer in slots 30 through 49 with both ACTIVE and WAKEABLE contests
             * the target. Equality at the radius is allowed. D_801EE3A0 scales this
             * check independently of the loss radius.
             */
            for (nearby_index = 30; nearby_index < 50; nearby_index++) {
                other = (RequestUnit *)g_map_unit_ptrs[nearby_index];
                if ((other->flags & 0x19) == 0x11 &&
                    DISTANCE_SQ(other, point[0], point[2]) < SQUARE(D_801F3A38 * D_801EE3A0)) {
                    break;
                }
            }
            if (nearby_index != 50) {
                unit->pending &= ~0x40;
                continue;
            }
            if (D_801F0DE0.request.active) {
                continue;
            }
            func_0003fb94(&D_800EB1F0, 0x24F);
            /*
             * Mode 2 with a false func_801DD2B0 test defers scoring and ownership to
             * camera 0x11. Its message bases are 0x10 and 0x29. Other paths resolve
             * here.
             */
            if (MAP_MODE == 2 && !func_801DD2B0(unit)) {
                START_REQUEST(unit_index);
                D_801F0DE0.request.target = unit->target;
                SHOW_REQUEST(unit, 0x11);
            } else if (!MAP_MODE) {
                /*
                 * Silent transfers still score. For rate 0xFF or squad indices at least
                 * 30 the scorer returns zero without changing Chaos Frame.
                 */
                func_0012FBB8(unit_index, unit->target);
                unit->pending &= ~0x40;
                D_801951B0[unit->target].flags &= ~4;
                D_801951B0[unit->target].flags |= 2;
            } else {
                unit->pending &= ~0x40;
                D_8018F500.primary = map_unit_get_squad_leader_or_first_member(unit);
                D_8018F500.secondary = &D_801951B0[unit->target];
                /*
                 * Direct dialog 0 requires old site flag 0x04 and a zero return from
                 * func_0012FBB8. The alternate dialog is 0x20. Both write the same
                 * ownership flags.
                 */
                if (D_801951B0[unit->target].flags & 4)
                    D_801F36D0 = 0;
                else
                    D_801F36D0 = 0x20;
                /*
                 * For scored sites use the integer mean alignment of member IDs 1
                 * through 98 (default 50). Add a roll from 0 to 7 to the absolute gap
                 * from rate & 0x7F, plus 40 for rate bit 0x80. The helper returns true
                 * at 31 and above, where penalties begin.
                 *
                 * At scores 0, 6, 16, 31, 51, 81, 111 and 141 the respective deltas
                 * become +2, +1, 0, -1, -2, -3, -4 and -5. The result is clamped to 0
                 * through 100.
                 */
                if (func_0012FBB8(unit_index, unit->target))
                    D_801F36D0 = 0x20;
                D_801F0DE0.state = 9;
                /*
                 * With site flag 0x02 set, stage_site_calc_bonus_soldiers uses p = 50
                 * for rate 0xFF or the low seven bits otherwise. It truncates (base *
                 * (p / 100.0f)) * 0.01 per site, replacing zero with one. func_001390F0
                 * applies a separate 200 soldier cap to the byte result. Stage 0x36
                 * skips credit.
                 */
                D_801951B0[unit->target].flags &= ~4;
                D_801951B0[unit->target].flags |= 2;
                D_801F3680 = -1;
                D_801F3674 = 2;
                D_801F365D |= 1;
            }
            handled = 1;
            break;
        } else if (unit->pending & 2) {
            if (!func_0012DA10(unit) || func_0012DA9C(unit)) {
                unit->pending &= ~2;
                continue;
            }
            /*
             * Pending 2 checks proximity to the unit itself. Unlike the site contest,
             * this scan does not exclude player flagged slots.
             */
            radius = D_801F3A38 / 2.0f;
            for (other_index = 30; other_index < 50; other_index++) {
                other = (RequestUnit *)g_map_unit_ptrs[other_index];
                if ((other->flags & 0x11) == 0x11 &&
                    DISTANCE_SQ(other, unit->x, unit->z) < SQUARE(radius)) {
                    break;
                }
            }
            if (other_index != 50) {
                unit->pending &= ~2;
                continue;
            }
            if (D_801F0DE0.request.active) {
                continue;
            }
            if (MAP_MODE == 2) {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0xC);
            } else if (MAP_MODE == 1) {
                D_801F3680 = -1;
                D_801F3674 = 2;
                D_801F36D0 = 2;
                unit->pending &= ~2;
                D_801F0DE0.state = 9;
                D_8018F500.primary = map_unit_get_squad_leader_or_first_member(unit);
                D_801F365D |= 1;
            } else {
                unit->pending &= ~2;
            }
            handled = 1;
            break;
        } else if (unit->pending & 0x80) {
            /*
             * Final waypoint target loss can queue 0x80. Require a living first
             * character without petrification before presenting it.
             */
            if (!func_0012DA10(unit) || func_0012DA9C(unit)) {
                unit->pending &= ~0x80;
                continue;
            }
            if (D_801F0DE0.request.active) {
                continue;
            }
            if (MAP_MODE == 2 && !func_801DD2B0(unit)) {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0x12);
            } else if (MAP_MODE == 1 && !func_801DD2B0(unit)) {
                D_801F36D0 = 6;
                D_801F3680 = -1;
                D_801F3674 = 2;
                unit->pending &= ~0x80;
                D_801F0DE0.state = 9;
                D_8018F500.primary = map_unit_get_squad_leader_or_first_member(unit);
                D_801F365D |= 1;
            } else {
                unit->pending &= ~0x80;
            }
            handled = 1;
            break;
        } else if (unit->pending & 0x100) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            START_REQUEST(unit_index);
            SHOW_REQUEST(unit, 0x13);
            handled = 1;
            break;
        } else if (unit->pending & 0x400) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            if (MAP_MODE == 2) {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0x1A);
            } else {
                unit->pending &= ~0x400;
                if (MAP_MODE == 1) {
                    D_801F36D0 = 0xC;
                    D_801F3680 = -1;
                    D_801F0DE0.state = 9;
                    D_801F3674 = 2;
                    D_8018F500.primary = map_unit_get_squad_leader_or_first_member(unit);
                    D_801F365D |= 1;
                }
            }
            handled = 1;
            break;
        } else if (unit->pending & 0x800) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            if (MAP_MODE == 2) {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0x1B);
            } else {
                unit->pending &= ~0x800;
                if (MAP_MODE == 1) {
                    D_801F36D0 = 0xD;
                    D_801F3680 = -1;
                    D_801F0DE0.state = 9;
                    D_801F3674 = 2;
                    D_8018F500.primary = map_unit_get_squad_leader_or_first_member(unit);
                    D_801F365D |= 1;
                }
            }
            handled = 1;
            break;
        } else if (unit->pending & 0x400000) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            /*
             * Save the argument and consume the pending bit before action 0x2D starts.
             */
            START_REQUEST(unit_index);
            D_801F0DE0.request.target = unit->target;
            unit->pending &= ~0x400000;
            SHOW_REQUEST(unit, 0x2D);
            handled = 1;
            break;
        }
    }
    /*
     * Opposing transfers start at slot 30. This pass has no break after a successful
     * transfer.
     */
    if (D_801F0DE0.state == 0 && D_801F0DE0.request.active == 0 && handled == 0) {
        for (unit_index = 30; unit_index < 50; unit_index++) {
            unit = (RequestUnit *)g_map_unit_ptrs[unit_index];
            if (unit->flags & 8) {
                continue;
            }
            if ((unit->flags & 0x11) != 0x11) {
                unit->pending = 0;
                continue;
            }
            if (unit->pending & 0x10000) {
                func_0012EA80(unit->target, point);
                dx = unit->x;
                dx -= point[0];
                dz = unit->z;
                dz -= point[2];
                distance_sq = dx * dx + dz * dz;
                /*
                 * The claimant must be strictly inside this site's disk. A slot below
                 * 30 with both 0x11 bits inside the same disk blocks the claim.
                 */
                if (distance_sq < SQUARE(D_801F3A38 * D_801EE3A8)) {
                    /* Retail reuses the outer index for this search. */
                    for (unit_index = 0; unit_index < 30; unit_index++) {
                        other = (RequestUnit *)g_map_unit_ptrs[unit_index];
                        if ((other->flags & 0x11) == 0x11) {
                            dx = other->x;
                            dx -= point[0];
                            dz = other->z;
                            dz -= point[2];
                            distance_sq = dx * dx + dz * dz;
                            if (distance_sq < SQUARE(D_801F3A38 * D_801EE3A8)) {
                                break;
                            }
                        }
                    }
                    /*
                     * The inner search also changes where the outer scan resumes.
                     * Exhausting it leaves 30, so the next iteration starts at 31.
                     */
                    if (unit_index != 30) {
                        unit->pending &= ~0x10000;
                        continue;
                    }
                } else {
                    unit->pending &= ~0x10000;
                    continue;
                }
                func_0003fb94(&D_800EB1F0, 0x24F);
                D_801F0DE0.state = 9;
                D_8018F500.primary = &D_801951B0[unit->target];
                unit->pending &= ~0x10000;
                /*
                 * Losing the stronghold clears the reward bit and sets flag 0x04. Loss
                 * uses a fixed Chaos Frame deduction of 2 clamped to 0 through 100,
                 * skipped for rate 0xFF.
                 */
                D_801951B0[unit->target].flags &= ~2;
                D_801951B0[unit->target].flags |= 4;
                D_801F3680 = -1;
                D_801F36D0 = 0x1B;
                D_801F3674 = 2;
                D_801F365D |= 1;
                stage_site_penalize_chaos_frame(unit->target);
            }
        }
    }
}

/* === Clash heading and terrain === */
/*
 * Return the bearing to destination relative to origin's facing, wrapped into [0,1)
 * turns. Positive X is zero and negative Z is a quarter turn. Coincident positions take
 * the quarter turn branch before subtracting the facing.
 */
float map_unit_relative_heading_to_unit(void *origin, void *destination)
{
    MapUnit *from = origin;
    MapUnit *to = destination;
    float dx = to->pos[0] - from->pos[0];
    float dz = -(to->pos[2] - from->pos[2]);
    float heading;

    if (dx == 0.0f)
        heading = dz >= 0.0f ? 0.25f : 0.75f;
    else if (dz == 0.0f)
        heading = dx >= 0.0f ? 0.0f : 0.5f;
    else
        heading = func_0002d3e0(dz, dx) / D_801EE3B0;
    heading -= from->angle;
    if (heading < 0.0f) {
        do { heading += 1.0f; } while (heading < 0.0f);
    }
    while (heading >= 1.0f)
        heading -= 1.0f;
    return heading;
}

/*
 * Prepare the site descriptor with source_index and the low byte of location in the
 * squad fields. Set the hour, clear terrain and zero both sides' flags, angles and
 * distances.
 */
void func_00118644(u8 source_index, s32 location)
{
    u16 hours = g_stage_clock_hour;

    g_battle_clash_descriptor.flags = 2;
    D_801976D9 = 0;
    g_battle_side0_source.squad_index = source_index;
    D_801976DD = 0;
    D_801976E0 = 0;
    D_801976E4 = 0;
    g_battle_side1_source.squad_index = location;
    D_801976E9 = 0;
    D_801976EC = 0;
    D_801976F0 = 0;
    D_801976DA = hours;
    /* The four byte reset includes the result bytes at +2 and +3. */
    func_80093380(&D_80193670, 4);
}

/*
 * Write the bearing from current to other relative to current's facing. Use the
 * supplied divisor off the axes and wrap the result in turns.
 */
static inline void set_clash_side_angle(BattleSideSource *side, MapUnit *other, MapUnit *current, const double *divisor)
{
    float dx = other->pos[0] - current->pos[0];
    float dz = -(other->pos[2] - current->pos[2]);
    float heading;

    if (dx == 0.0f) {
        heading = dz >= 0.0f ? 0.25f : 0.75f;
    } else if (dz == 0.0f) {
        heading = dx >= 0.0f ? 0.0f : 0.5f;
    } else {
        heading = func_0002d3e0(dz, dx) / *divisor;
    }
    heading -= current->angle;
    if (heading < 0.0f) {
        do {
            heading += 1.0f;
        } while (heading < 0.0f);
    }
    while (heading >= 1.0f) {
        heading -= 1.0f;
    }
    side->angle = heading;
}

/*
 * Refresh support, camp and displacement bits on side while preserving terrain flag
 * 0x08. On success distance_buf supplies the formation error normalized by 0.8. Failure
 * clears support and distance.
 */
static inline void set_clash_side_flags(BattleSideSource *side, MapUnit *current, float *distance_buf)
{
    /*
     * stage_check_active_legion_support requires a nonzero formation and excludes the
     * lead itself. Slots 1 and 2 must be within 1.04 of the lead. Slots 3 and 4 must
     * meet the same limit along both links via 1 and 2 respectively.
     */
    if (stage_check_active_legion_support(current, distance_buf)) {
        side->flags |= 1;
        side->distance = *distance_buf;
    } else {
        side->distance = 0.0f;
        side->flags &= ~1;
    }
    /* Mirror unit masks 0x20000 and 0x1000 into side masks 0x02 and 0x04. */
    if (current->flags & MAP_UNIT_FLAG_CLASH_ALT) {
        side->flags |= 2;
    } else {
        side->flags &= ~2;
    }
    if (current->flags & MAP_UNIT_FLAG_NO_DORMANT) {
        side->flags |= 4;
    } else {
        side->flags &= ~4;
    }
}

/*
 * Set both clash marks on the second unit. ESET Section 3 kind 21 consumes the high
 * bit. Kind 26 consumes 0x01000000 when func_801DD2B0 succeeds.
 */
static inline void mark_second_unit(MapUnit *unit)
{
    u32 flags = unit->flags;

    flags |= MAP_UNIT_FLAG_CLASH_MARK_LO;
    flags |= MAP_UNIT_FLAG_CLASH_MARK_HI;
    unit->flags = flags;
}

/*
 * Pack the encounter selected by first_index and second_index. A second value at least
 * 0x100 encodes a special encounter by its low byte. Only the first side then supplies
 * map position and support. Clear the prior results after writing the descriptor.
 */
void stage_prepare_battle_clash(s32 first_index, s32 second_index)
{
    float distance;
    u8 use_second;
    int special;
    MapUnit *second;
    MapUnit *first;
    BattleClashDescriptor *clash;
    BattleSideSource *first_side;
    BattleSideSource *second_side;
    u8 *map;
    u16 *terrain_row;
    u8 tile;
    u32 tile_index;
    int location;
    int missing;
    u8 *terrain_selector;

    second = D_801F0D28;
    /*
     * For the rolled path in func_0013C060, random % 72000 must be at most 10, or 50
     * with flag 0x11. Candidate squads need ACTIVE, WAKEABLE and MOVING with camp clear
     * and no pending requests. Equipment 0xF2 doubles the tile weight for the next
     * roll. A nonzero encounter byte is passed with 0x100 added.
     */
    special = second_index >= 256;
    first = g_map_unit_ptrs[first_index];
    use_second = 0;
    missing = -1;
    if (!special) {
        second = g_map_unit_ptrs[second_index];
        location = first->location;
        /* Retail prepares the location comparison even though both arms set the same flags. */
        if (location == missing) {
            mark_second_unit(second);
        } else {
            mark_second_unit(second);
        }
        if (location != missing) {
            location = first->location;
        }
    }
    /*
     * This mark uses the squad ID even when the second argument encodes a special
     * encounter.
     */
    if (first->squad_index >= 30) {
        first->flags |= MAP_UNIT_FLAG_CLASH_MARK_LO;
    }

    clash = &g_battle_clash_descriptor;
    first_side = &clash->side0;
    second_side = &clash->side1;
    clash->flags = 1;
    if (special) {
        clash->flags |= 0x40;
    }

    /* Retail indexes the 4-byte map pointer table at (&D_800E7AC3 - 0x33) via D_800E7AC3. */
    terrain_selector = &D_800E7AC3;
    terrain_selector -= (s32)*terrain_selector * -4;
    map = *(u8 **)(terrain_selector - 0x33);
    /*
     * Always use the first squad's movement type for passability, even on the other
     * squad's tile.
     */
    terrain_row = D_801F36D8[first->unit_kind];
    if (!special) {
        /*
         * Prefer the second side without a route or points, then the first in that
         * condition. OR the defense flag into that side. Two populated routes select
         * the second tile without adding a flag. This code leaves any prior 0x08 set.
         */
        if (!(second->flags & 2) || !second->field_20) {
            tile = map[second->map_cell];
            D_801976E9 |= 8;
            use_second = 1;
        } else if (!(first->flags & 2) || !first->field_20) {
            tile = map[first->map_cell];
            D_801976DD |= 8;
        } else {
            tile = map[second->map_cell];
            use_second = 1;
        }
    } else {
        tile = map[first->map_cell];
    }

    tile_index = tile;
    /*
     * Cost 0xFFFF bypasses both region and site encoding and falls back to terrain 11
     * or 3. Otherwise the first unit's special region check takes priority over either
     * location.
     */
    if (terrain_row[tile_index] != 0xffff) {
        if (func_0013A268(first->pos[0], first->pos[2])) {
            clash->terrain = 100;
        } else if (use_second) {
            if (second->location == -1) {
                /*
                 * Without a site, tiles 15 and 19 also use the fallback. Keep both
                 * sides' substitutions in sync.
                 */
                if (tile_index != 15 && tile_index != 19) {
                    clash->terrain = tile;
                } else {
                    clash->terrain = func_801DD208() ? 11 : 3;
                }
            } else {
                /*
                 * Site indices carry 0x80. Battle defense treats them as terrain 15 and
                 * checks side flag 0x08 for the separate +3 term on effective terrain
                 * 15 or 19.
                 */
                clash->terrain = second->location | 128;
            }
        } else {
            if (first->location == -1) {
                if (tile_index != 15 && tile_index != 19) {
                    clash->terrain = tile;
                } else {
                    clash->terrain = func_801DD208() ? 11 : 3;
                }
            } else {
                clash->terrain = first->location | 128;
            }
        }
    } else {
        clash->terrain = func_801DD208() ? 11 : 3;
    }

    clash->hour = g_stage_clock_hour;
    if (!special) {
        second_side->squad_index = second_index;
        set_clash_side_angle(second_side, first, second, &D_801EE3B8);
        set_clash_side_flags(second_side, second, &distance);
    } else {
        /*
         * Only the ID byte is assigned for this side. No second angle or support is
         * computed.
         */
        second_side->squad_index = second_index;
    }
    first_side->squad_index = first_index;
    if (!special) {
        set_clash_side_angle(first_side, second, first, &D_801EE3C0);
    } else {
        first_side->angle = 0;
    }
    set_clash_side_flags(first_side, first, &distance);
    func_80093380(&D_80193670, 4);
}

/* === Pursuit cleanup and displacement === */
/*
 * Drop acquired targets pointing to unit and release those paths. A player unit
 * searches nonplayer slots 30 through 49. Other units search all player slots. Cancel
 * only the first matching timed event.
 */
void map_unit_clear_opposing_pursuit_and_event_slot(RuntimeUnit *unit)
{
    s32 first = 0;
    s32 index;
    /* Selecting both bounds retains the observed register loop limit. */
    s32 limit;
    if (((MapUnit *)unit)->flags & 8) {
        first = 30;
        limit = 50;
    } else {
        limit = 50;
    }

    for (index = first; index < limit; index++) {
        MapUnit *other = g_map_unit_ptrs[index];
        if (first != 0) {
            if (other->flags & MAP_UNIT_FLAG_PLAYER)
                continue;
        } else if (!(other->flags & MAP_UNIT_FLAG_PLAYER)) {
            continue;
        }
        /*
         * Compare the acquired target at +0x84, leaving the explicit order at +0x80
         * intact.
         */
        if ((s32)other->words_7c[2] == ((MapUnit *)unit)->squad_index) {
            other->words_7c[2] = -1;
            func_001072B8(other);
        }
    }

    /* The signed entry comparison preserves the observed -1 sentinel. */
    for (index = 0; index < 8; index++) {
        if (D_801F1039[index] == ((MapUnit *)unit)->squad_index)
            break;
    }
    if (index != 8) {
        /*
         * Free the owner slot, set the timer to 0xFFFF and clear the saved region byte.
         */
        D_801F1039[index] = -1;
        D_801F1042[index] = 0xFFFF;
        D_801F1052[index] = 0;
    }
}

/*
 * Handle a surviving first unit and defeated second unit. Clear the paired pending bit
 * if first still holds it. Test the survivor's final order on its legion lead when
 * grouped.
 */
static void func_00118E44(RuntimeUnit *first, RuntimeUnit *second)
{
    MapUnit *selected;
    s32 mask;

    func_801B2D2C(second);
    mask = ~0x10;
    ((MapUnit *)second)->flags &= mask;
    func_800EA604(&D_800EB1F0, 0x289);
    func_801C45CC(second);
    func_801D6218(second);
    if (((MapUnit *)first)->word_78 & 0x10) {
        ((MapUnit *)first)->word_78 &= mask;
        ((MapUnit *)second)->word_78 &= mask;
    }
    if (!(((MapUnit *)first)->flags & 0x40)) {
        /*
         * Mask 0x204 selects a unit target without the site flag. Reaching the last
         * point for this opponent queues 0x80 and resets the route.
         */
        if ((((MapUnit *)first)->flags & 0x204) == 4 &&
            (s32)((MapUnit *)first)->word_24 == ((MapUnit *)first)->field_20 &&
            (s32)((MapUnit *)first)->words_7c[1] == D_801F0E04) {
            ((MapUnit *)first)->word_78 |= 0x80;
            func_801B2D2C(first);
        }
        else if (((MapUnit *)first)->bytes_90[1] == 1) {
            /*
             * A solo pursuit in mode 1 drops the acquired target when the explicit
             * order test fails.
             */
            func_801B2B78(first);
            ((MapUnit *)first)->words_7c[2] = -1;
        }
    } else {
        selected = g_map_unit_ptrs[D_801969BA[func_801DA228(first)][0]];
        if ((selected->flags & 0x204) == 4 &&
            (s32)selected->word_24 == selected->field_20 &&
            (s32)selected->words_7c[1] == D_801F0E04) {
            selected->word_78 |= 0x80;
            func_801B2D2C((RuntimeUnit *)selected);
        }
    }
}

/* Start one sided pushback of side 1. Mode zero displaces the second argument. */
void stage_begin_clash_pushback_side1(void)
{
    D_801D2A14(D_801F0E00, D_801F0E04, 0);
}

/*
 * Reset u's route, clear wakeability and remove opposing references before defeat
 * cleanup.
 */
void stage_defeat_clash_unit(struct RuntimeUnit *u)
{
    D_801B2D2C(u);
    *(u32 *)u &= ~0x10;
    D_800EA604(&D_800EB1F0, 0x289);
    map_unit_clear_opposing_pursuit_and_event_slot(u);
    map_unit_defeat_and_cleanup(u);
}

/* Reverse the stored indices to displace side 0 alone. */
void stage_begin_clash_pushback_side0(void)
{
    D_801D2A14(D_801F0E04, D_801F0E00, 0);
}

/* Use mode 1 to split the pushback distance between both sides. */
void stage_begin_clash_pushback_both_sides(void)
{
    D_801D2A14(D_801F0E00, D_801F0E04, 1);
}

/* Remove a then b with the same reference cleanup and one sound request for the pair. */
void stage_defeat_both_clash_units(struct RuntimeUnit *a, struct RuntimeUnit *b)
{
    D_801B2D2C(a);
    *(u32 *)a &= ~0x10;
    map_unit_clear_opposing_pursuit_and_event_slot(a);
    map_unit_defeat_and_cleanup(a);
    D_801B2D2C(b);
    *(u32 *)b &= ~0x10;
    D_800EA604(&D_800EB1F0, 0x289);
    map_unit_clear_opposing_pursuit_and_event_slot(b);
    map_unit_defeat_and_cleanup(b);
}

/* === Roster and legion consequences === */
/*
 * Return true only when squad id's first member has zero HP and the selected result
 * byte has mask 2. A nonzero side selects D_80193673. This lookup assumes a character
 * ID and uses the scenario table for squads from 30 onward.
 */
s32 stage_clash_first_member_zero_hp_with_side_flag_2(s32 id, u8 side)
{
    s32 c = D_801971F2[id][0];
    s32 r;
    u8 f;
    if (id >= 30) {
        r = D_80195560_copy[c].hp == 0;
    } else {
        r = D_80193BC0_copy[c].record.hp == 0;
    }
    if (r) {
        if (side) {
            f = D_80193673 & 2;
        } else {
            f = D_80193672 & 2;
        }
        r &= -(f != 0);
    }
    return r;
}

/*
 * Remove dead soldier IDs from source_index, reconcile the anchor's follower capacity
 * and discard excess items. Squad flag 0x80 selects the scenario pool and skips player
 * inventory decrements.
 */
static void func_001191CC(s32 source_index)
{
    /* A named base retains the native base-before-scaled-index construction. */
    MapUnit **owners = g_map_unit_ptrs;
    MapUnit **owner = (MapUnit **)(source_index * 4 + (u32)owners);
    u8 *rows = (u8 *)D_801969BA;
    /* D_801971F2 points at members[0] within the first 25 byte SquadRecord. */
    s32 source_offset = source_index * 25;
    u8 *members = (u8 *)D_801971F2 + source_offset;
    u8 *cursor;
    s32 member_index;
    MapUnit *unit;

    /* KMC transforms this fixed index loop into the observed pointer scan.
     * A hand-written pointer do/while changes the saved-register allocation. */
    for (member_index = 0; member_index < 5; ++member_index) {
        s32 member;
        cursor = members + member_index;
        member = *cursor;
        /* Combining these guards with && emits a different predicate. */
        if (member != 0) {
            if (member >= 100) {
                BattleSoldierPool *table = &g_player_soldier_pool;
                u32 scaled_member;
                if (D_801971F1[source_offset] & 0x80)
                    table = &g_scenario_soldier_pool;
                /* Retain a named scale for the native add operand order. */
                scaled_member = member * 2;
                /*
                 * Pool HP starts at +4. The offset 2 * member - 0xC4 is 4 + 2 * (member
                 * - 100).
                 */
                if (*(u16 *)((u32)table + scaled_member - 0xC4) == 0) {
                    *cursor = 0;
                    unit = *owner;
                    if (((MapUnit *)unit)->flags & 0x80) {
                        s32 row = func_0012E968(unit);
                        s32 present = 0;
                        s32 high_members = 0;
                        u8 *other = members + 1;
                        u8 *slot = (u8 *)(row * 11 + (u32)rows) + 1;
                        u8 *limit = members + 5;
                        /*
                         * After each loss, compare occupied legion slots 1 through 4
                         * with soldier IDs in member slots 1 through 4. Later dead
                         * soldiers can still be present on this pass.
                         */
                        do {
                            present += *slot != 0xFF;
                            high_members += *other >= 100;
                            ++other;
                            ++slot;
                        } while ((s32)other < (s32)limit);
                        if (high_members < present) {
                            /*
                             * A player queues a trim unless leave or disband is already
                             * pending. Nonplayer anchors trim immediately.
                             */
                            if (((MapUnit *)unit)->flags & 8) {
                                u32 flags = ((MapUnit *)unit)->word_78;
                                if (!(flags & 0x8000))
                                    ((MapUnit *)unit)->word_78 = flags | 0x40000;
                            } else {
                                map_unit_trim_legion_to_soldier_capacity((struct DeploymentUnit *)unit);
                            }
                        }
                    }
                }
            }
        }
    }

    {
        s32 offset = source_index * 25;
        if (!(D_801971F1[offset] & 0x80)) {
            /*
             * Capacity is the first item slot to discard. The ten slots begin at squad
             * offset +0x0D.
             */
            s32 count = (u16)stage_map_calc_squad_item_capacity((u8)source_index);
            if (count < 10) {
                u8 *base = D_801971FD + offset;
                u8 *item = (u8 *)(count + (u32)base);
                u8 *end = base + 10;
                /* The explicit back edge keeps the table address local to
                 * each iteration across the query call. */
next_item:
                {
                    u32 id = *item;
                    if (id != 0) {
                        /*
                         * A nonempty excess item decrements the inventory count byte
                         * without a zero check.
                         */
                        u16 index = func_8016B738(id);
                        /* Existing aliases name byte02 of one four-byte row.
                         * Separate spellings retain native load/store addresses. */
                        g_item_inventory[index * 4 + 2] = D_80193AC2[index * 4] - 1;
                        *item = 0;
                    }
                    ++item;
                }
                if ((s32)item < (s32)end)
                    goto next_item;
            }
        } else {
            s32 count = (u16)stage_map_calc_squad_item_capacity((u8)source_index);
            if (count < 10) {
                u8 *base = D_801971FD + offset;
                u8 *item = (u8 *)(count + (u32)base);
                u8 *end = base + 10;
                do {
                    *item++ = 0;
                } while ((s32)item < (s32)end);
            }
        }
    }
}

/*
 * End camp for unit or every occupied squad in its legion, regardless of which member
 * participated.
 */
static __inline__ void clear_field_20000(RuntimeUnit *unit)
{
    if (((MapUnit *)unit)->flags & 0x40) {
        s32 row = func_0012E968(unit);
        u32 sentinel = 0xFF;
        RuntimeUnit **owners = (RuntimeUnit **)g_map_unit_ptrs;
        u32 mask = ~0x20000U;
        u8 *cursor = D_801969BA[row];
        u8 *end = cursor + 5;
        for (;;) {
            u32 source_index = *cursor;
            if (source_index != sentinel) {
                RuntimeUnit *member = owners[source_index];
                ((MapUnit *)member)->flags &= mask;
            }
            ++cursor;
            if ((s32)cursor >= (s32)end)
                break;
        }
    } else {
        ((MapUnit *)unit)->flags &= ~0x20000U;
    }
}

/*
 * Refresh unit movement from its squad and update the legion movement row when grouped.
 * Store 11 minus the occupied squad count in its final byte.
 */
static __inline__ void refresh_metadata(RuntimeUnit *unit)
{
    u8 value = stage_squad_get_movement_type((u8 *)&g_squad_records[((MapUnit *)unit)->squad_index]);
    D_80197208[((MapUnit *)unit)->squad_index][0] = value;
    value = D_80197208[((MapUnit *)unit)->squad_index][0];
    ((MapUnit *)unit)->unit_kind = value;
    if (((MapUnit *)unit)->flags & 0x40) {
        s32 row = func_0012E968(unit);
        D_801969C1[row][0] = stage_legion_get_movement_type((u8 *)&g_legion_records[row]);
        /*
         * Legion movement in mode zero scales cost by 10 / (11 - count) before capping
         * it at 30.
         */
        D_801969C2[row][0] = 11 - map_unit_count_legion_squads(unit);
    }
}

/* === Return from battle === */
/*
 * Apply the descriptor and both result bytes to the map. Resolve survival before
 * pushback, then process first member events, soldier capacity, movement and stage
 * overrides. Return one for additional first side handling by the caller, which resets
 * the route and can show a dialog. Mission checks run separately in func_001390F0.
 */
s32 func_00119454(void)
{
    s32 primary_result = 0;
    s32 separate_mode = 0;
    s32 index = 0;
    s32 result;
    s32 first_index, second_index;
    RuntimeUnit *first_unit;
    /* Both interfaces receive the same aligned unit-bank record. */
    void *second_unit;
    s32 secondary_result;
    s32 primary_filter, secondary_filter;
    u8 first_state;
    s32 second_state;
    u32 timer_fill = 0xA8;
    u16 *timers = D_801F1060;
    s32 bits = D_801939CC;
    /* Seed a zero timer with 168 only when the corresponding bit is clear. */
    for (; index < 6; ++index) {
        if (!((bits >> index) & 1)) {
            if (*timers == 0)
                *timers = timer_fill;
        }
        ++timers;
    }
    {
        BattleClashDescriptor *mode_flags = &g_battle_clash_descriptor;
    /* KMC barrier: preserves register allocation weight for separate_mode. */
    do {
        if (mode_flags->flags & 0x40)
            separate_mode = 1;
    } while (0);
    /*
     * Consume descriptor bit 0x20 into stage flag 0x24. Its absence also releases
     * pause.
     */
    if (mode_flags->flags & 0x20) {
        func_80186190(0x24, 1);
        mode_flags->flags &= 0xDF;
    } else {
        func_80186190(0x24, 0);
        D_801F365D &= 0xFD;
    }
    }
    /* Preserve the observed first/second snapshot read order with the pinned compiler. */
    first_index = D_801F0E00;
    second_index = D_801F0E04;
    second_unit = D_801F0D28;
    result = 0;
    first_unit = (RuntimeUnit *)g_map_unit_ptrs[first_index];
    if (!separate_mode)
        second_unit = g_map_unit_ptrs[second_index];
    /*
     * These four stages can report source 30 for a clash started against 31. Retire
     * slot 31, redirect its explicit attackers and activate 30 at ESET node 1.
     */
    if (D_8018F481 == 0x27 || ((D_8018F481 == 0x2F) | (D_8018F481 == 0x3C)) ||
        D_8018F481 == 0x36)
        primary_result = 1;
    if ((u8)primary_result) {
        s32 index_matches = second_index == 0x1F;
        s32 source_matches = g_battle_side1_source.squad_index == 0x1E;
        source_matches &= index_matches;
        if (source_matches) {
            second_unit = D_801F0D28;
            second_index = 0x1E;
            D_801F0E04 = second_index;
            func_0010746C(D_801F0D2C);
            *(u32 *)D_801F0D2C &= ~1U;
            func_801F69FC(D_801F0D2C);
            map_unit_clear_opposing_pursuit_and_event_slot(D_801F0D2C);
            for (index = 0; index < 30; ++index) {
                RuntimeUnit *unit = (RuntimeUnit *)g_map_unit_ptrs[index];
                /*
                 * Require active, wakeable and explicitly targeted with no site bit.
                 * Tags at +0xBD through +0xBF encode 0x40 plus the target index.
                 */
                if ((((MapUnit *)unit)->flags & 0x215) == 0x15) {
                    if ((s32)((MapUnit *)unit)->words_7c[1] == 0x1F) {
                        s32 byte_index;
                        ((MapUnit *)unit)->words_7c[1] = 0x1E;
                        for (byte_index = 0; byte_index < 3; ++byte_index) {
                            if (((MapUnit *)unit)->bytes_bb[2 + byte_index] == 0x5F)
                                ((MapUnit *)unit)->bytes_bb[2 + byte_index] = 0x5E;
                        }
                    }
                }
            }
            map_unit_defeat_and_cleanup(D_801F0D2C);
            *(u32 *)second_unit |= 1;
            {
                u8 *flags = &D_801974DF;
                *flags |= 4;
            }
            ((MapUnit *)second_unit)->eset_node_id = 1;
            /*
             * Rebuild the low result bits from the replacement squad's first HP before
             * taking the snapshots below.
             */
            if (D_80195578[D_801971F2[second_index][0]][0]) {
                u8 *state = &D_80193672;
                *(u32 *)second_unit |= 0x01000000;
                *(u32 *)second_unit |= 0x80000000;
                *state &= 0xFE;
                D_80193673 = (D_80193673 | 1) & 0xFD;
            } else {
                u8 *state = &D_80193672;
                *state |= 1;
                D_80193673 = (D_80193673 & 0xFE) | 2;
            }
        }
    }
    first_state = D_80193672;
    second_state = D_80193673;
    primary_result = stage_squad_has_living_member(first_index);
    /*
     * Stage 0x3F overrides a failed first side survival check and restores the first
     * character.
     */
    if (primary_result == 0 && D_8018F481 == 0x3F) {
        u32 first = D_801971F2[first_index][0];
        primary_result = 1;
        /* Copy the first member's maximum HP into its current HP. */
        D_80193BD8[first][0] = D_80193BD6[first][0];
    }
    secondary_result = 0;
    if (!separate_mode) {
        secondary_result = stage_squad_has_living_member(second_index);
        /*
         * On 0x3B, squads 31 through 34 lose every remaining member if the first has
         * zero HP and side 1 result mask 2 is set.
         */
        if (secondary_result && D_8018F481 == 0x3B && (u32)(second_index - 31) < 4) {
            u32 first = D_801971F2[second_index][0];
            s32 missing;
            if (second_index >= 30)
                missing = D_80195578[first][0] == 0;
            else
                missing = D_80193BD8[first][0] == 0;
            if (missing) {
                missing &= -((D_80193673 & 2) != 0);
                if (missing) {
                    u16 *extra = D_8019532C;
                    u8 *cursor = D_801971F2[second_index];
                    u8 *end = cursor + 5;
                    do {
                        s32 member = *cursor;
                        if (member != 0) {
                            if (member < 100)
                                D_80195578[member][0] = 0;
                            else
                                extra[member] = 0;
                        }
                        ++cursor;
                    } while ((s32)cursor < (s32)end);
                    secondary_result = 0;
                }
            }
        }
    }
    /*
     * Charge 90 to the fatigue accumulator of each mapped participant. Camp ends across
     * each group. Character fatigue is updated separately by stage_unit_tick_fatigue.
     */
    ((MapUnit *)first_unit)->half_b6 += 90;
    clear_field_20000(first_unit);
    if (!separate_mode) {
        ((MapUnit *)second_unit)->half_b6 += 90;
        clear_field_20000(second_unit);
    }
    primary_filter = stage_squad_all_living_members_petrified(first_index);
    if (!separate_mode)
        secondary_filter = stage_squad_all_living_members_petrified(second_index);
    else
        secondary_filter = 0;
    /*
     * The filter also succeeds for an empty squad. Below 30, side 0 keeps its survival
     * result and nonzero slots gain 0x200000. Higher slots and side 1 lose survival
     * when filtered.
     */
    if (primary_filter) {
        if (first_index < 30) {
            if (first_index != 0)
                ((MapUnit *)first_unit)->flags |= 0x00200000;
        } else {
            primary_filter = 0;
            primary_result = 0;
        }
    }
    secondary_result &= -(secondary_filter == 0);
    /* Descriptor bit 0x40 leaves no ordinary second squad to defeat or push back. */
    if (separate_mode) {
        if (primary_result == 0) {
            func_0010746C(first_unit);
            ((MapUnit *)first_unit)->flags &= ~0x10U;
            func_800EA604(&D_800EB1F0, 0x289);
            map_unit_clear_opposing_pursuit_and_event_slot(first_unit);
            map_unit_defeat_and_cleanup(first_unit);
        } else if (primary_filter) {
            if (first_index != 0)
                ((MapUnit *)first_unit)->flags |= 0x00200000;
        }
    } else {
        /*
         * With two survivors, equal low result bits split a distance of 1.5 *
         * D_801F3A38. If only one bit is set, the opposite side takes the full
         * distance. With fewer survivors the same defeat cases recur for each bit
         * combination.
         */
        if (first_state & 1) {
            if (second_state & 1) {
                if ((primary_result != 0) & (secondary_result != 0))
                    goto paired_mode_one;
                if (primary_result)
                    goto transfer_pair;
                if (secondary_result) {
                    func_0010746C(first_unit);
            ((MapUnit *)first_unit)->flags &= ~0x10U;
            func_800EA604(&D_800EB1F0, 0x289);
            map_unit_clear_opposing_pursuit_and_event_slot(first_unit);
                    map_unit_defeat_and_cleanup(first_unit);
            goto after_actions;
                }
                goto reset_both;
            } else {
                if ((primary_result != 0) & (secondary_result != 0)) {
                    s32 a = D_801F0E00;
                    s32 b = D_801F0E04;
                    func_00127154(a, b, 0);
                    goto after_actions;
                }
                if (primary_result)
                    goto transfer_pair;
                if (secondary_result) {
                    func_0010746C(first_unit);
            ((MapUnit *)first_unit)->flags &= ~0x10U;
            func_800EA604(&D_800EB1F0, 0x289);
            map_unit_clear_opposing_pursuit_and_event_slot(first_unit);
                    map_unit_defeat_and_cleanup(first_unit);
            goto after_actions;
                }
                goto reset_both;
            }
        } else if (second_state & 1) {
            if ((primary_result != 0) & (secondary_result != 0)) {
                func_00127154(D_801F0E04, D_801F0E00, 0);
                goto after_actions;
            }
            if (primary_result)
                goto transfer_pair;
            if (secondary_result) {
                func_0010746C(first_unit);
            ((MapUnit *)first_unit)->flags &= ~0x10U;
            func_800EA604(&D_800EB1F0, 0x289);
            map_unit_clear_opposing_pursuit_and_event_slot(first_unit);
                map_unit_defeat_and_cleanup(first_unit);
            goto after_actions;
            }
            goto reset_both;
        } else {
            if ((primary_result != 0) & (secondary_result != 0)) {
paired_mode_one:
                func_00127154(D_801F0E00, D_801F0E04, 1);
                goto after_actions;
            }
            if (primary_result) {
transfer_pair:
                func_00118E44(first_unit, second_unit);
                goto after_actions;
            }
            if (secondary_result) {
                func_0010746C(first_unit);
            ((MapUnit *)first_unit)->flags &= ~0x10U;
            func_800EA604(&D_800EB1F0, 0x289);
            map_unit_clear_opposing_pursuit_and_event_slot(first_unit);
                map_unit_defeat_and_cleanup(first_unit);
            goto after_actions;
            }
reset_both:
            {
                u32 mask = ~0x10U;
                func_0010746C(first_unit);
                ((MapUnit *)first_unit)->flags &= mask;
                map_unit_clear_opposing_pursuit_and_event_slot(first_unit);
                map_unit_defeat_and_cleanup(first_unit);
                func_0010746C(second_unit);
                *(u32 *)second_unit &= mask;
                func_800EA604(&D_800EB1F0, 0x289);
                map_unit_clear_opposing_pursuit_and_event_slot(second_unit);
                map_unit_defeat_and_cleanup(second_unit);
            }
        }
    }
after_actions:
    /*
     * First side followup requires survival and a clear filter. Zero first HP needs
     * result mask 2. The petrification branch below needs mask 4 instead.
     */
    if ((primary_result != 0) & (primary_filter == 0)) {
        u32 first = D_801971F2[first_index][0];
        s32 missing;
        if (first_index >= 30)
            missing = D_80195578[first][0] == 0;
        else
            missing = D_80193BD8[first][0] == 0;
        if (missing) {
            missing &= -((D_80193672 & 2) != 0);
            if (missing) {
                result = 1;
                /*
                 * Legion members queue leave or disband. Solo squad zero suppresses the
                 * return, and stage 4 has an additional unit check. Each path cancels
                 * the first matching timed event.
                 */
                if (((MapUnit *)first_unit)->flags & 0x40) {
                    result = 0;
                    ((MapUnit *)first_unit)->word_78 |= 0x8000;
                } else if (first_index == 0) {
                    result = 0;
                } else if (D_8018F481 == 4) {
                    result = func_801DD2B0(first_unit) == 0;
                }
                for (index = 0; index < 8; ++index) {
                    if (D_801F1039[index] == ((MapUnit *)first_unit)->squad_index)
                        break;
                }
                if (index != 8) {
                    D_801F1039[index] = -1;
                    D_801F1042[index] = 0xFFFF;
                    D_801F1052[index] = 0;
                }
                goto after_primary_adjustment;
            }
        }
    }
    if (primary_result) {
        if (func_0012DA9C(g_map_unit_ptrs[first_index]) && !primary_filter && (first_state & 4)) {
            result = 1;
            if (((MapUnit *)first_unit)->flags & 0x40) {
                result = 0;
                ((MapUnit *)first_unit)->word_78 |= 0x8000;
            } else if (first_index == 0) {
                result = 0;
            } else if (D_8018F481 == 4) {
                result = func_801DD2B0(first_unit) == 0;
            }
            for (index = 0; index < 8; ++index) {
                if (D_801F1039[index] == ((MapUnit *)first_unit)->squad_index)
                    break;
            }
            if (index != 8) {
                D_801F1039[index] = -1;
                D_801F1042[index] = 0xFFFF;
                D_801F1052[index] = 0;
            }
        } else if (primary_result) {
            RuntimeUnit **owner_base = (RuntimeUnit **)g_map_unit_ptrs;
            RuntimeUnit **owner;
            {
                u32 owner_offset = first_index * 4;
                owner = (RuntimeUnit **)(owner_offset + (u32)owner_base);
            }
            if (func_0012DA10(*owner)) {
                /*
                 * With a living first character free of petrification, result bit 8
                 * resets orders and saves the present position and cell as the
                 * destination.
                 */
                if (!func_0012DA9C(*owner) && (first_state & 8)) {
                    RuntimeUnit *unit = *owner;
                    u32 flags;
                    f32 x, y, z;
                    s32 value;
                    func_0010746C(unit);
                    flags = ((MapUnit *)unit)->flags;
                    x = ((MapUnit *)unit)->pos[0];
                    y = ((MapUnit *)unit)->pos[1];
                    z = ((MapUnit *)unit)->pos[2];
                    value = ((MapUnit *)unit)->map_cell;
                    ((MapUnit *)unit)->words_7c[1] = -1;
                    ((MapUnit *)unit)->words_7c[2] = -1;
                    ((MapUnit *)unit)->bytes_90[2] = 0;
                    ((MapUnit *)unit)->bytes_90[1] = 0;
                    ((MapUnit *)unit)->flags = (flags | 0x800000) & ~0x2000U;
                    ((MapUnit *)unit)->dest_pos[0] = x;
                    ((MapUnit *)unit)->dest_pos[1] = y;
                    ((MapUnit *)unit)->dest_pos[2] = z;
                    ((MapUnit *)unit)->home_tile = value;
                }
            }
        }
    }
after_primary_adjustment:
    if ((separate_mode == 0) & (secondary_result != 0)) {
        u32 first = D_801971F2[second_index][0];
        s32 missing;
        if (second_index >= 30)
            missing = D_80195578[first][0] == 0;
        else
            missing = D_80193BD8[first][0] == 0;
        if (missing)
            missing &= -((D_80193673 & 2) != 0);
        /*
         * Side 1 leaves or disbands immediately. Petrification alone suffices here. The
         * node reset is skipped while pushback bit 0x1000 is set.
         */
        if (missing || func_0012DA9C(second_unit)) {
            map_unit_leave_or_disband_legion(second_unit);
            if (!(*(u32 *)second_unit & 0x1000))
                map_unit_reset_to_node_1_if_first_member_unavailable(second_unit);
        }
    }
    {
        u32 first = D_801971F2[first_index][0];
        s32 missing;
        if (first_index >= 30)
            missing = D_80195578[first][0] == 0;
        else
            missing = D_80193BD8[first][0] == 0;
        if (missing) {
            missing &= -((D_80193672 & 2) != 0);
            if (missing) {
                /* First member loss with mask 2 releases pause for squad zero. */
                if (first_index == 0)
                    D_801F365D &= 0xFD;
            }
        }
    }
    /*
     * Reconcile each mapped roster even after defeat. Only active, wakeable units
     * refresh movement metadata.
     */
    func_001191CC(first_index);
    if (!separate_mode)
        func_001191CC(second_index);
    if ((((MapUnit *)first_unit)->flags & 0x11) == 0x11)
        refresh_metadata(first_unit);
    if (!separate_mode) {
        u32 flags = *(u32 *)second_unit;
        if (flags & 1) {
            if (flags & 0x10)
                refresh_metadata(second_unit);
        }
    }
    /*
     * On stages 0x2D and 0x2E, losing wakeability on second squad 30 selects site 5
     * only if 31 is neither active nor wakeable. Reverse the squads for site 6. The
     * mission boss check separately tests wakeability on both.
     */
    if ((u32)(D_8018F481 - 45) < 2) {
        s32 selector = 0;
        if (!separate_mode && !(*(u32 *)second_unit & 0x10) &&
            ((MapUnit *)second_unit)->squad_index == 30) {
            selector = -((*(u32 *)D_801F0D2C & 0x11) == 0) & 5;
        } else if (!separate_mode && !(*(u32 *)second_unit & 0x10) &&
                   ((MapUnit *)second_unit)->squad_index == 31) {
            if (!(D_801F0D28->flags & 0x11))
                selector = 6;
        }
        if (selector) {
            u16 flags;
            D_801F365D &= 0xFD;
            flags = g_stage_site_records[selector].flags;
            /*
             * This transfer updates ownership before scoring with the first squad
             * index. It bypasses the ordinary contest radius.
             */
            g_stage_site_records[selector].flags = (flags & 0xFFFB) | 2;
            func_0012FBB8(first_index, selector);
        }
    } else if (!separate_mode && !(*(u32 *)second_unit & 0x10) &&
               ((MapUnit *)second_unit)->squad_index == 30) {
        D_801F365D &= 0xFD;
    }
    /* KMC barrier: preserves register allocation weight for separate_mode. */
    do {
    /*
     * On stage 0x0D a marked second squad 0x24 can set flags 0x26 and 0x25 once while
     * 0x26 is clear.
     */
    if (!func_80186210(0x26)) {
        s32 mode_matches = separate_mode == 0;
        s32 context_matches = D_8018F481 == 0xD;
        context_matches &= mode_matches;
        if (context_matches) {
            if (((MapUnit *)second_unit)->squad_index == 0x24) {
                if (*(u32 *)second_unit & 0x01000000) {
                    func_80186190(0x26, 1);
                    func_80186190(0x25, 1);
                }
            }
        }
    }
    } while (0);
    return result;
}
