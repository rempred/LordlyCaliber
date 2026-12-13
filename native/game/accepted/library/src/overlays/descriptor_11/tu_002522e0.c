#include "common/types.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_commands_e09.h"
#include "game/effect_math_e04.h"
#include "game/effect_presentation_p04.h"
#include "game/effect_runtime_e03.h"

typedef struct P01Vec3 {
    float x, y, z;
} P01Vec3;

typedef struct P01PositionObject {
    u8 unknown_00[0x1C];
    P01Vec3 value_1C;
} P01PositionObject;

typedef struct P01TransformState {
    u8 *context;
    u8 value_04;
    u8 unknown_05[3];
    P01Vec3 value_08;
    P01Vec3 value_14;
    P01Vec3 value_20;
    float value_2C;
    float value_30;
    float value_34;
    float *value_38;
    float *value_3C;
    float *value_40;
    u32 unknown_44;
    P01PositionObject *object_48;
} P01TransformState;

typedef struct P01RootState {
    u8 *context;
    u32 unknown_04;
    u8 value_08;
} P01RootState;

typedef struct P01ExtendedRootState {
    u8 *context;
    u8 *value_04;
    u8 value_08;
} P01ExtendedRootState;

typedef struct P03LoopState {
    u8 *context;
    u8 *values;
    u8 first;
    u8 unknown_09;
    s16 index;
} P03LoopState;

typedef struct P01TrailState {
    u8 *context;
    u8 value_04;
    u8 unknown_05[3];
    P01Vec3 value_08;
    P01Vec3 value_14;
    P01Vec3 value_20;
    float value_2C;
    float value_30;
    float value_34;
    float *value_38;
    float *value_3C;
    float *value_40;
    s16 counter_44;
    u16 unknown_46;
    P01PositionObject *object_48;
} P01TrailState;

typedef struct P01ResponseObject {
    u8 unknown_00[0xC];
    s32 value_0C;
} P01ResponseObject;

typedef struct P01BytePairState {
    u8 value_00;
    u8 value_01;
} P01BytePairState;

typedef struct P01RepeatedRootState {
    u8 *context;
    u8 *value_04;
    u8 value_08;
    u8 unknown_09;
    s16 counter_0A;
} P01RepeatedRootState;

extern u8 *p01_context_80220F68;
/* Initialization reads this pointer. Child handoffs also write its first byte. */
extern u8 *p01_pointer_80220F6C;
extern u8 p01_data_80209A50[];
extern u8 p01_data_80209A7C[];
extern const P01Vec3 p01_vector_8020A250;
extern u8 p01_data_80209A56[];
extern u8 p01_data_80209A84[];
extern u8 p01_data_80209A62[];
extern u8 p01_data_80209A8C[];
extern u8 p03_data_80209A68[];
extern u8 p03_data_80209A94[];
extern u8 p03_data_80209A9C[];
extern u8 p01_data_80209AA4[];
extern u8 p01_data_80209AAA[];
extern u8 p01_data_80209AD4[];
extern u8 p01_data_80209AB0[];
extern u8 p01_data_80209ADC[];
extern u8 p01_data_80209AE4[];
extern u8 p03_data_80209ACE[];
extern u8 p03_data_80209AEC[];
extern u8 p03_data_80209AF4[];
extern u8 p01_data_80209B02[];
extern u8 p01_data_80209B08[];
extern u8 p01_data_80209B68[];
extern u8 p01_data_80209AFC[];
extern u8 p01_data_80209B0E[];
extern const P01Vec3 p01_vector_8020A25C;
extern u8 p01_data_80209B70[];
extern u8 p01_data_80209B1A[];
extern u8 p01_data_80209B78[];
extern u8 p01_byte_80220F68;
extern u8 p01_byte_80220F69;
extern u8 p01_data_80209B38[];
extern u8 p01_data_80209B3E[];
extern u8 p01_data_80209B44[];
extern u8 p01_data_80209B80[];
extern u8 p01_data_80209B88[];
extern u8 p01_data_80209B4A[];
extern u8 p01_data_80209B50[];
extern u8 p01_data_80209B8C[];
extern u8 p01_data_80209B56[];
extern u8 p01_data_80209B94[];
extern u8 p03_data_80209B5C[];
extern u8 p03_data_80209B9C[];
extern u8 p03_data_80209BA8[];
extern u8 p03_data_80209BA4[];

extern void func_0024CBC8(void *, s16, float, s32);

s32 func_002522E0(u16 message, P01TransformState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->context = p01_context_80220F68;
        state->value_04 = *(u8 *)&p01_pointer_80220F6C;
        func_0024C204(state->context, &state->value_08, 0x20);
        func_0024BF04(state->value_04, &state->value_14, 0);
        func_0024CBC8(state, 4, 1.5f, 0x10);
        state->value_34 = state->value_2C / 19.0f;
        func_00262830(0x1000);
        break;
    case 0x1000:
        state->object_48 = func_0024D180(&state->value_08, p01_data_80209A50);
        func_0024E9BC(0, state->context[0], 0x5B);
        func_0025DB00(state->context, (const struct Func0025DAB0Input *)(p01_data_80209A7C));
        func_00262C64(9, 0x1001);
        break;
    case 0x1001: {
        P01PositionObject *object = state->object_48;
        P01Vec3 output;
        P01Vec3 basis = p01_vector_8020A250;

        if (state->value_2C <= (state->value_30 += state->value_34)) {
            state->value_30 = state->value_2C;
            func_00262C80();
            func_00262C64(5, 0x1002);
        }
        func_0025EE90(&basis,
            func_0026CBDC(state->value_30, 4,
                          state->value_38, state->value_3C, state->value_40),
            &output);
        object->value_1C.x = output.x + state->value_08.x
            + state->value_30 * state->value_20.x;
        object->value_1C.y = output.y + state->value_08.y
            + state->value_30 * state->value_20.y;
        object->value_1C.z = output.z + state->value_08.z
            + state->value_30 * state->value_20.z;
        func_0026CCB4(object->value_1C.x, object->value_1C.y,
                      object->value_1C.z, 0xFF);
        break;
    }
    case 0x1002:
        func_0024CD40(state);
        func_002628E4(0x101);
        break;
    }
    return 0;
}

/* The scalar context store keeps the subsequent shared load in order. */
s32 func_00252548(u16 message, P01RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->value_08 = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p01_context_80220F68 = state->context;
        *(u8 *)&p01_pointer_80220F6C = state->value_08;
        func_00262AB0((void *)func_002522E0);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, p01_data_80209A56);
        func_0024DA10(state->value_08, p01_data_80209A56 + 6);
        func_0024E9BC(0, state->context[0], 0x5C);
        func_0025CAF0(state->value_08, 0xA, 5);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_80209A84);
        func_00262C64(0x1C, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002526CC(u16 message, P01ExtendedRootState *state)
{
    P01Vec3 positions[4];
    u8 *values;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        values = p01_pointer_80220F6C;
        state->value_04 = values;
        state->value_08 = values[0];
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p01_context_80220F68 = state->context;
        *(u8 *)&p01_pointer_80220F6C = state->value_08;
        func_00262AB0((void *)func_002522E0);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, p01_data_80209A56);
        func_0024DA10(state->value_08, p01_data_80209A56 + 6);
        func_0024E9BC(0, state->context[0], 0x5E);
        func_0025CAF0(state->value_08, 0xA, 5);
        func_00262C64(0x14, 0x1003);
        break;
    case 0x1003:
        func_0024C57C(state->value_08, positions, 0);
        func_0024DFCC(positions, p01_data_80209A62, 4);
        func_0025CB60((u32)(state->value_04 + 1), 5, 2);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_80209A8C);
        func_00262C64(0x13, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002528B8(u16 message, P03LoopState *state)
{
    u8 value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->values = p01_pointer_80220F6C;
        state->first = state->values[0];
        state->index = 0;
        if ((s16)func_0024BCA0(state->first) != 0) {
            state->index++;
        }
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0025DAB0(state->first, (const Func0025DAB0Input *)p03_data_80209A94);
        func_00262830(0x1002);
        /* fall through */
    case 0x1002:
        value = state->values[state->index];
        if (value != 0xFF) {
            func_0024E490(value, p03_data_80209A68, 3);
            func_0024E9BC(0, state->context[0], 0x61);
            func_0025CAF0(value, 0x1E, 0xA);
            func_0024E898(value, 0xFF);
        }
        state->index++;
        if (state->values[state->index] == 0xFF) {
            func_0025DAB0(value, (const Func0025DAB0Input *)p03_data_80209A9C);
            func_00262C64(0x35, 0x1003);
        } else {
            func_00262C64(0x14, 0x1002);
        }
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00252A9C(u16 message, P01TrailState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->value_04 = *(u8 *)&p01_pointer_80220F6C;
        func_0024C204(state->context, &state->value_08, 0x20);
        func_0024BF04(state->value_04, &state->value_14, 0);
        func_0024CBC8(state, 4, 1.5f, 0);
        state->value_34 = state->value_2C / 12.0f;
        state->counter_44 = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        state->object_48 = func_0024D180(&state->value_08, p01_data_80209AA4);
        func_0024E9BC(0, state->context[0], 0x64);
        func_0025DB00(state->context, (const struct Func0025DAB0Input *)(p01_data_80209AD4));
        func_00262C64(0x11, 0x1001);
        break;
    case 0x1001: {
        P01PositionObject *object = state->object_48;
        P01Vec3 *position = &object->value_1C;
        P01Vec3 output;
        P01Vec3 basis = p01_vector_8020A250;

        if (state->counter_44 == 10) {
            func_00262C80();
        }
        if (state->counter_44 == 12) {
            func_00262C64(5, 0x1002);
        } else {
            if (state->value_2C <= (state->value_30 += state->value_34)) {
                state->value_30 = state->value_2C;
            }
            func_0025EE90(&basis,
                func_0026CBDC(state->value_30, 4,
                              state->value_38, state->value_3C, state->value_40),
                &output);
            object->value_1C.x = output.x + state->value_08.x
                + state->value_30 * state->value_20.x;
            object->value_1C.y = output.y + state->value_08.y
                + state->value_30 * state->value_20.y;
            object->value_1C.z = output.z + state->value_08.z
                + state->value_30 * state->value_20.z;
            if (!(state->counter_44 & 1)) {
                func_0024D180(position, p01_data_80209AAA);
            }
            func_0026CCB4(object->value_1C.x, object->value_1C.y,
                          object->value_1C.z, 0xFF);
        }
        state->counter_44++;
        break;
    }
    case 0x1002:
        func_0024CD40(state);
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00252D64(u16 message, P01RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->value_08 = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p01_context_80220F68 = state->context;
        *(u8 *)&p01_pointer_80220F6C = state->value_08;
        func_00262AB0((void *)func_00252A9C);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, p01_data_80209AB0);
        func_0024E9BC(0, state->context[0], 0x65);
        func_0025CAF0(state->value_08, 5, 0xF);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_80209ADC);
        func_00262C64(0x26, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00252ED0(u16 message, P01ExtendedRootState *state)
{
    u8 *values;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        values = p01_pointer_80220F6C;
        state->value_04 = values;
        state->value_08 = values[0];
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p01_context_80220F68 = state->context;
        *(u8 *)&p01_pointer_80220F6C = state->value_08;
        func_00262AB0((void *)func_00252A9C);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, p01_data_80209AB0 + 18);
        func_0025CAF0(state->value_08, 5, 0xF);
        func_00262C64(3, 0x1003);
        break;
    case 0x1003:
        ((P01ResponseObject *)func_0024DA10(state->value_08, p01_data_80209AB0 + 12))->value_0C = -300;
        ((P01ResponseObject *)func_0024DA10(state->value_08, p01_data_80209AB0 + 6))->value_0C = -400;
        func_0024DA10(state->value_08, p01_data_80209AB0 + 24);
        func_0024E9BC(0, state->context[0], 0x67);
        func_0025CB60((u32)(state->value_04 + 1), 0xA, 5);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_80209AE4);
        func_00262C64(0x2D, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002530C4(u16 message, P03LoopState *state)
{
    u8 value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->values = p01_pointer_80220F6C;
        state->first = state->values[0];
        state->index = 0;
        if ((s16)func_0024BCA0(state->first) != 0) {
            state->index++;
        }
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0025DAB0(state->first, (const Func0025DAB0Input *)p03_data_80209AEC);
        func_00262830(0x1000);
        /* fall through */
    case 0x1002:
        value = state->values[state->index];
        if (value != 0xFF) {
            func_0024DA50(value, p03_data_80209ACE);
            func_0024E9BC(0, state->context[0], 0x6C);
            func_0025CAF0(value, 0x14, 0xA);
            func_0024E898(value, 0xFF);
        }
        state->index++;
        if (state->values[state->index] == 0xFF) {
            func_0025DAB0(value, (const Func0025DAB0Input *)p03_data_80209AF4);
            func_00262C64(0x3A, 0x1003);
        } else {
            func_00262C64(0x14, 0x1002);
        }
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002532A8(u16 message, P01TrailState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->value_04 = *(u8 *)&p01_pointer_80220F6C;
        func_0024BF04(0x21, &state->value_08, 0);
        func_0024BF04(state->value_04, &state->value_14, 0);
        func_0024CBC8(state, 4, 2.5f, 0x10);
        state->value_34 = state->value_2C / 29.0f;
        state->counter_44 = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(0x21, p01_data_80209AFC);
        func_0024E9BC(0, state->context[0], 0x6F);
        func_0025DAB0(0x21, (const Func0025DAB0Input *)p01_data_80209B68);
        func_00262C64(0x1E, 0x1001);
        break;
    case 0x1001:
        state->object_48 = func_0024D180(&state->value_08, p01_data_80209B02);
        func_00262830(0x1002);
        /* The retail launch continues into its first update immediately. */
    case 0x1002: {
        P01PositionObject *object = state->object_48;
        P01Vec3 *position = &object->value_1C;
        P01Vec3 output;
        P01Vec3 basis = p01_vector_8020A25C;

        if (state->counter_44 == 29) {
            func_00262830(0x1003);
        } else {
            if (state->value_2C <= (state->value_30 += state->value_34)) {
                state->value_30 = state->value_2C;
            }
            func_0025EE90(&basis,
                func_0026CBDC(state->value_30, 4,
                              state->value_38, state->value_3C, state->value_40),
                &output);
            object->value_1C.x = output.x + state->value_08.x
                + state->value_30 * state->value_20.x;
            object->value_1C.y = output.y + state->value_08.y
                + state->value_30 * state->value_20.y;
            object->value_1C.z = output.z + state->value_08.z
                + state->value_30 * state->value_20.z;
            if ((s16)(state->counter_44 % 3) == 0) {
                func_0024D180(position, p01_data_80209B08);
            }
            func_0026CCB4(object->value_1C.x, object->value_1C.y,
                          object->value_1C.z, 0xFF);
        }
        state->counter_44++;
        break;
    }
    case 0x1003:
        func_0024CD40(state);
        func_0024E490(state->value_04, p01_data_80209B0E, 2);
        func_0024E9BC(0, state->context[0], 0x70);
        func_0025CAF0(state->value_04, 0xA, 0xA);
        func_00262C64(0xE, 0x1004);
        break;
    case 0x1004:
        func_00262C80();
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00253610(u16 message, P01RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->value_08 = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p01_context_80220F68 = state->context;
        *(u8 *)&p01_pointer_80220F6C = state->value_08;
        func_00262AB0((void *)func_002532A8);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_80209B70);
        func_00262C64(0x13, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00253738(u16 message, P01ExtendedRootState *state)
{
    P01Vec3 positions[4];
    u8 *values;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        values = p01_pointer_80220F6C;
        state->value_04 = values;
        state->value_08 = values[0];
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p01_context_80220F68 = state->context;
        *(u8 *)&p01_pointer_80220F6C = state->value_08;
        func_00262AB0((void *)func_002532A8);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, p01_data_80209B1A + 24);
        func_0024E9BC(0, state->context[0], 0x72);
        func_00262C64(0x11, 0x1003);
        break;
    case 0x1003:
        func_0024C57C(state->value_08, positions, 0);
        func_0024D180(&positions[0], p01_data_80209B1A);
        func_0024D180(&positions[1], p01_data_80209B1A + 6);
        func_0024D180(&positions[2], p01_data_80209B1A + 12);
        func_0024D180(&positions[3], p01_data_80209B1A + 18);
        func_0025CB60((u32)(state->value_04 + 1), 3, 0xA);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_80209B78);
        func_00262C64(0x1E, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00253928(u16 message, P01BytePairState *state)
{
    u8 value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->value_00 = p01_byte_80220F68;
        state->value_01 = p01_byte_80220F69;
        func_00262830(0x1000);
        break;
    case 0x1000:
        if ((s16)func_0024BCA0(state->value_01) == 0) {
            value = func_0024C3EC(state->value_01);
        } else {
            value = state->value_01;
        }
        func_0024DC20(value, (struct Dc20InputRecord *)(p01_data_80209B38), 3);
        func_0024E9BC(0, state->value_00, 0x73);
        func_0025DAB0(state->value_01, (const Func0025DAB0Input *)p01_data_80209B80);
        func_00262C64(0xE, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_01, p01_data_80209B3E);
        func_0025CA7C(state->value_01, p01_data_80209B88);
        func_00262C64(0x20, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_01, p01_data_80209B44);
        func_00262C64(0x26, 0x1003);
        break;
    case 0x1003:
        func_00262C80();
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00253AB4(u16 message, P01ExtendedRootState *state)
{
    u8 *values;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        values = p01_pointer_80220F6C;
        state->value_04 = values;
        state->value_08 = values[0];
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        *(u8 *)&p01_context_80220F68 = state->context[0];
        p01_byte_80220F69 = state->value_08;
        func_00262AB0((void *)func_00253928);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002: {
        s16 count;

        func_0024DC20(state->value_08, (struct Dc20InputRecord *)(p01_data_80209B4A), 2);
        func_0025CAF0(state->value_08, 0xF, 5);
        for (count = 1; state->value_04[count] != 0xFF; count++) {
        }
        if (count >= 2) {
            func_0024E9BC(0, state->context[0], 0x74);
        }
        func_00262C64(9, 0x1003);
        break;
    }
    case 0x1003: {
        s16 index;

        for (index = 1; state->value_04[index] != 0xFF; index++) {
            func_0024DA10(state->value_04[index], p01_data_80209B50);
        }
        func_0025CB60((u32)(state->value_04 + 1), 8, 2);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_80209B8C);
        func_00262C64(0x1A, 0x1004);
        break;
    }
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00253D18(u16 message, P01RepeatedRootState *state)
{
    u8 *values;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        values = p01_pointer_80220F6C;
        state->value_04 = values;
        state->value_08 = values[0];
        state->counter_0A = 1;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        *(u8 *)&p01_context_80220F68 = state->context[0];
        p01_byte_80220F69 = state->value_08;
        func_00262AB0((void *)func_00253928);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002: {
        s16 count;

        func_0024DC20(state->value_08, (struct Dc20InputRecord *)(p01_data_80209B56), 2);
        func_0025CAF0(state->value_08, 0xF, 5);
        for (count = 1; state->value_04[count] != 0xFF; count++) {
        }
        if (count >= 2) {
            func_0024E9BC(0, state->context[0], 0x76);
        }
        func_00262C64(4, 0x1003);
        break;
    }
    case 0x1003: {
        P01Vec3 positions[4];
        s16 positionIndex;

        func_0024C57C(state->value_08, positions, state->counter_0A != 1);
        for (positionIndex = 0; positionIndex < 4; positionIndex++) {
            s16 value = func_0024C2F8(&positions[positionIndex]);

            if (value != -1) {
                s16 index;

                for (index = 1; state->value_04[index] != (u8)value; index++) {
                }
                func_0024DA10(state->value_04[index], p01_data_80209B50);
                func_0025CAF0(state->value_04[index], 8, 2);
            }
        }
        if (state->counter_0A++ < 3) {
            func_00262C64(8, 0x1003);
        } else {
            func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_80209B94);
            func_00262C64(0x1A, 0x1004);
        }
        break;
    }
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025402C(u16 message, P03LoopState *state)
{
    u8 value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->values = p01_pointer_80220F6C;
        state->first = state->values[0];
        state->index = 0;
        if ((s16)func_0024BCA0(state->first) != 0) {
            state->index++;
        }
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0025DAB0(state->first, (const Func0025DAB0Input *)p03_data_80209B9C);
        func_00262830(0x1002);
        /* fall through */
    case 0x1002:
        value = state->values[state->index];
        if (value != 0xFF) {
            func_0024E490(value, p03_data_80209B5C, 2);
            func_0025CA7C(value, p03_data_80209BA4);
            func_0024E9BC(0, state->context[0], 0x77);
            func_0025CAF0(value, 0x14, 0xA);
            func_0024E898(value, 0xFF);
        }
        state->index++;
        if (state->values[state->index] == 0xFF) {
            func_0025DAB0(value, (const Func0025DAB0Input *)p03_data_80209BA8);
            func_00262C64(0x2C, 0x1003);
        } else {
            func_00262C64(0x14, 0x1002);
        }
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}
