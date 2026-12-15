/*
 * Coordinate casting effects shared by Thunderbird, Fenrir and related
 * spells. Fade and restore one side, dispatch targets in eight slots via
 * func_0026F578 and build radial draw geometry.
 */
#include "game/effect_setup_lists.h"
#include "game/effect_callbacks_p02.h"
#include "game/effect_dispatch_e07.h"
#include "game/effect_geometry_e05.h"
#include "game/effect_math_e04.h"
#include "game/effect_presentation_p06_internal.h"

typedef struct P02ObjectF1E0 {
    u8 unknown_00[0xAB];
    u8 value_AB, value_AC;
} P02ObjectF1E0;

typedef struct P02EntryF1E0 {
    P02ObjectF1E0 *value_00;
    u8 value_04, value_05;
    u16 unknown_06;
} P02EntryF1E0;

typedef struct P02StateF1E0 {
    s32 value_00;
    P02EntryF1E0 value_04[10];
    s32 value_54, value_58;
} P02StateF1E0;

/* This dispatcher supplies a fourth ordinal argument; some retail creators
 * do not consume it. Keep that physical call interface explicit. */
typedef void *(*P02CreateF578)(s16, u32, u32, s32);

typedef struct P02ParametersF578 {
    s16 value_00;
    u8 value_02, unknown_03;
    u8 *value_04;
    P02CreateF578 value_08;
} P02ParametersF578;

typedef struct P02SlotF578 {
    u32 value_00;
    void *value_04;
} P02SlotF578;

typedef struct P02StateF578 {
    P02ParametersF578 value_00;
    s32 value_0C, value_10, value_14, value_18;
    P02SlotF578 value_1C[8];
} P02StateF578;

typedef struct P02Vec3 { float x, y, z; } P02Vec3;

typedef struct P02SlotF990 {
    u8 unknown_00[8];
    float value_08;
    u8 unknown_0C[8];
    float value_14[16];
    u16 unknown_54;
    u16 value_56, value_58, value_5A, value_5C;
    u16 value_5E, value_60, value_62;
    void *value_64;
    u16 value_68, value_6A;
} P02SlotF990;

typedef struct P02SecondF990 {
    u8 unknown_00[0x14];
    float value_14[16];
    u8 value_54, value_55, value_56, value_57;
    u16 value_58, value_5A, value_5C, value_5E;
} P02SecondF990;

typedef struct P02ThirdF990 {
    u8 unknown_00[0x14];
    float value_14[16];
    void *value_54;
} P02ThirdF990;

typedef struct P02OtherF990 {
    u32 unknown_00;
    s32 value_04, value_08, value_0C;
    u8 unknown_10[8];
    float value_18[16];
    u8 value_58, value_59, value_5A, value_5B, value_5C, unknown_5D;
    u16 value_5E, value_60, value_62;
} P02OtherF990;

typedef struct P02RenderF990 {
    u8 unknown_00[0xA];
    u16 flags_0A;
} P02RenderF990;

typedef struct P02StateF990 {
    u8 unknown_00[8];
    s32 value_08;
    u32 unknown_0C;
    P02Vec3 value_10, value_1C;
    P02SlotF990 *value_28;
    P02SecondF990 *value_2C;
    P02ThirdF990 *value_30;
    P02OtherF990 *value_34;
    P02RenderF990 *value_38;
    u8 unknown_3C[0x10];
    s32 value_4C;
    void *value_50;
} P02StateF990;

typedef struct P02SlotFBF0 {
    u8 unknown_00[0x56];
    u16 value_56, unknown_58, unknown_5A, value_5C;
} P02SlotFBF0;

typedef struct P02OtherFBF0 {
    u8 unknown_00[0x60];
    u16 value_60;
} P02OtherFBF0;

typedef struct P02RenderFBF0 {
    u8 unknown_00[0x1C];
    float value_1C[16];
} P02RenderFBF0;

/* Separate views retain retail's repeated integer accesses and direct FP
 * conversion with this compiler; original volatile qualification is unproven. */
typedef union P02CounterFBF0 { volatile s32 word; s32 value; } P02CounterFBF0;

typedef struct P02StateFBF0 {
    P02CounterFBF0 value_00;
    s32 value_04, value_08, value_0C;
    P02Vec3 value_10, value_1C;
    P02SlotFBF0 *value_28, *value_2C;
    void *value_30;
    P02OtherFBF0 *value_34;
    P02RenderFBF0 *value_38;
    float value_3C;
    P02Vec3 value_40;
    s32 value_4C;
    void *value_50;
} P02StateFBF0;

extern s32 p02_word_80220F68[];
extern s32 p02_word_80220F6C[];
extern P02ParametersF578 p02_parameters_80220F68;
extern P02Vec3 p02_data_802209C8;
extern float p02_data_802209D4[3];
extern void *D_801D0770;
extern u32 p02_word_80220F78[];
extern float p02_f32_80220F6C[];
extern float p02_f32_80220F70[];
extern float p02_f32_80220F74[];

extern void bzero(void *, int);

s32 func_0026F1E0(u16 message, P02StateF1E0 *state)
{
    s32 result = 0;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    /* Keep the real iterators/object values local to each phase; sharing
     * them across cases changes the pinned compiler's register allocation. */
    case 0x100: {
        s32 index, count;
        s32 *parameters;
        P02ObjectF1E0 *object;
        parameters = p02_word_80220F68;
        /* The separate initializations retain the retail setup order. */
        index = 0;
        state->value_54 = p02_word_80220F6C[0];
        count = 0;
        for (; index < 20; ++index) {
            object = battle_roster_lookup_actor(index);
            if (object && battle_actor_is_side_zero(object) == parameters[0]) {
                state->value_04[count].value_00 = object;
                state->value_04[count].value_04 = object->value_AB;
                state->value_04[count].value_05 = object->value_AC;
                ++count;
            }
        }
        state->value_00 = count;
        state->value_58 = 0;
        func_00262830(0x1000);
        break;
    }
    case 0x1000: {
        s32 index;
        P02ObjectF1E0 *object;
        if (++state->value_58 >= state->value_54) {
            state->value_58 = state->value_54;
            func_00262830(0x1001);
        }
        for (index = 0; index < state->value_00; ++index) {
            object = state->value_04[index].value_00;
            object->value_AB = state->value_04[index].value_04
                + (-state->value_04[index].value_04 * state->value_58) / state->value_54;
            object->value_AC = state->value_04[index].value_05
                + (-state->value_04[index].value_05 * state->value_58) / state->value_54;
        }
        break;
    }
    case 0x1002: {
        s32 index;
        P02ObjectF1E0 *object;
        if (++state->value_58 >= state->value_54) {
            for (index = 0; index < state->value_00; ++index) {
                object = state->value_04[index].value_00;
                object->value_AB = state->value_04[index].value_04;
                object->value_AC = state->value_04[index].value_05;
            }
            func_00262830(0x101);
        } else {
            for (index = 0; index < state->value_00; ++index) {
                object = state->value_04[index].value_00;
                object->value_AB = (state->value_04[index].value_04 * state->value_58) / state->value_54;
                object->value_AC = (state->value_04[index].value_05 * state->value_58) / state->value_54;
            }
        }
        break;
    }
    case 0x1003:
        state->value_58 = 0;
        func_00262830(0x1002);
        break;
    case 0x1001:
        break;
    }
    return result;
}

void *func_0026F548(s32 first, s32 second)
{
    p02_word_80220F68[0] = first;
    p02_word_80220F6C[0] = second;
    return func_00262AB0((void *)func_0026F1E0);
}

s32 func_0026F578(u16 message, P02StateF578 *state)
{
    s32 result = 0;
    s32 i, count;
    u32 value;
    P02SlotF578 *slot;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        bzero(state, 0x5C);
        state->value_00 = p02_parameters_80220F68;
        state->value_18 = 1;
        func_00262830(0x1000);
        break;
    case 0x1000:
        value = state->value_00.value_04[state->value_10];
        if (value != 0xFF) {
            ++state->value_10;
            slot = &state->value_1C[state->value_14];
            /* Retail tests once, then branches to an unconditional self-loop
             * for an occupied slot; keep that one-test control flow explicit. */
            if (slot->value_04 != 0) {
                for (;;) {
                }
            }
            slot->value_04 = state->value_00.value_08(
                state->value_00.value_00, state->value_00.value_02,
                value, state->value_0C++);
            if (++state->value_14 >= 8)
                state->value_14 = 0;
            --state->value_18;
        } else {
            state->value_18 = 0;
        }
        func_00262830(0x1001);
        /* fall through */
    case 0x1001:
        /* This real initialization order preserves the pinned setup. */
        i = 0;
        count = 0;
        for (; i < 8; ++i) {
            slot = &state->value_1C[i];
            if (slot->value_04) {
                ++count;
                if (!(slot->value_00 & 1)) {
                    if (func_0026285C(slot->value_04, 0x1000)) {
                        slot->value_00 |= 1;
                        ++state->value_18;
                        func_00262830(0x1000);
                    }
                }
                if (func_0026285C(slot->value_04, 0x1001)) {
                    func_0026285C(slot->value_04, 0x101);
                    bzero(slot, 8);
                }
            }
        }
        if (!count && !state->value_18
            && state->value_00.value_04[state->value_10] == 0xFF)
            func_00262830(0x1002);
        break;
    case 0x1003:
        if (*(u16 *)((u8 *)state - 0x1C) == 0x1002)
            result = 1;
        break;
    case 0x1002:
        break;
    }
    return result;
}

void func_0026F7F0(u16 message, P02StateF7F0 *state)
{
    switch (message) {
    case 0: {
        u32 i;
        void *value;
        P02EntryF7F0 *object;
        value = func_00261560(3);
        for (i = 0; i < state->value_50->value_04; ++i) {
            if (state->value_58[i]) {
                state->value_58[i]->value_00 = (s32 (*)(P02EntryF7F0 *))func_00264b50;
                object = state->value_58[i];
                object->value_34 = value;
                object->value_30 = p02_data_80220980;
                object->value_38 = object->value_3A = 0;
                object->value_3C = object->value_3E = 15;
                object->value_40 = object->value_42 = 0;
                object->value_44 = object->value_46 = 15;
            }
        }
        break;
    }
    case 1: {
        s32 i = 0;
        while (!state->value_58[i])
            ++i;
        func_00260C24(state->value_58[i]->value_34);
        break;
    }
    case 2: {
        u32 i;
        P02EntryF7F0 *object;
        for (i = 0; i < state->value_50->value_04; ++i) {
            object = state->value_58[i];
            if (object) {
                object->value_42 = (object->value_42 + 1) & 15;
                object->value_44 = object->value_40 + 16;
                object->value_46 = object->value_42 + 15;
            }
        }
        break;
    }
    }
}

void func_0026F990(void *state_view)
{
    /* This helper uses the documented offset view of its caller's payload. */
    P02StateF990 *state = state_view;
    float matrix[16];
    P02SlotF990 *first;
    P02SecondF990 *second;
    P02ThirdF990 *third;
    P02OtherF990 *other;
    float *first_matrix;
    u32 resource;

    if (state->value_08) {
        state->value_10.x = -1.0f;
    } else {
        state->value_10.x = 1.0f;
    }
    state->value_10.y = state->value_10.z = 0.0f;
    func_0025F530(&state->value_10, &p02_data_802209C8, matrix);
    func_0025F150(matrix, &state->value_1C);
    resource = func_0025F73C(state->value_4C);
    if (state->value_08) {
        state->value_38 = func_00269D7C(0x27, 8, resource, 8, resource,
                                      (void *)func_0026F7F0);
    } else {
        state->value_38 = func_00269B0C(0x27, 8, resource, 8, resource,
                                      (void *)func_00270F10);
    }
    state->value_38->flags_0A |= 0x4000;
    if (state->value_08) {
        state->value_34 = func_00261DA8((void *)func_00267018);
        state->value_34->value_04 = state->value_34->value_08 =
            state->value_34->value_0C = 100000;
        other = state->value_34;
        other->value_5B = 0xFF;
        other->value_5E = 0;
        other->value_58 = other->value_59 = other->value_5A = 0;
        other->value_5C = 0;
        other->value_60 = 0;
        other->value_62 = 0x20;
        func_0025F058(matrix, other->value_18);
    }
    if (!state->value_08) {
        state->value_28 = func_00263120((void *)func_00266484, 1);
        state->value_28->value_08 = 1000.0f;
        first = state->value_28;
        /* Taking this address before setup preserves the retail argument/load
         * order with the pinned compiler, without an extra saved register. */
        first_matrix = first->value_14;
        func_00264fc0((struct E05Header *)state->value_50, (struct E05Descriptor *)&first->value_64);
        first->value_5A = 0x20;
        first->value_5C = 2;
        first->value_56 = 0;
        first->value_58 = 0x40;
        first->value_62 = 0;
        first->value_5E = first->value_68 >> 1;
        first->value_60 = first->value_6A >> 1;
        func_0025F058(matrix, first_matrix);
        state->value_2C = second = func_00263120((void *)func_00266DB0, 1);
        second->value_5C = second->value_5A = second->value_58 = 0;
        second->value_5E = 0x20;
        second->value_54 = second->value_55 = second->value_56 = 0;
        second->value_57 = 0xFF;
        func_0025F058(matrix, second->value_14);
    }
    state->value_30 = third = func_00263120((void *)func_00267038, 0);
    third->value_54 = p02_data_80220910;
    func_0025F080(p02_data_802209D4, matrix, third->value_14);
}

s32 func_0026FBF0(u16 message, P02StateFBF0 *state)
{
    s32 result = 0;
    s32 duration, count, amount, intensity, index;
    P02Vec3 direction;
    void *matrix;
    P02SlotFBF0 *first;

    switch (message) {
    case 0x101:
        if (state->value_0C) {
            func_002623C4(state->value_38);
            func_002630CC(state->value_28);
            func_002630CC(state->value_2C);
            func_002630CC(state->value_30);
            func_00261E30(state->value_34);
        }
        if (D_801D0770 != state->value_50)
            resource_free(state->value_50);
        func_00262B68();
        break;
    case 0x100:
        state->value_08 = p02_word_80220F68[0];
        state->value_1C.x = p02_f32_80220F6C[0];
        state->value_1C.y = p02_f32_80220F70[0];
        state->value_1C.z = p02_f32_80220F74[0];
        index = p02_word_80220F78[0];
        state->value_28 = state->value_2C = state->value_30 = 0;
        state->value_34 = 0;
        state->value_00.word = state->value_0C = 0;
        state->value_04 = 0x40;
        state->value_4C = index;
        state->value_50 = (void *)func_00200474();
        func_00262830(0x1000);
        break;
    case 0x1000:
    case 0x1001:
    case 0x1002:
        break;
    case 0x1003:
        count = state->value_00.word + 1;
        duration = state->value_04 - 30;
        state->value_00.word = count;
        if (count >= duration) {
            state->value_00.word = duration;
            func_00262830(0x1001);
        }
        amount = -180 * state->value_00.word;
        amount /= duration;
        count = state->value_00.word;
        intensity = count * 256;
        intensity -= count;
        intensity /= duration;
        state->value_3C = amount + 200;
        state->value_40.x = state->value_40.z = (float)state->value_00.value / 64.0f;
        state->value_40.y = state->value_3C / 120.0f;
        func_0026CCB4(state->value_1C.x, state->value_1C.y, state->value_1C.z, intensity);
        matrix = state->value_38->value_1C;
        if (!state->value_08) {
            direction.x = 0.0f;
            direction.y = 7.071f;
            direction.z = -7.071f;
        } else {
            direction.x = 0.0f;
            direction.z = 0.0f;
            direction.y = 10.0f;
        }
        func_0025F530(&direction, &state->value_10, matrix);
        func_0025F080(&state->value_40, matrix, matrix);
        func_0025F150(matrix, &state->value_1C);
        if (!state->value_08) goto update_first;
        goto update_other;
    case 0x1004:
        count = state->value_00.word - 1;
        duration = state->value_04 - 30;
        state->value_00.word = count;
        if (count <= 0) {
            state->value_00.word = 0;
            func_00262830(0x1002);
        }
        count = state->value_00.word;
        intensity = count * 256;
        intensity -= count;
        intensity /= duration;
        state->value_40.x = state->value_40.z = (float)state->value_00.value / 64.0f;
        state->value_40.y = state->value_3C / 120.0f;
        func_0026CCB4(state->value_1C.x, state->value_1C.y, state->value_1C.z, intensity);
        matrix = state->value_38->value_1C;
        if (!state->value_08) {
            direction.x = 0.0f;
            direction.y = 7.071f;
            direction.z = -7.071f;
        } else {
            direction.x = 0.0f;
            direction.z = 0.0f;
            direction.y = 10.0f;
        }
        func_0025F530(&direction, &state->value_10, matrix);
        func_0025F080(&state->value_40, matrix, matrix);
        func_0025F150(matrix, &state->value_1C);
        if (state->value_08) goto update_other;
update_first:
        first = state->value_28;
        state->value_2C->value_5C = state->value_00.word + 2;
        first->value_56 = state->value_00.word;
        break;
update_other:
        state->value_34->value_60 = state->value_00.word;
        break;
    case 0x1005:
        if (*(u16 *)((u8 *)state - 0x1C) == 0x1001) result = 1;
        break;
    case 0x1006:
        if (*(u16 *)((u8 *)state - 0x1C) == 0x1002) result = 1;
        break;
    case 0x1007:
    case 0x1008:
        if (!state->value_0C) {
            func_0026F990(state);
            state->value_0C = 1;
        }
        if (message == 0x1007) func_00262830(0x1003);
        else func_00262830(0x1004);
        break;
    }
    return result;
}
