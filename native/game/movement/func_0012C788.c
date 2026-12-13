#include "movement_config.h"
extern int lc_movement_kind(unsigned int);
extern int lc_movement_rule(unsigned int, unsigned int);
extern int lc_movement_profile_selector(unsigned int, int);
extern unsigned char lc_movement_raw(int, int);
extern float lc_movement_factor(unsigned int, float, int);
#include "game/map_unit.h"
#include "game/ovl03_terrain_height.h"
#include "game/unit_cleanup.h"

typedef float f32;
typedef double f64;
#define FIELD(object, type, offset) (*(type *)((u8 *)(object) + (offset)))
extern u8 D_801F0D9C[];
extern f64 D_801EE868, D_801EE870;
extern void func_0011AB74(f32 value, MapUnit *unit, f32 *x, f32 *z);
extern f32 func_00106E48(MapUnit *unit, f32 x, f32 z);
extern f32 func_0002CB80(f32 x, f32 z);
extern f32 func_8009CFE0(f32 first, f32 second);
extern void func_00106CE0(f32 *current, f32 *target, f32 amount);
extern void *func_000016C4(void *pointer);
extern void func_0011B344(MapUnit *unit);
extern void func_00106F34(MapUnit *unit);
extern void func_00131828(MapUnit *unit);
extern s32 map_unit_is_valid_listed_target(MapUnit *unit, s32 index);

static inline f32 float_word(u32 word)
{
    union { u32 word; f32 value; } bits;
    bits.word = word;
    return bits.value;
}

static inline MapUnit *goal_view(MapUnit *unit, s32 index)
{
    return (MapUnit *)((u8 *)unit + index * 12);
}

static inline s32 point_index(f32 x, f32 z, u8 *bounds, f32 scale)
{
    f32 lowZ = FIELD(bounds, f32, 0);
    f32 gridZ = (z - lowZ) * scale / (FIELD(bounds, f32, 8) - lowZ);
    f32 lowX = FIELD(bounds, f32, -4);
    f32 gridX = (x - lowX) * scale / (FIELD(bounds, f32, 4) - lowX);
    return ((s32)gridZ << 6) + (s32)gridX;
}

/* D6FC and D170 supply four words. The first word goes directly to the
 * height callback; its byte-valued current callers do not prove a narrow
 * formal parameter. No residual interpolation/cleanup registers are inputs. */
void func_0012C788(s32 selector, MapUnit *unit, s32 context, s32 mode)
{
    f32 point[2];
    s32 finished = 0;
    void *record = FIELD(unit, void *, 0xA4);
    f32 oldX = unit->pos[0];
    f32 oldZ = unit->pos[2];
    u32 oldY = FIELD(unit, u32, 12);
    u32 oldProgress = 0;
    f32 dx, dz;
    f32 amount;

    if (record != 0) {
        oldProgress = FIELD(record, u32, 0x1C);
        func_0011AB74(float_word(oldProgress), unit, &point[0], &point[1]);
        {
            f32 height = func_801A63FC(selector, point[0], point[1]);
            f32 x = point[0];
            f32 z = point[1];
            unit->pos[1] = height;
            amount = func_00106E48(unit,
                unit->pos[0] = x,
                unit->pos[2] = z);
        }
        if (mode == 0)
            amount *= 10.0f / (11.0f - (f32)context);
        else
            amount = 0.9f;
        FIELD(record, f32, 0x1C) += FIELD(record, f32, 0x18) * lc_movement_factor(unit->unit_kind, amount, mode == 0) / 100.0f;
        if (1.0f <= FIELD(record, f32, 0x1C))
            finished = 1;
    } else {
        f32 distance;
        f32 minimumStep;
        union { u32 word; f32 value; } nextZ;
        dx = FIELD(goal_view(unit, FIELD(unit, s32, 0x24) - 1), f32, 0x28) - oldX;
        dz = FIELD(goal_view(unit, FIELD(unit, s32, 0x24) - 1), f32, 0x30) - oldZ;
        distance = func_0002CB80(dx, dz);
        minimumStep = 0.01171875f;
        amount = func_00106E48(unit, unit->pos[0], unit->pos[2]);
        if (mode == 0)
            amount *= 10.0f / (11.0f - (f32)context);
        else
            amount = 0.7f;
        if (minimumStep < distance) {
            f32 step = (minimumStep / distance) * lc_movement_factor(unit->unit_kind, amount, mode == 0) / 100.0f;
            if (step > 1.0f) step = 1.0f;
            dx *= step;
            dz *= step;
            unit->pos[0] += dx;
            nextZ.value = unit->pos[2] + dz;
            unit->pos[1] = func_801A63FC(selector, unit->pos[0],
                unit->pos[2] = nextZ.value);
        } else {
            unit->pos[0] = FIELD(goal_view(unit, FIELD(unit, s32, 0x24) - 1), f32, 0x28);
            nextZ.value = FIELD(goal_view(unit, FIELD(unit, s32, 0x24) - 1), f32, 0x30);
            unit->pos[1] = func_801A63FC(selector, unit->pos[0],
                unit->pos[2] = nextZ.value);
            finished = 1;
        }
    }
    dx = unit->pos[0] - oldX;
    dz = unit->pos[2] - oldZ;
    if (dx == 0.0f) {
        if (0.0f < dz)
            unit->target_angle = 0.75f;
        else if (dz < 0.0f)
            unit->target_angle = 0.25f;
    } else if (dz == 0.0f) {
        if (0.0f < dx)
            unit->target_angle = 0.0f;
        else if (dx < 0.0f)
            unit->target_angle = 0.5f;
    } else {
        unit->target_angle = (f32)(D_801EE870 - (f64)func_8009CFE0(dz, dx) / D_801EE868);
        while (unit->target_angle < 0.0f)
            unit->target_angle += 1.0f;
        while (1.0f <= unit->target_angle)
            unit->target_angle -= 1.0f;
    }
    if (mode == 0)
        func_00106CE0(&unit->angle, &unit->target_angle,
            (f32)(6 - context) * 0.1f);
    else
        func_00106CE0(&unit->angle, &unit->target_angle, 0.5f);
    if (unit->angle != unit->target_angle) {
        unit->pos[0] = oldX;
        unit->pos[2] = oldZ;
        FIELD(unit, u32, 12) = oldY;
        if (record != 0)
            FIELD(record, u32, 0x1C) = oldProgress;
        finished = 0;
    }
    if (finished != 0) {
        func_000016C4(FIELD(unit, void *, 0x68));
        FIELD(unit, void *, 0x68) = 0;
        func_000016C4(FIELD(unit, void *, 0xA0));
        FIELD(unit, void *, 0xA0) = 0;
        func_0011B344(unit);
        if ((unit->flags & 0x204) == 4) {
            s32 *list = FIELD(unit, s32 *, 0xA8);
            MapUnit *target = g_map_unit_ptrs[FIELD(unit, s32, 0x80)];
            s32 noIdMatch = 1;
            u32 failedFlags;
            s32 offset = list != 0;
            if (offset != 0 && *list != -1) {
                u8 *bounds = D_801F0D9C;
                f32 scale = 64.0f;
                offset = 0;
                /* Keep the real byte offset first in address formation. */
                do {
                    if (*(s32 *)((u32)offset + (u32)list) == FIELD(unit, s32, 0x80)) {
                        if ((FIELD(target, u32, 0) & 0x31) == 0x31) {
                            s32 last;
                            MapUnit *goal;
                            u8 *pointBase;
                            FIELD(goal_view(unit, unit->field_20 - 1), f32, 0x28) = FIELD(target, f32, 8);
                            FIELD(goal_view(unit, unit->field_20 - 1), f32, 0x30) = FIELD(target, f32, 16);
                            FIELD(goal_view(unit, unit->field_20 - 1), f32, 0x2C) = FIELD(target, f32, 12);
                            last = unit->field_20;
                            goal = goal_view(unit, last - 1);
                            /* Capture the actual destination before computing its
                             * point index, so the result need not span that work. */
                            pointBase = (u8 *)unit + last * 4;
                            FIELD(pointBase, s32, 0x54) = point_index(FIELD(goal, f32, 0x28), FIELD(goal, f32, 0x30), bounds, scale);
                            func_00106F34(unit);
                            if (FIELD(unit, s32, 0x24) != unit->field_20)
                                ++FIELD(unit, s32, 0x24);
                            return;
                        }
                        /* Successful masks return above; this value is
                         * observed only on search fallthrough. Keep the clear
                         * out of the mask calculation during allocation. */
                        noIdMatch = 0;
                    }
                    offset += 4;
                    list = FIELD(unit, s32 *, 0xA8);
                } while (*(s32 *)((u32)offset + (u32)list) != -1);
            }
            /* Keep the two evidenced failure paths distinct through register
             * allocation. Late cross-jumping merges these equal flags loads,
             * retaining retail no-ID preparations with one executed read. */
            if (noIdMatch)
                failedFlags = unit->flags;
            else
                failedFlags = unit->flags;
            if (failedFlags & 8)
                unit->word_78 |= 2;
            unit->flags &= ~4U;
            unit->flags &= ~0x200U;
            if (FIELD(unit, s32, 0x24) == unit->field_20) {
                unit->flags &= ~2U;
                unit->field_20 = 0;
                FIELD(unit, s32, 0x6C) = 0;
                if (!(unit->flags & 8) && !(FIELD(unit, u32, 0x90) & 0x00FFFF00)) {
                    unit->flags |= 0x800000;
                    unit->dest_pos[0] = unit->pos[0];
                    unit->dest_pos[1] = unit->pos[1];
                    unit->dest_pos[2] = unit->pos[2];
                    unit->home_tile = unit->map_cell;
                }
                return;
            }
            --unit->field_20;
        }
        if (FIELD(unit, s32, 0x24) != unit->field_20) {
            ++FIELD(unit, s32, 0x24);
            FIELD(unit, s32, 0x6C) = 1;
            return;
        }
        {
            u32 flags = unit->flags;
            u32 cleared = flags;
            unit->field_20 = 0;
            FIELD(unit, s32, 0x6C) = 0;
            cleared &= ~4U;
            cleared &= ~0x200U;
            cleared &= ~2U;
            cleared &= ~0x40000U;
            unit->flags = cleared;
            /* The masks above preserve bit 8. Its known-clear snapshot
             * enters the actual clear body directly; other paths recheck. */
            if (mode != 0)
                goto recheck_completion_flags;
            if (!(flags & 8))
                goto clear_completion_fields;
            if (unit->word_78 & 2)
                goto recheck_completion_flags;
            {
                u8 value = unit->bytes_b4[1];
                if (value != 0xFF) {
                    unit->bytes_b4[1] = 0xFF;
                    unit->flags |= 2;
                    unit->target_angle = (f32)value / 8.0f;
                }
                unit->word_78 |= 1;
                if (unit->flags & 0x800000)
                    unit->word_78 &= ~1U;
            }
            goto completion_flags_done;
recheck_completion_flags:
            if (unit->flags & 8)
                goto completion_flags_done;
clear_completion_fields:
                if (unit->bytes_90[1] != 0)
                    unit->bytes_90[1] = 0;
                if (!(FIELD(unit, u32, 0x90) & 0x00FFFF00)) {
                    unit->flags |= 0x800000;
                    unit->dest_pos[0] = unit->pos[0];
                    unit->dest_pos[1] = unit->pos[1];
                    unit->dest_pos[2] = unit->pos[2];
                    unit->home_tile = unit->map_cell;
                }
completion_flags_done:
            ;
        }
        func_00131828(unit);
    } else if (((unit->flags & 0x204) == 4 && FIELD(unit, s32, 0x24) == unit->field_20) ||
               (unit->bytes_90[1] == 1 && FIELD(unit, s32, 0x84) != -1)) {
        u32 value = unit->words_7c[4];
        if (value >= 0x5B) {
            FIELD(unit, s32, 0x8C) = 0x5A;
        } else {
            s32 remaining = value - 1;
            FIELD(unit, s32, 0x8C) = remaining;
            if (remaining < 0) {
                s32 index;
                FIELD(unit, s32, 0x8C) = 0x5A;
                func_001072B8(unit);
                /* The height selector is dead here; this later phase uses
                 * the same local word for its actual goal slot. */
                selector = 3;
                if ((unit->flags & 0x204) == 4 && FIELD(unit, s32, 0x24) == unit->field_20) {
                    index = FIELD(unit, s32, 0x80);
                    selector = FIELD(unit, s32, 0x24) - 1;
                } else {
                    index = FIELD(unit, s32, 0x84);
                }
                if (map_unit_is_valid_listed_target(unit, index)) {
                    MapUnit *goal = goal_view(unit, selector);
                    FIELD(goal, f32, 0x28) = g_map_unit_ptrs[index]->pos[0];
                    FIELD(goal, f32, 0x2C) = g_map_unit_ptrs[index]->pos[1];
                    FIELD(goal, f32, 0x30) = g_map_unit_ptrs[index]->pos[2];
                    FIELD(unit, s32, 0x58 + selector * 4) = g_map_unit_ptrs[index]->map_cell;
                } else if ((unit->flags & 0x204) != 4 || FIELD(unit, s32, 0x24) != unit->field_20) {
                    FIELD(unit, s32, 0x84) = -1;
                }
            }
        }
    }
}
