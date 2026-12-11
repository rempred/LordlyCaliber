#include "common/types.h"
#include "game/army_records.h"
#include "game/stage_map_requests.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_site.h"
#include "game/runtime_unit_source.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"
#include "game/sound_channel_services.h"

typedef float f32;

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
} MapUnit;

typedef struct { u8 pad00[0x1C]; u16 flags; u8 pad1E[6]; } MapSite;
typedef struct { s32 active, unit_index, target; } MapRequest;

extern MapUnit *g_map_unit_ptrs[];
extern MapSite D_801951B0[];
typedef struct { s32 state; s32 pad04[6]; MapRequest request; } MapState;
extern MapState D_801F0DE0;
extern s32 D_801F3658, g_map_unit_active_count;
extern void *D_8018F58C;
extern u8 D_800E9C16[];
extern u8 D_801F365D, D_801F3674;
extern s8 D_801F3680;
extern s16 D_801F36D0;
extern struct { void *primary; MapSite *secondary; } D_8018F500;
extern f32 D_801F3A38;
extern const double D_801EE3A0;
extern const double D_801EE3A8;
extern SoundChannel D_800EB1F0;
extern s32 func_0004813C(s32);
extern s32 func_0005c110(s32);
extern void func_00118644(u8, s32);
struct DeploymentUnit;
extern void map_unit_leave_or_disband_legion(struct DeploymentUnit *);
extern void map_unit_trim_legion_to_soldier_capacity(struct DeploymentUnit *);
extern s32 func_0012FBB8(s32, s32);
extern void stage_site_penalize_chaos_frame(s32);
extern void func_00131050(void);
extern void func_0013A3D8(MapUnit *, s32);
extern void func_0015DF10(u32);
extern s32 func_801DD2B0(void *);

#define MAP_MODE D_800E9C16[0]
#define START_REQUEST(index) (D_801F0DE0.request.active = 1, D_801F0DE0.request.unit_index = (index))
#define SHOW_REQUEST(subject, id) func_0010D484((subject)->x, (subject)->y, (subject)->z, D_8018F58C, (id))
#define SQUARE(n) ((n) * (n))
#define DISTANCE_SQ(unit, x0, z0) (SQUARE((unit)->x - (x0)) + SQUARE((unit)->z - (z0)))

/* Keep the completion in each mode path. KMC then annuls the mask load
 * in the delay slot when the mode-1 updates run. */
static inline void finish_pending_02000000(MapUnit *unit)
{
    unit->pending &= ~0x02000000;
    if (!func_0012DA10(unit) || func_0012DA9C(unit)) {
        unit->flags |= 0x02000000;
    }
}

void func_001172B0(void)
{
    s32 nearby_index;
    s32 unit_index, other_index, handled = 0;
    MapUnit *unit, *other;
    float dx, dz, distance_sq;
    f32 point[3], radius;

    /* Service at most one pending request from the first scan. */
    for (unit_index = 0; unit_index < g_map_unit_active_count; unit_index++) {
        unit = g_map_unit_ptrs[unit_index];
        if (!(unit->flags & 8)) {
            continue;
        }
        if ((unit->flags & 0x11) != 0x11) {
            unit->pending = 0;
            continue;
        }
        if (!(unit->flags & 0x20)) {
            continue;
        }
        if ((unit->flags & 0x201020) == 0x200020 && !D_801F0DE0.request.active) {
            if (MAP_MODE == 1 || MAP_MODE == 2) {
                D_801F0DE0.state = 9;
                D_801F365D |= 1;
                D_8018F500.primary = func_0012E7E8(unit);
                D_801F3680 = 5;
                D_801F36D0 = 0x1A;
                D_801F3674 = 2;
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
            if (MAP_MODE == 2) {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0x22);
            } else {
                if (MAP_MODE == 1) {
                    D_801F0DE0.state = 9;
                    D_801F365D |= 1;
                    if (unit->flags & 0x80) {
                        if (func_0012DA9C(unit) == 0)
                            D_801F36D0 = 0x17;
                        else
                            D_801F36D0 = 0x7B;
                    } else {
                        D_801F36D0 = 0x1F;
                    }
                    D_8018F500.primary = func_0012E7E8(g_map_unit_ptrs[g_legion_records[func_0012E968(unit)].squads[0]]);
                    D_801F3674 = 2;
                    D_801F3680 = -1;
                }
                unit->pending &= ~0x8000;
                map_unit_leave_or_disband_legion((struct DeploymentUnit *)unit);
            }
            handled = 1;
            break;
        } else if (unit->pending & 0x40000) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            if (MAP_MODE == 2) {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0x25);
            } else {
                if (MAP_MODE == 1) {
                    D_801F0DE0.state = 9;
                    D_801F36D0 = 0x1F;
                    D_801F365D |= 1;
                    D_8018F500.primary = func_0012E7E8(unit);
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
                    D_8018F500.primary = func_0012E7E8(unit);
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
                D_8018F500.primary = func_0012E7E8(unit);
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
            continue;
        } else if (unit->pending & 0x10) {
            if (D_801F0DE0.request.active) {
                continue;
            }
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
                    D_8018F500.primary = func_0012E7E8(unit);
                    D_801F3680 = 0xE;
                    D_801F3674 = 2;
                } else {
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
            if (MAP_MODE == 2) {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0xB);
            } else if (MAP_MODE == 1) {
                unit->pending &= ~1;
                D_801F3680 = -1;
                D_801F36D0 = 0x1C;
                D_801F0DE0.state = 9;
                D_801F3674 = 2;
                D_8018F500.primary = func_0012E7E8(unit);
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
            if (MAP_MODE == 2) {
                START_REQUEST(unit_index);
                SHOW_REQUEST(unit, 0x1E);
            } else {
                unit->pending &= ~0x2000;
                func_00131050();
                if (!(unit->flags & 0x40)) {
                    unit->flags |= 0x20000;
                    D_8018F500.primary = func_0012E7E8(unit);
                } else {
                    LegionRecord *row = &g_legion_records[func_0012E968(unit)];
                    s32 slot;
                    for (slot = 0; slot < 5; slot++) {
                        if (row->squads[slot] != 0xFF)
                            g_map_unit_ptrs[row->squads[slot]]->flags |= 0x20000;
                    }
                    D_8018F500.primary = func_0012E7E8(g_map_unit_ptrs[row->squads[0]]);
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
                unit->pending &= ~0x4000;
                D_8018F500.primary = func_0012E7E8(unit);
                func_00131050();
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
            if (unit->current_site != -1 && (D_801951B0[unit->current_site].flags & 2)) {
                unit->pending &= ~0x40;
                continue;
            }
            func_0012EA80(unit->target, point);
            for (nearby_index = 30; nearby_index < 50; nearby_index++) {
                other = g_map_unit_ptrs[nearby_index];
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
            if (MAP_MODE == 2 && !func_801DD2B0(unit)) {
                START_REQUEST(unit_index);
                D_801F0DE0.request.target = unit->target;
                SHOW_REQUEST(unit, 0x11);
            } else if (!MAP_MODE) {
                func_0012FBB8(unit_index, unit->target);
                unit->pending &= ~0x40;
                D_801951B0[unit->target].flags &= ~4;
                D_801951B0[unit->target].flags |= 2;
            } else {
                unit->pending &= ~0x40;
                D_8018F500.primary = func_0012E7E8(unit);
                D_8018F500.secondary = &D_801951B0[unit->target];
                if (D_801951B0[unit->target].flags & 4)
                    D_801F36D0 = 0;
                else
                    D_801F36D0 = 0x20;
                if (func_0012FBB8(unit_index, unit->target))
                    D_801F36D0 = 0x20;
                D_801F0DE0.state = 9;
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
            radius = D_801F3A38 / 2.0f;
            for (other_index = 30; other_index < 50; other_index++) {
                other = g_map_unit_ptrs[other_index];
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
                D_8018F500.primary = func_0012E7E8(unit);
                D_801F365D |= 1;
            } else {
                unit->pending &= ~2;
            }
            handled = 1;
            break;
        } else if (unit->pending & 0x80) {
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
                D_8018F500.primary = func_0012E7E8(unit);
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
                    D_8018F500.primary = func_0012E7E8(unit);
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
                    D_8018F500.primary = func_0012E7E8(unit);
                    D_801F365D |= 1;
                }
            }
            handled = 1;
            break;
        } else if (unit->pending & 0x400000) {
            if (D_801F0DE0.request.active) {
                continue;
            }
            START_REQUEST(unit_index);
            D_801F0DE0.request.target = unit->target;
            unit->pending &= ~0x400000;
            SHOW_REQUEST(unit, 0x2D);
            handled = 1;
            break;
        }
    }
    if (D_801F0DE0.state == 0 && D_801F0DE0.request.active == 0 && handled == 0) {
        for (unit_index = 30; unit_index < 50; unit_index++) {
            unit = g_map_unit_ptrs[unit_index];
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
                if (distance_sq < SQUARE(D_801F3A38 * D_801EE3A8)) {
                    /* Retail reuses the outer index for this search. */
                    for (unit_index = 0; unit_index < 30; unit_index++) {
                        other = g_map_unit_ptrs[unit_index];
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
