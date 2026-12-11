#include "game/stage_map_commands.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_request.h"
#include "game/stage_map_command_data.h"
#include "game/runtime_unit_source.h"
#include "game/unit_record_lookup.h"
#include "game/unit_cleanup.h"

typedef float f32;
typedef struct {
    u8 pad00[0x28];
    struct { f32 x, y, z; } points[3];
} UnitWaypoints;
#define UNIT_WAYPOINTS(u) (((UnitWaypoints *)(u))->points)
#define FIELD(p, type, offset) (*(type *)((u8 *)(p) + (offset)))
extern s32 D_801F0DF8, D_801F0DE0, D_801F0DF0, D_801F0DF4;
extern s32 D_801F3658, D_801F0BA8, D_801F0E04, D_801F0E00, D_801F1074;
extern s32 *D_801F0BB0[];
extern u8 D_801F365D, D_801F105E[], D_801F105F[], D_801F3680, D_801F3674;
extern u8 D_801F1078[], D_800E9C16;
extern u16 D_801F36D0;
extern s32 D_801F36C0[], D_801F36C4, D_801F36C8, D_801F36CC;
extern f32 D_801F0D98, D_801F0D9C, D_801F0DA0, D_801F0DA4, D_801F0DC8, D_801F0DD0;
extern void *D_8018F500, *D_801AB850;
extern u8 D_801971F2[], D_80193BD1[];
extern void *D_8018F58C;
typedef struct { signed short primary : 8, secondary : 8; } States;
extern States D_801F0E12[];
extern s8 D_801F0E13;
extern u16 *D_800C4BDC, *D_800E8108, *D_801F0CA0;
extern void func_0011D8D4(s32), func_0011D5EC(s32);
extern void func_00131050(void);
struct Q7Unit;
extern void func_0013A3D8(struct Q7Unit *, s32);
extern void func_0011DA44(s32 *), func_0011DB44(s32 *);
extern s32 stage_map_check_cell_passable(f32, f32, s32), func_00108AA0(f32, f32, s32);
extern s32 func_0005c110(s32);
extern void func_0015DF10(u32);
extern s32 *func_0012DC0C(s32 *, s32);
extern s32 func_00156F38(void *, s32 *, s32), func_00156E90(u8);

/* KMC folds base + 1 into a separate absolute store. Subtracting the byte
 * offset from the unsigned negative address keeps the pair in one base register. */
#define SECOND_STATE(pair) (*(s8 *)(-(-(u32)(pair) - 1U)))

void func_0011F6A8(void)
{
    s32 primary_state, secondary_state;
    States *states = D_801F0E12;
    s32 hit, target, selection_code, count;

    MapUnit *unit;
    void *record;
    primary_state = states->primary;
    secondary_state = states->secondary;
    if (primary_state) {
        func_0011DA44(&primary_state);
        states->primary = primary_state;
        SECOND_STATE(states) = secondary_state;
        return;
    }
    if (secondary_state) {
        func_0011DB44(&secondary_state);
        states->primary = primary_state;
        SECOND_STATE(states) = secondary_state;
        return;
    }
    hit = stage_map_check_cell_passable(D_801F0DC8, D_801F0DD0, D_801F3658);
    if (hit >= 0) {
        D_801F0DE8[0] = 1;
    } else if (D_801F105E[0] == 1 && ((**D_801F0BB0 != -1) & (hit == -1))) {
        D_801F0DE8[0] = D_801F105E[0];
    } else {
        D_801F0DE8[0] = 2;
    }
    target = func_00108AA0(FIELD(D_801AB850, f32, 8), FIELD(D_801AB850, f32, 12), 1);
    if ((target != -1) & (target != 99)) {
        D_801F0DE8[0] = 3;
    } else if (target == 99 && D_801F105E[0] == 1) {
        D_801F0DE8[0] = 1;
    } else if (D_801F36CC != -1 || (FIELD(g_map_unit_ptrs[D_801F3658], u32, 0) & 0x204) == 4) {
        D_801F0DE8[0] = 3;
    }

    unit = g_map_unit_ptrs[D_801F3658];
    if (*D_800C4BDC & D_801F0CA0[1]) {
        if (unit->field_20) {
            if ((unit->flags & 0x204) == 4) unit->flags &= ~4;
            unit->flags &= ~0x200;
            D_801F36C0[unit->field_20] = -1;
            --unit->field_20;
            if (*D_801F0DE8 == 3) *D_801F0DE8 = 1;
        } else {
            D_801F36C4 = D_801F36C8 = D_801F36CC = -1;
            D_801F365D |= 1;
            func_00105C78((Unit105 *)unit);
            if (unit->flags & 0x40) {
                unit = g_map_unit_ptrs[D_801F1074];
                D_801F3658 = D_801F1074;
                D_801F1074 = -1;
            }
            D_801F0DE8[0] = 0;
            func_0010D484(unit->pos[0], unit->pos[1], FIELD(unit, f32, 16), D_8018F58C, 0);
        }
        func_0015DF10(1);
    } else if (*D_800C4BDC & D_801F0CA0[0]) {
        if (D_801F0DE8[0] == 3) {
            unit->target_angle = unit->angle;
            func_0015DF10(6);
            if (target != 99) {
                D_801F365D |= 1;
                if (func_0005c110(31) && (*D_800E8108 & D_801F0CA0[11])) {
                    unit->pos[0] = UNIT_WAYPOINTS(unit)[unit->field_20 - 1].x;
                    unit->pos[1] = UNIT_WAYPOINTS(unit)[unit->field_20 - 1].y;
                    FIELD(unit, f32, 16) = UNIT_WAYPOINTS(unit)[unit->field_20 - 1].z;
                    unit->map_cell = ((s32)((FIELD(unit, f32, 16) - D_801F0D9C) * 64.0f / (D_801F0DA4 - D_801F0D9C)) << 6)
                                         + (s32)((unit->pos[0] - D_801F0D98) * 64.0f / (D_801F0DA0 - D_801F0D98));
                    func_0011D5EC(0);
                    func_0010746C(unit);
                    unit->flags &= ~0x800000;
                    unit->word_78 &= ~1;
                } else if (!(unit->flags & 0x40)) {
                    func_0011D5EC(0);
                    unit->word_78 &= ~1;
                    return;
                } else {
                    unit->bytes_b4[1] = 255;
                    D_801F365D |= 1;
                    D_801F0E00 = D_801F3658;
                    D_801F0E04 = func_0012E968(unit);
                    func_0011D5EC(0);
                    unit->word_78 &= ~1;
                }
            } else if (!(unit->flags & 0x40)) {
                selection_code = (u8)func_801E5730(unit);
                if (selection_code) {
                    if (D_800E9C16 == 2) {
                        D_801F0DE0 = 45;
                        D_801F0DE8[0] = 0;
                        D_801F36D0 = 366;
                        D_8018F500 = func_0012E7E8(unit);
                        D_801F3680 = 14;
                        D_801F365D |= 1;
                        D_801F0E00 = unit->squad_index;
                        D_801F0E04 = selection_code;
                        func_00131050();
                        func_000ec838(0, (u16)(D_801F36D0 + func_801DCF90(unit)), 160, 120, 160, 50,
                                     D_80193BD1[D_801971F2[unit->squad_index * 25] * 56], 0, 0);
                    } else if (D_800E9C16 == 1) {
                        D_801F0DE0 = 9;
                        D_801F0DE8[0] = 0;
                        D_801F36D0 = 44;
                        D_8018F500 = func_0012E7E8(unit);
                        D_801F3680 = 14;
                        D_801F3674 = 2;
                        D_801F365D |= 1;
                        D_801F0E00 = unit->squad_index;
                        D_801F0E04 = selection_code;
                    } else {
                        func_0013A3D8((struct Q7Unit *)unit, ((u8 *)&unit->words_7c[0])[3]);
                        func_001072B8(unit);
                        unit->bytes_90[0] = 0;
                        unit->bytes_90[2] = 0;
                        unit->bytes_90[1] = 0;
                        unit->words_7c[1] = unit->words_7c[2] = -1;
                        unit->flags &= ~0x800000;
                    }
                } else if (func_0012DA10(unit)) {
                    func_0011D8D4(0);
                } else {
                    /* Retail writes only bytes 2 and 3 before passing all six by value. */
                    Arg167 request;
                    request.b[2] = 0;
                    request.b[3] = 0;
                    func_0016B3BC(request, 0);
                    {
                        u32 flags = unit->flags;
                        primary_state = 1;
                        unit->flags = flags & ~0x800000;
                    }
                }
            } else {
                unit->bytes_b4[1] = 255;
                D_801F365D |= 1;
                D_801F0E00 = D_801F3658;
                D_801F0E04 = func_0012E968(unit);
                func_0011D8D4(0);
            }
        } else if (D_801F0DE8[0] == 1) {
            D_801F0DE0 = 8;
            D_801F0DF0 = 0;
            D_801F365D |= 1;
            if (D_801F105E[0] == 1) {
                s32 i;
                count = 0;
                for (i = 0; ; ++i) {
                    s32 index = (*D_801F0BB0)[i];
                    if (index == -1) break;
                    if (!(FIELD(g_map_unit_ptrs[index], s32, 0) & 8)) ++count;
                }
            } else {
                count = 0;
            }
            D_801F1078[unit->field_20] = 0;
            if (D_801F105E[0] == 0 && D_801F0BA8 != -1) {
                ++count;
                D_801F1078[unit->field_20] = 1;
            }
            D_801F0DF8 = count;
            if (!count) D_801F0DF4 = hit;
            record = 0;
            if (D_801F105E[0] == 0 && D_801F0BA8 != -1) record = &D_801951B0[D_801F0BA8];
            if (D_801F0DF8 >= 2) {
                *D_801F0BB0 = func_0012DC0C(*D_801F0BB0, 1);
                func_00131050();
                func_00156F38(record, *D_801F0BB0, -1);
            }
            func_0015DF10(6);
        } else func_0015DF10(9);
    } else if (*D_800C4BDC & (D_801F0CA0[10] | D_801F0CA0[2])) {
        s32 next_mode = 1;
        switch (D_801F105E[0]) {
        case 0: break;
        case 1: next_mode = 2; break;
        }
        secondary_state = 1;
        D_801F365D |= 1;
        func_00131050();
        func_00156E90(next_mode);
    } else if (*D_800C4BDC & D_801F0CA0[11]) {
        if (++D_801F105E[0] >= 3) D_801F105E[0] = 0;
        func_0015DF10(6);
    } else if (*D_800C4BDC & D_801F0CA0[15]) {
        D_801F105F[0] ^= 1;
        func_0015DF10(6);
    }
    D_801F0E12[0].primary = primary_state;
    D_801F0E13 = secondary_state;
}
