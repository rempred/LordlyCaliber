#include "game/map_unit.h"
#include "movement_config.h"
extern int lc_movement_kind(unsigned int);
extern int lc_movement_rule(unsigned int, unsigned int);
extern int lc_movement_profile_selector(unsigned int, int);
extern unsigned char lc_movement_raw(int, int);
extern float lc_movement_factor(unsigned int, float, int);
#include "game/ovl03_terrain_height.h"
#include "game/stage_map_commands.h"
#include "game/stage_map_selection.h"
#include "common/syncprintf.h"
#include "game/unit_cleanup.h"

typedef float f32;
typedef double f64;
#define FIELD(object, type, offset) (*(type *)((u8 *)(object) + (offset)))
extern u8 D_801F0D98[];
extern f64 D_801EE730, D_801EE738;
extern void *resource_free(void *object);
extern f32 func_0002CB80(f32 first, f32 second);
extern f32 func_0002d3e0(f32 first, f32 second);
extern void func_0011AB74(f32 value, MapUnit *unit, f32 *firstOut, f32 *secondOut);
extern f32 func_00106E48(MapUnit *unit, f32 first, f32 second);
extern void func_00106CE0(f32 *first, f32 *second, f32 step);
extern void func_0011B344(MapUnit *unit);
extern void map_unit_acquire_pursuit_target(MapUnit *unit);
extern void func_00106F34(MapUnit *unit);
extern s32 func_0012DA10(MapUnit *unit);
extern s32 func_0012DA9C(MapUnit *unit);
extern void func_00131828(MapUnit *unit);
extern s32 map_unit_is_valid_listed_target(MapUnit *unit, s32 index);

static inline u32 clear_flags(u32 value, u32 mask)
{
    return value & ~mask;
}

static inline void publish_point(MapUnit *unit, f32 x, f32 y, f32 z)
{
    unit->pos[1] = y;
    unit->pos[0] = x;
    unit->pos[2] = z;
}

/* The current direct caller ignores the result. No float return is inferred
 * from the unrelated value left in f0 on several exits. */
void func_00125460(s32 selector, MapUnit *unit)
{
    u8 *record = FIELD(unit, u8 *, 0xA4);
    /* This real source address is consumed before the later word predicate. */
    u32 comparisonPhase = (u32)((u8 *)unit + 0x08);
    f32 oldX = *(f32 *)comparisonPhase;
    f32 oldZ = unit->pos[2];
    f32 oldY = unit->pos[1];
    f32 previous = 0.0f;
    f32 outX, outZ;
    f32 dx, dz;
    s32 completed = 0;

    if (record != 0) {
        f32 height, value;
        previous = FIELD(record, f32, 0x1C);
        func_0011AB74(previous, unit, &outX, &outZ);
        if (lc_movement_rule(unit->unit_kind, 1))
            height = func_000F3428(selector, outX, outZ);
        else
            height = func_000F315C(selector, outX, outZ);
        publish_point(unit, outX, height, outZ);
        value = func_00106E48(unit, outX, outZ);
        value = FIELD(record, f32, 0x1C) + FIELD(record, f32, 0x18) * lc_movement_factor(unit->unit_kind, value, 0) / 100.0f;
        FIELD(record, f32, 0x1C) = value;
        if (1.0f <= value)
            completed = 1;
    } else {
        f32 distance, value, step;
        if (!(((unit->flags & 0x2000) == 0 && unit->bytes_90[1] == 1) ||
              ((unit->flags & 0x2000) != 0 && unit->bytes_90[2] == 1)))
            goto indexed_difference;
        if (FIELD(unit, s32, 0x84) == -1)
            goto indexed_difference;
        dx = unit->dest_pos[0] - unit->pos[0];
        dz = unit->dest_pos[2] - unit->pos[2];
        goto difference_ready;
indexed_difference:
        {
            MapUnit *point = (MapUnit *)((u8 *)unit + (FIELD(unit, s32, 0x24) - 1) * 12);
            dx = FIELD(point, f32, 0x28) - unit->pos[0];
            dz = FIELD(point, f32, 0x30) - unit->pos[2];
        }
difference_ready:
        distance = func_0002CB80(dx, dz);
        step = 0.01171875f;
        value = func_00106E48(unit, unit->pos[0], unit->pos[2]);
        if (step < distance) {
            f32 factor;
            f32 newZ;
            factor = ((step / distance) * lc_movement_factor(unit->unit_kind, value, 0)) / 100.0f;
            if (factor > 1.0f) factor = 1.0f;
            dx *= factor;
            dz *= factor;
            unit->pos[0] += dx;
            newZ = unit->pos[2] + dz;
            unit->pos[2] = newZ;
            if (lc_movement_rule(unit->unit_kind, 1))
                unit->pos[1] = func_000F3428(selector, unit->pos[0], newZ);
            else
                unit->pos[1] = func_000F315C(selector, unit->pos[0], newZ);
        } else {
            if (!(((unit->flags & 0x2000) == 0 && unit->bytes_90[1] == 1) ||
                  ((unit->flags & 0x2000) != 0 && unit->bytes_90[2] == 1)))
                goto indexed_endpoint;
            if (FIELD(unit, s32, 0x84) == -1)
                goto indexed_endpoint;
            unit->pos[0] = unit->dest_pos[0];
            unit->pos[2] = unit->dest_pos[2];
            goto endpoint_ready;
indexed_endpoint:
            {
                union { s32 index; MapUnit *point; } endpoint;
                /* One actual scratch value has index and address phases;
                 * retain the original accesses without an extra consumer. */
                endpoint.index = FIELD(unit, s32, 0x24);
                endpoint.index -= 1;
                endpoint.point = (MapUnit *)((u8 *)unit + endpoint.index * 12);
                unit->pos[0] = FIELD(endpoint.point, f32, 0x28);
                endpoint.index = FIELD(unit, s32, 0x24);
                endpoint.index -= 1;
                endpoint.point = (MapUnit *)((u8 *)unit + endpoint.index * 12);
                unit->pos[2] = FIELD(endpoint.point, f32, 0x30);
            }
endpoint_ready:
            if (lc_movement_rule(unit->unit_kind, 1))
                unit->pos[1] = func_000F3428(selector, unit->pos[0], unit->pos[2]);
            else
                unit->pos[1] = func_000F315C(selector, unit->pos[0], unit->pos[2]);
            completed = 1;
        }
    }

    dx = unit->pos[0] - oldX;
    dz = unit->pos[2] - oldZ;
    if (dx == 0.0f) {
        if (dz > 0.0f)
            unit->target_angle = 0.75f;
        else if (dz < 0.0f)
            unit->target_angle = 0.25f;
    } else if (dz == 0.0f) {
        if (dx > 0.0f)
            unit->target_angle = 0.0f;
        else if (dx < 0.0f)
            unit->target_angle = 0.5f;
    } else {
        f32 value = (f32)(D_801EE738 - (f64)func_0002d3e0(dz, dx) / D_801EE730);
        unit->target_angle = value;
        if (value < 0.0f) {
            do {
                unit->target_angle += 1.0f;
            } while (unit->target_angle < 0.0f);
        }
        {
            f32 value = unit->target_angle;
            if (1.0f <= value) {
                do {
                    value -= 1.0f;
                    unit->target_angle = value;
                } while (1.0f <= value);
            }
        }
    }
    func_00106CE0(&unit->angle, &unit->target_angle, 1.0f);
    if (unit->angle != unit->target_angle) {
        unit->pos[0] = oldX;
        unit->pos[2] = oldZ;
        unit->pos[1] = oldY;
        if (record != 0)
            FIELD(record, f32, 0x1C) = previous;
        completed = 0;
    }

    if (completed != 0) {
        s32 stopped = 0;
        resource_free(FIELD(unit, void *, 0x68));
        FIELD(unit, void *, 0x68) = 0;
        resource_free(FIELD(unit, void *, 0xA0));
        FIELD(unit, void *, 0xA0) = 0;
        func_0011B344(unit);
        if (!(((unit->flags & 0x2000) == 0 && unit->bytes_90[1] == 1) ||
              ((unit->flags & 0x2000) != 0 && unit->bytes_90[2] == 1)))
            goto completion_records;
        if (FIELD(unit, s32, 0x84) != -1) {
            FIELD(unit, s32, 0x84) = -1;
            map_unit_acquire_pursuit_target(unit);
            stopped = 1;
            if (FIELD(unit, s32, 0x84) != -1)
                return;
        }
completion_records:
        if ((unit->flags & 0x204) == 4) {
            s32 *list = FIELD(unit, s32 *, 0xA8);
            MapUnit *other = g_map_unit_ptrs[FIELD(unit, s32, 0x80)];
            s32 noIdMatch = 1;
            u32 failedFlags;
            if (list != 0 && *list != -1) {
                u8 *limits = D_801F0D98 + 4;
                f32 gridScale = 64.0f;
                /* The pinned target has 32-bit addresses; retain the real
                 * byte offset as the first operand of each list address. */
                s32 offset = 0;
                do {
                    if (*(s32 *)(offset + (u32)list) == FIELD(unit, s32, 0x80)) {
                        if ((FIELD(other, u32, 0x00) & 0x31) == 0x31) {
                            s32 count;
                            s32 addressIndex;
                            f32 lowZ, lowX;
                            f32 z, x;
                            MapUnit *point;
                            MapUnit *slot;
                            addressIndex = unit->field_20;
                            addressIndex -= 1;
                            point = (MapUnit *)((u8 *)unit + addressIndex * 12);
                            FIELD(point, f32, 0x28) = FIELD(other, f32, 0x08);
                            addressIndex = unit->field_20;
                            addressIndex -= 1;
                            point = (MapUnit *)((u8 *)unit + addressIndex * 12);
                            FIELD(point, f32, 0x30) = FIELD(other, f32, 0x10);
                            addressIndex = unit->field_20;
                            addressIndex -= 1;
                            point = (MapUnit *)((u8 *)unit + addressIndex * 12);
                            FIELD(point, f32, 0x2C) = FIELD(other, f32, 0x0C);
                            count = unit->field_20;
                            addressIndex = count;
                            addressIndex -= 1;
                            point = (MapUnit *)((u8 *)unit + addressIndex * 12);
                            lowZ = FIELD(limits, f32, 0);
                            z = (FIELD(point, f32, 0x30) - lowZ) * gridScale / (FIELD(limits, f32, 8) - lowZ);
                            lowX = FIELD(limits, f32, -4);
                            x = (FIELD(point, f32, 0x28) - lowX) * gridScale / (FIELD(limits, f32, 4) - lowX);
                            addressIndex = count;
                            slot = (MapUnit *)((u8 *)unit + addressIndex * 4);
                            FIELD(slot, s32, 0x54) = ((s32)z << 6) + (s32)x;
                            func_00106F34(unit);
                            {
                                s32 current;
                                u32 difference;
                                comparisonPhase = unit->field_20;
                                current = FIELD(unit, volatile s32, 0x24);
                                difference = (u32)current ^ comparisonPhase;
                                comparisonPhase = difference;
                                if ((comparisonPhase != 0) & (stopped == 0))
                                    FIELD(unit, s32, 0x24) = current + 1;
                            }
                            return;
                        }
                        /* Only failed masks reach the flag reader. Keeping
                         * this clear here preserves mask allocation; DBR
                         * speculates it into the retail branch slot. */
                        noIdMatch = 0;
                    }
                    list = FIELD(unit, s32 *, 0xA8);
                    offset += 4;
                } while (*(s32 *)(offset + (u32)list) != -1);
            }
            /* Preserve both real search-failure paths until late cross-jumping;
             * each performs the original flags load once. */
            if (noIdMatch)
                failedFlags = unit->flags;
            else
                failedFlags = unit->flags;
            if ((failedFlags & 8) && unit->squad_index < 30)
                unit->word_78 |= 2;
            {
                u32 flags = clear_flags(clear_flags(unit->flags, 4), 0x200);
                u8 count = unit->field_20;
                unit->flags = flags;
                if (FIELD(unit, s32, 0x24) == count) {
                    unit->flags = flags & ~2U;
                    unit->field_20 = 0;
                    FIELD(unit, s32, 0x6C) = 0;
                    return;
                }
                unit->field_20 = count - 1;
            }
        }
        if (stopped != 0)
            return;
        if (FIELD(unit, s32, 0x24) != unit->field_20) {
            FIELD(unit, s32, 0x24) += 1;
            FIELD(unit, s32, 0x6C) = 1;
            return;
        }
        {
            u32 flags = unit->flags;
            u32 cleared = clear_flags(clear_flags(clear_flags(flags, 4), 0x200), 2);
            unit->field_20 = 0;
            FIELD(unit, s32, 0x6C) = 0;
            unit->flags = cleared;
            if (flags & 0x2000) {
                unit->flags = cleared & ~0x2000U;
            } else if ((flags & 8) && !(unit->word_78 & 2)) {
                if (unit->squad_index < 30) {
                    s32 value = func_00139E70(unit) & 0xFF;
                    if (value != 0) {
                        FIELD(unit, s32, 0x7C) = value;
                        unit->word_78 |= 0x200000;
                    } else {
                        unit->word_78 |= 1;
                    }
                }
                if ((unit->word_78 & 0x200001) &&
                    (func_0012DA10(unit) == 0 || func_0012DA9C(unit) != 0))
                    unit->word_78 = clear_flags(clear_flags(unit->word_78, 1), 0x200000) | 0x100000;
            }
        }
        {
        /* These are the actual snapshot mask operands in successive phases;
         * no additional access or use is introduced. */
        u32 snapshotMask = 0x800000;
        if (unit->flags & snapshotMask) {
            snapshotMask = ~1U;
            unit->word_78 &= snapshotMask;
        }
        /* Preserve the two actual byte reads and branch directly on the
         * numeric snapshot gate. The views are pinned-compiler workarounds,
         * with no claim of original volatile/MMIO semantics. */
        if (FIELD(unit, volatile u8, 0x04) >= 30 ||
            (u32)(unit->bytes_90[2] - 1) >= 2) {
            u32 flags = unit->flags;
            u32 snapshotBit = 0x800000;
            if (!(flags & snapshotBit)) {
                if (FIELD(unit, volatile u8, 0x04) < 30) {
                    if (unit->location != -1 && unit->bytes_90[2] == 0) {
                        f32 x = unit->pos[0];
                        f32 y = unit->pos[1];
                        f32 z = unit->pos[2];
                        s32 index = unit->map_cell;
                        unit->flags = flags | snapshotBit;
                        unit->dest_pos[0] = x;
                        unit->dest_pos[1] = y;
                        unit->dest_pos[2] = z;
                        unit->home_tile = index;
                    } else {
                        unit->flags &= ~0x800000U;
                    }
                } else {
                    f32 x = unit->pos[0];
                    f32 y = unit->pos[1];
                    f32 z = unit->pos[2];
                    s32 index = unit->map_cell;
                    unit->flags = flags & ~0x800000U;
                    unit->dest_pos[0] = x;
                    unit->dest_pos[1] = y;
                    unit->dest_pos[2] = z;
                    unit->home_tile = index;
                }
            }
        }
        }
        func_00131828(unit);
        return;
    }

    /* The second existing all-ones test uses an unsigned view to preserve
     * its separate frontend read without a volatile scheduling barrier.
     * No historical field signedness is inferred. */
    if ((unit->flags & 0x204) != 4 || FIELD(unit, s32, 0x24) != unit->field_20) {
        if (!(((unit->flags & 0x2000) == 0 && unit->bytes_90[1] == 1 && FIELD(unit, s32, 0x84) != -1) ||
              ((unit->flags & 0x2000) != 0 && unit->bytes_90[2] == 1 && unit->words_7c[2] != 0xFFFFFFFFU)))
            return;
    }
    {
        u32 timer = unit->words_7c[4];
        s32 next;
        s32 index, position;
        if (timer >= 91) {
            unit->words_7c[4] = 90;
            return;
        }
        next = timer - 1;
        FIELD(unit, s32, 0x8C) = next;
        if (next >= 0)
            return;
        FIELD(unit, s32, 0x8C) = 90;
        func_001072B8(unit);
        position = 3;
        if ((unit->flags & 0x204) == 4 && FIELD(unit, s32, 0x24) == unit->field_20) {
            index = FIELD(unit, s32, 0x80);
            position = FIELD(unit, s32, 0x24) - 1;
        } else {
            index = FIELD(unit, s32, 0x84);
        }
        if (map_unit_is_valid_listed_target(unit, index) != 0) {
            MapUnit *point = (MapUnit *)((u8 *)unit + position * 12);
            FIELD(point, f32, 0x28) = g_map_unit_ptrs[index]->pos[0];
            FIELD(point, f32, 0x2C) = g_map_unit_ptrs[index]->pos[1];
            FIELD(point, f32, 0x30) = g_map_unit_ptrs[index]->pos[2];
            FIELD(unit, s32, 0x58 + position * 4) = g_map_unit_ptrs[index]->map_cell;
            return;
        }
        if ((unit->flags & 0x204) != 4 || FIELD(unit, s32, 0x24) != unit->field_20)
            FIELD(unit, s32, 0x84) = -1;
    }
}

typedef struct MovementAux MovementAux;
extern u8 g_scenario_resource_containers[];
extern u8 D_801F0D98[];
extern f32 D_801F0D9C, D_801F0DA0, D_801F0DA4;
extern s32 D_801F0DA8, D_801F0DAC;
extern u8 *D_801F0DB0;
extern u16 *D_801F0DB4;
extern u16 D_801F36D8[];
extern u8 D_801EE740[];
extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *object);
extern void bzero(void *destination, s32 bytes);
extern void func_00106CE0(f32 *first, f32 *second, f32 step);
extern s32 func_00125298(MapUnit *unit);
extern s32 func_00107E38(MovementAux *aux);
extern void func_00125460(s32 selector, MapUnit *unit);
extern void func_001289BC(MapUnit *unit);
extern s32 func_0012469C(MapUnit *unit, f32 *point);
extern s32 *func_00107D60(s32 first, s32 last, s32 *predecessors);
extern void func_0011AECC(MapUnit *unit);

/* The complete owner contains the return delay and a four-byte original
 * alignment tail. This independent research does not supply that tail or
 * change the accepted owner/producer contract. */
void func_00125F84(MapUnit *unit, s32 selector, s32 *state)
{
    MovementAux *aux;
    MovementAux *current;
    s32 *path;
    s32 target;
    f32 point[3];

    if (unit->field_20 == 0) {
        func_00106CE0(&unit->angle, &unit->target_angle, 1.0f);
        if (unit->angle == unit->target_angle) {
            u32 flags = unit->flags & ~2U;
            unit->flags = flags;
            if (unit->squad_index < 30) {
                u8 mode = unit->bytes_90[2];
                if ((u32)(mode - 1) < 2)
                    return;
                if (unit->location == -1)
                    return;
                if (mode != 0)
                    return;
                {
                    f32 x = unit->pos[0];
                    f32 y = unit->pos[1];
                    f32 z = unit->pos[2];
                    s32 index = unit->map_cell;
                    unit->flags = flags | 0x800000;
                    unit->dest_pos[0] = x;
                    unit->dest_pos[1] = y;
                    unit->dest_pos[2] = z;
                    unit->home_tile = index;
                }
            }
        }
        return;
    }

    current = FIELD(unit, MovementAux *, 0xA0);
    if (current == 0) {
        s32 ready;
        if (*state != 0)
            return;
        aux = FIELD(unit, MovementAux *, 0xA0) = resource_alloc(0x40);
        if (aux != 0) {
            s32 position, value;
            bzero(aux, 0x40);
            FIELD(aux, s32, 0x00) = unit->map_cell;
            if (!(((unit->flags & 0x2000) == 0 && unit->bytes_90[1] == 1) ||
                  ((unit->flags & 0x2000) != 0 && unit->bytes_90[2] == 1)))
                goto indexed_target;
            if (FIELD(unit, s32, 0x84) == -1)
                goto indexed_target;
            position = 3;
            goto target_ready;
indexed_target:
            position = FIELD(unit, s32, 0x24) - 1;
target_ready:
            value = FIELD(unit, s32, 0x58 + position * 4);
            FIELD(aux, s32, 0x10) = 0x3F;
            FIELD(aux, s32, 0x14) = 0x3F;
            FIELD(aux, s32, 0x08) = 0;
            FIELD(aux, s32, 0x0C) = 0;
            FIELD(aux, void *, 0x18) = D_801F0D98;
            FIELD(aux, s32, 0x04) = value;
            FIELD(aux, void *, 0x1C) = resource_alloc(D_801F0DA8 * D_801F0DAC);
            FIELD(aux, void *, 0x20) = resource_alloc(D_801F0DA8 * (D_801F0DAC << 2));
            FIELD(aux, void *, 0x24) = resource_alloc(D_801F0DA8 * (D_801F0DAC << 2));
            {
                s32 height = D_801F0DAC;
                s32 width = D_801F0DA8;
                height *= 12;
                FIELD(aux, void *, 0x30) = resource_alloc(width * height);
            }
            FIELD(aux, void *, 0x3C) = 0;
            ready = 1;
            if (!(unit->flags & 0x2000) && unit->bytes_90[1] == 2)
                ready = func_00125298(unit);
            FIELD(aux, s32, 0x28) = 0;
            FIELD(aux, s32, 0x2C) = 0;
        } else {
            ready = 0;
        }
        {
            u32 row = (u32)unit->unit_kind << 6;
            u32 bank = g_scenario_resource_containers[0x33];
            D_801F0DB4 = (u16 *)((u32)D_801F36D8 + row);
            D_801F0DB0 = *(u8 **)(g_scenario_resource_containers + bank * 4);
        }
        if (aux == 0 || FIELD(aux, void *, 0x1C) == 0 || FIELD(aux, void *, 0x20) == 0 ||
            FIELD(aux, void *, 0x24) == 0 || ((FIELD(aux, void *, 0x30) == 0) | (ready == 0))) {
            func_00023940((const char *)D_801EE740);
            if (aux != 0) {
                if (FIELD(aux, void *, 0x1C) != 0) {
                    resource_free(FIELD(aux, void *, 0x1C));
                    FIELD(aux, void *, 0x1C) = 0;
                }
                if (FIELD(aux, void *, 0x20) != 0) {
                    resource_free(FIELD(aux, void *, 0x20));
                    FIELD(aux, void *, 0x20) = 0;
                }
                if (FIELD(aux, void *, 0x24) != 0) {
                    resource_free(FIELD(aux, void *, 0x24));
                    FIELD(aux, void *, 0x24) = 0;
                }
                if (FIELD(aux, void *, 0x30) != 0) {
                    resource_free(FIELD(aux, void *, 0x30));
                    FIELD(aux, void *, 0x30) = 0;
                }
                if (FIELD(aux, void *, 0x3C) != 0) {
                    resource_free(FIELD(aux, void *, 0x3C));
                    FIELD(aux, void *, 0x3C) = 0;
                }
            }
            if (FIELD(unit, MovementAux *, 0xA0) != 0) {
                resource_free(FIELD(unit, MovementAux *, 0xA0));
                FIELD(unit, MovementAux *, 0xA0) = 0;
            }
            return;
        }
        if (!(unit->flags & 0x2000) && unit->bytes_90[1] == 2) {
            MovementAux *latest = FIELD(unit, MovementAux *, 0xA0);
            u8 *buffer = FIELD(latest, u8 *, 0x3C);
            if (buffer != 0 && (buffer[FIELD(latest, s32, 0x04)] != 0 || buffer[FIELD(latest, s32, 0x00)] != 0))
                return;
        }
        current = FIELD(unit, MovementAux *, 0xA0);
        goto dispatch;
    }
    if (FIELD(current, s32, 0x28) != 0) {
        if (*state != 0)
            return;
dispatch:
        func_00107E38(current);
        *state = 1;
        return;
    }
    if (!(unit->flags & 0x2000) && unit->bytes_90[1] == 2)
        FIELD(unit, s32, 0x88) -= 1;
    if (FIELD(unit, s32 *, 0x68) != 0) {
        func_00125460(selector, unit);
        return;
    }
    aux = FIELD(unit, MovementAux *, 0xA0);
    path = 0;
    if (((unit->flags & 0x2000) == 0 && unit->bytes_90[1] == 1) ||
        ((unit->flags & 0x2000) != 0 && unit->bytes_90[2] == 1)) {
        if (FIELD(unit, s32, 0x84) != -1) {
            /* These numeric volatile pointer/word views constrain existing reads; they
             * add no access or claim about original qualifiers. */
            u8 *visited = FIELD(aux, u8 * volatile, 0x1C);
            target = FIELD(unit, volatile s32, 0x64);
            if (visited[target] != 0)
                goto construct_path;
            if ((unit->bytes_b8[0] & 0xF0) != 0x10) {
                unit->bytes_b8[0] = 0x10;
                unit->bytes_b8[1] = 2;
                func_001072B8(unit);
                FIELD(unit, s32, 0x84) = -1;
            }
            goto path_ready;
        }
    }
    if (!(unit->flags & 0x2000) && unit->bytes_90[1] == 2) {
        u8 *buffer = FIELD(aux, u8 *, 0x3C);
        if (buffer != 0) {
            if (buffer[FIELD(aux, s32, 0x00)] != 0) {
                func_001289BC(unit);
                goto path_ready;
            }
            if (buffer[FIELD(aux, s32, 0x04)] != 0)
                goto unavailable_target;
        }
        {
            s32 position = FIELD(unit, s32, 0x24);
            /* These numeric volatile pointer/word views constrain existing reads; they
             * add no access or claim about original qualifiers. */
            u8 *visited = FIELD(aux, u8 * volatile, 0x1C);
            target = *(volatile s32 *)((u32)unit + (position << 2) + 0x54);
            if (visited[target] != 0)
                goto construct_path;
        }
unavailable_target:
        if ((unit->bytes_b8[0] & 0xF0) != 0x10) {
            func_001072B8(unit);
            if ((unit->flags & 0x08000000) && func_0012469C(unit, point) != -1) {
                f32 lowZ, z, lowX, x;
                f32 pointZ;
                if (unit->pos[0] == point[0] && unit->pos[2] == point[2])
                    point[2] += 0.0001f;
                unit->waypoint_pos[0] = point[0];
                unit->waypoint_pos[1] = point[1];
                unit->waypoint_pos[2] = point[2];
                /* Preserve the existing point read before the bounds read,
                 * with input and result in separate source objects. Reusing
                 * z for both phases changes the pinned compiler allocation. */
                pointZ = point[2];
                lowZ = D_801F0D9C;
                z = (pointZ - lowZ) * 64.0f / (D_801F0DA4 - lowZ);
                lowX = FIELD(D_801F0D98, f32, 0);
                x = (point[0] - lowX) * 64.0f / (D_801F0DA0 - lowX);
                FIELD(unit, s32, 0x58) = ((s32)z << 6) + (s32)x;
            } else {
                unit->bytes_b8[0] = 0x10;
                unit->bytes_b8[1] = 2;
            }
        }
        goto path_ready;
    }
    {
        s32 position = FIELD(unit, s32, 0x24);
        /* These numeric volatile pointer/word views constrain existing reads; they
             * add no access or claim about original qualifiers. */
            u8 *visited = FIELD(aux, u8 * volatile, 0x1C);
        target = *(volatile s32 *)((u32)unit + (position << 2) + 0x54);
        if (visited[target] != 0) {
construct_path:
        path = func_00107D60(unit->map_cell, target, FIELD(aux, s32 *, 0x24));
            goto path_ready;
        }
    }
    if ((unit->bytes_b8[0] & 0xF0) != 0x10) {
        unit->bytes_b8[0] = 0x10;
        unit->bytes_b8[1] = 2;
        func_001072B8(unit);
        if ((unit->flags & 0x204) == 4 && FIELD(unit, s32, 0x24) == unit->field_20) {
            s32 position = FIELD(unit, s32, 0x24) - 1;
            s32 index = FIELD(unit, s32, 0x80);
            MapUnit *view = (MapUnit *)((u8 *)unit + position * 12);
            FIELD(view, f32, 0x28) = g_map_unit_ptrs[index]->pos[0];
            FIELD(view, f32, 0x2C) = g_map_unit_ptrs[index]->pos[1];
            FIELD(view, f32, 0x30) = g_map_unit_ptrs[index]->pos[2];
            FIELD(unit, s32, 0x58 + position * 4) = g_map_unit_ptrs[index]->map_cell;
        }
    }
path_ready:
    if (path != 0) {
        FIELD(unit, s32 *, 0x68) = path;
        resource_free(FIELD(aux, void *, 0x1C));
        FIELD(aux, void *, 0x1C) = 0;
        resource_free(FIELD(aux, void *, 0x20));
        FIELD(aux, void *, 0x20) = 0;
        resource_free(FIELD(aux, void *, 0x24));
        FIELD(aux, void *, 0x24) = 0;
        resource_free(FIELD(aux, void *, 0x30));
        FIELD(aux, void *, 0x30) = 0;
        if (FIELD(aux, void *, 0x3C) != 0) {
            resource_free(FIELD(aux, void *, 0x3C));
            FIELD(aux, void *, 0x3C) = 0;
        }
        func_0011AECC(unit);
        FIELD(unit, s32, 0x6C) = 1;
    }
}
