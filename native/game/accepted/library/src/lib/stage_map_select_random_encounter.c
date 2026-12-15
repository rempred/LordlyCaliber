/*
 * Test eligible squads for a random encounter using stage and terrain tables.
 * Queue camera action 0x2E at the chosen squad's position for a nonzero result.
 */
#include "game/stage_map_camera.h"
#include "game/stage_map_camera_pointer.h"
#include "common/syncprintf.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"

extern u8 D_8018F481, D_800E7AC3;
#include "game/stage_map_parameters.h"
extern u8 D_802305CC, D_802305CD;
extern u16 D_802305C0;
extern volatile s32 D_801F0E00;
extern s32 D_801F0E04;
extern s32 D_801F0DE0, D_801F0DFC, D_801F3610;
extern u8 D_801F365D, D_801976BA, D_801968BD;
extern u8 g_scenario_resource_containers[];
#include "game/stage_map_encounter_choices.h"
extern const u8 D_801ED740[];
extern const char D_801F0AA0[];
extern s32 stage_is_id_3f_to_42(void);
extern s32 func_0005c110(s32);
extern u32 func_00022e60(void);
extern s32 map_unit_squad_has_equipment(void *, u16);

/* KMC keeps the original bound snapshot when this helper's reduced-bound
 * result is unused. The caller advances its two outer counters itself. */
static __inline__ s32 remove_candidate(u8 *candidates, u8 *next, s32 index, s32 last)
{
    if (index < last) {
        {
            /* KMC needs index-first addition for both cursors. */
            u8 *to = (u8 *)((u32)index + (u32)candidates);
            u8 *from = (u8 *)((u32)index + (u32)next);

        copy_loop:
            *to = *from++;
            index++;
            to++;
            if (index < last) {
                goto copy_loop;
            }
        }
    }
    last--;
    return last;
}

void func_0013C060(void)
{
    u8 candidates[30];
    s32 index;
    s32 remaining;
    register s32 last;
    s32 selected;
    s32 weight;
    s32 row;
    s32 value;
    s32 enabled;
    u32 threshold;
    u32 interval;
    MapUnit *unit;
    /* A separate position pointer keeps the request stores ahead of the camera loads. */
    float *position;
    u8 *lookup;
    u8 **lookup_table;
    const u8 *value_table;
    u8 *initial;
    s32 initial_index;
    u8 *candidate_base;
    u8 *candidate_next;
    register volatile u8 *selector;

    if (D_801E7E10[D_8018F481].encounter_index < 3) {
        return;
    }
    if (stage_is_id_3f_to_42() && D_8018F481 == 0x3F && D_802305CD) {
        MapUnit *early_unit;
        s32 early_value, early_index;
        void *early_parameter;
        register s32 early_code;

        D_801F0E00 = D_802305CC;
        early_index = D_801F0E00;
        /* KMC barrier: preserves early_value load and store scheduling. */
        do {
            early_value = D_802305C0;
        } while (0);
        early_parameter = D_8018F58C;
        early_unit = g_map_unit_ptrs[early_index];
        early_value += 0x100;
        early_code = 0x2E;
        D_801F0E04 = early_value;
        position = early_unit->pos;
        stage_map_begin_camera_action(position[0], position[1], position[2],
                                      early_parameter, early_code);
        return;
    }
    if (D_801F0DE0 || D_801F0DFC || D_801F3610 ||
        (D_801F365D & 2) || (D_801976BA & 1) || D_801968BD) {
        return;
    }

    /* Keeping the divisor across the query retains the retail DIVU form. */
    interval = 72000;
    enabled = func_0005c110(0x11);
    threshold = 50;
    if (!enabled) {
        threshold = 10;
    }
    if (func_00022e60() % interval > threshold) {
        return;
    }
    initial_index = 29;
    initial = candidates + 29;
    do {
        *initial = initial_index;
        initial_index--;
        /* KMC barrier: preserves reverse pointer register allocation priority. */
        do {
            initial = (u8 *)((u32)initial - 1);
        } while (0);
    } while (initial_index >= 0);
    /* These invariant bases rematerialize in T0; selector stays in S8. */
    lookup_table = (u8 **)g_scenario_resource_containers;
    value_table = D_801ED760.choices[0];
    remaining = 30;
    candidate_base = candidates;
    /* KMC barrier: keeps selector pinned in $s8 across candidate_loop. */
    do {
        selector = &D_800E7AC3;
    } while (0);
    candidate_next = candidates + 1;
    /* KMC barrier: preserves candidate_loop register allocation and backedge codegen. */
    do {
        last = 29;
    candidate_loop:
        /* KMC barrier: preserves register allocation for index and remaining. */
        do {
            index = (s32)func_00022e60() % remaining;
        } while (0);
        selected = candidate_base[index];
        if ((u32)selected >= 30) {
            func_00023940((const char *)D_801F0AA0);
        }
        unit = g_map_unit_ptrs[selected];
        if ((unit->flags & 0x60011) == 0x40011 &&
            unit->word_78 == 0 && !func_0012DA9C(unit) &&
            func_0012DA10(unit)) {
            lookup = lookup_table[*selector];
            weight = D_801ED740[lookup[unit->map_cell]];
            if (map_unit_squad_has_equipment(unit, 0xF2)) {
                weight *= 2;
            }
            if ((s32)func_00022e60() % 100 < weight) {
                s32 random;
                s32 kind;
                u8 *values;
                s32 offset, biased;

                /* KMC barrier: prevents early row scheduling and preserves parity ADD order. */
                do {
                    row = D_801E7E10[D_8018F481].encounter_index - 3;
                    random = (s32)func_00022e60();
                    offset = unit->map_cell;
                    offset = lookup[offset];
                    kind = D_801ED760.kind[offset];
                    offset = (u32)random >> 31;
                    biased = random + offset;
                    offset = biased;
                    offset >>= 1;
                    offset *= 2;
                    random -= offset;
                    offset = row * 4;
                    offset += row;
                    offset *= 4;
                    /* Keep the row offset first in the KMC addition. */
                    values = (u8 *)((u32)offset + (u32)value_table);
                    values += random;
                    kind *= 2;
                    values += kind;
                    value = *values;
                } while (0);

                if (value != 0) {
                    D_801F0E04 = value + 0x100;
                    D_801F0E00 = selected;
                    position = unit->pos;
                    stage_map_begin_camera_action(position[0], position[1], position[2],
                                                  D_8018F58C, 0x2E);
                    return;
                }
            }
        }
        if (index != 29) {
            remove_candidate(candidate_base, candidate_next, index, last);
        }
        remaining--;
        last--;
        if (remaining != 0) {
            goto candidate_loop;
        }
    } while (0);
}
