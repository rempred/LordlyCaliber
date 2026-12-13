#include "movement_config.h"
extern int lc_movement_kind(unsigned int);
extern int lc_movement_rule(unsigned int, unsigned int);
extern int lc_movement_profile_selector(unsigned int, int);
extern unsigned char lc_movement_raw(int, int);
extern float lc_movement_factor(unsigned int, float, int);
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"
#include "game/unit_cleanup.h"

typedef float f32;
typedef struct MovementAux MovementAux;
#define FIELD(object, type, offset) (*(type *)((u8 *)(object) + (offset)))
extern u8 D_800E7AB9, g_scenario_resource_containers[], D_801F0D98[];
extern s32 D_801F0DA8, D_801F0DAC;
extern u8 *D_801F0DB0;
extern u16 *D_801F0DB4, D_801F36D8[];
extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *object);
extern void map_unit_step_displacement(MapUnit *unit);
extern void func_00106CE0(f32 *first, f32 *second, f32 step);
extern s32 func_00107E38(MovementAux *aux);
extern s32 *func_00107D60(s32 first, s32 last, s32 *predecessors);
extern void func_0011AECC(MapUnit *unit);
extern void func_0012C788(s32 selector, MapUnit *unit, s32 context, s32 mode);

static inline s32 current_goal(MapUnit *unit)
{
    if (unit->bytes_90[1] == 1 && FIELD(unit, s32, 0x84) != -1)
        return unit->home_tile;
    return *(s32 *)((u32)unit + (FIELD(unit, s32, 0x24) << 2) + 0x54);
}

/* Numeric views retain the observed 64-byte auxiliary allocation, its four
 * child buffers, and the existing bank/row strides without capacity claims. */
void func_0012D170(MapUnit *unit, u8 selector, s32 *state, s32 context)
{
    u32 clearMask = ~0x40000U;
    u32 originalFlags = unit->flags;
    u32 clearedFlags = originalFlags & clearMask;
    MovementAux *aux;
    MovementAux *current;
    unit->flags = clearedFlags;

    if (originalFlags & 0x1000) {
        unit->flags = clearedFlags | 0x40000;
        map_unit_step_displacement(unit);
        return;
    }
    if (unit->field_20 == 0) {
        u32 flags;
        unit->flags = clearedFlags | 0x40000;
        func_00106CE0(&unit->angle, &unit->target_angle,
                     1.0f / (f32)map_unit_count_legion_squads(unit));
        if (unit->angle == unit->target_angle) {
            flags = unit->flags;
            flags &= clearMask;
            flags &= ~2U;
            unit->flags = flags;
        }
        return;
    }
    if ((unit->bytes_b8[0] & 0xF0) == 0x10 &&
        unit->bytes_b8[1] != 0)
        return;

    current = FIELD(unit, MovementAux *, 0xA0);
    unit->flags = clearedFlags | 0x40000;
    if (current == 0) {
        if (*state != 0)
            return;
        aux = FIELD(unit, MovementAux *, 0xA0) = resource_alloc(0x40);
        if (aux != 0) {
            FIELD(aux, s32, 0x00) = unit->map_cell;
            FIELD(aux, s32, 0x04) = current_goal(unit);
            FIELD(aux, s32, 0x10) = 0x3F;
            FIELD(aux, s32, 0x14) = 0x3F;
            FIELD(aux, s32, 0x08) = 0;
            FIELD(aux, s32, 0x0C) = 0;
            FIELD(aux, void *, 0x18) = D_801F0D98;
            FIELD(aux, void *, 0x1C) = resource_alloc(D_801F0DA8 * D_801F0DAC);
            FIELD(aux, void *, 0x20) = resource_alloc(D_801F0DA8 * (D_801F0DAC << 2));
            FIELD(aux, void *, 0x24) = resource_alloc(D_801F0DA8 * (D_801F0DAC << 2));
            {
                s32 height = D_801F0DAC;
                s32 width = D_801F0DA8;
                height *= 12;
                FIELD(aux, void *, 0x30) = resource_alloc(width * height);
            }
            FIELD(aux, s32, 0x3C) = 0;
            FIELD(aux, s32, 0x28) = 0;
            FIELD(aux, s32, 0x2C) = 0;
        }
        {
            u32 row = selector;
            u32 bank;
            row <<= 6;
            bank = g_scenario_resource_containers[0x33];
            D_801F0DB4 = (u16 *)((u32)D_801F36D8 + row);
            D_801F0DB0 = *(u8 **)(g_scenario_resource_containers + bank * 4);
        }
        if (aux != 0) {
            if (FIELD(aux, void *, 0x1C) == 0 ||
                FIELD(aux, void *, 0x20) == 0 ||
                FIELD(aux, void *, 0x24) == 0)
                goto allocation_failed;
            if (FIELD(aux, void *, 0x30) != 0)
                goto allocation_ready;
        }
allocation_failed:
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
        }
        current = FIELD(unit, MovementAux *, 0xA0);
        if (current != 0) {
            resource_free(current);
            FIELD(unit, MovementAux *, 0xA0) = 0;
        }
        return;
allocation_ready:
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
    if (FIELD(unit, void *, 0x68) != 0) {
        func_0012C788(D_800E7AB9, unit, context, 0);
        return;
    }

    aux = current;
    if (unit->bytes_90[1] == 1 && FIELD(unit, s32, 0x84) != -1) {
        if (FIELD(FIELD(aux, u8 *, 0x1C), u8, unit->home_tile) == 0) {
            if ((unit->bytes_b8[0] & 0xF0) != 0x10) {
                unit->bytes_b8[0] = 0x10;
                unit->bytes_b8[1] = 2;
                func_001072B8(unit);
                FIELD(unit, s32, 0x84) = -1;
            }
        }
    } else if ((unit->flags & 0x204) == 4) {
        /* This volatile view keeps the observed byte read before the word
         * read. It adds no access and asserts no original qualifier or
         * concurrent access policy. */
        u8 expectedCount = FIELD(unit, volatile u8, 0x20);
        s32 index = FIELD(unit, s32, 0x24);
        if (index == expectedCount &&
            FIELD(FIELD(aux, u8 *, 0x1C), u8,
                  *(s32 *)((u32)unit + (index << 2) + 0x54)) == 0) {
            if ((unit->bytes_b8[0] & 0xF0) != 0x10) {
                s32 position;
                MapUnit **slot;
                u8 *point;
                unit->bytes_b8[0] = 0x10;
                unit->bytes_b8[1] = 2;
                func_001072B8(unit);
                position = FIELD(unit, s32, 0x24) - 1;
                slot = &g_map_unit_ptrs[FIELD(unit, s32, 0x80)];
                point = (u8 *)unit + position * 12;
                FIELD(point, f32, 0x28) = (*slot)->pos[0];
                FIELD(point, f32, 0x2C) = (*slot)->pos[1];
                FIELD(point, f32, 0x30) = (*slot)->pos[2];
                FIELD(unit, s32, 0x58 + position * 4) = (*slot)->map_cell;
            }
        }
    }
    if ((unit->bytes_b8[0] & 0xF0) == 0x10 &&
        unit->bytes_b8[1] != 0)
        return;
    {
        s32 *list;
        if (unit->bytes_90[1] == 1 && FIELD(unit, s32, 0x84) != -1)
            list = func_00107D60(unit->map_cell, unit->home_tile,
                                FIELD(aux, s32 *, 0x24));
        else
            list = func_00107D60(unit->map_cell,
                                *(s32 *)((u32)unit + (FIELD(unit, s32, 0x24) << 2) + 0x54),
                                FIELD(aux, s32 *, 0x24));
        if (list != 0) {
            FIELD(unit, s32 *, 0x68) = list;
            resource_free(FIELD(aux, void *, 0x1C));
            FIELD(aux, void *, 0x1C) = 0;
            resource_free(FIELD(aux, void *, 0x20));
            FIELD(aux, void *, 0x20) = 0;
            resource_free(FIELD(aux, void *, 0x24));
            FIELD(aux, void *, 0x24) = 0;
            resource_free(FIELD(aux, void *, 0x30));
            FIELD(aux, void *, 0x30) = 0;
            func_0011AECC(unit);
            FIELD(unit, s32, 0x6C) = 1;
        }
    }
    return;

}
