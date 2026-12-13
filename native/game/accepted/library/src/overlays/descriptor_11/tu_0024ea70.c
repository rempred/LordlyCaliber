#include "common/types.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_commands_e09.h"
#include "game/effect_math_e04.h"
#include "game/effect_presentation_p04.h"
#include "game/effect_presentation_p06_internal.h"

typedef struct P01Vec3 {
    float x, y, z;
} P01Vec3;

typedef struct P01ChildObject {
    u8 unknown_00[0x1C];
    P01Vec3 value_1C;
    u8 unknown_28[0x0C];
    float value_34;
} P01ChildObject;

typedef struct P01ChildState {
    u8 *context;
    u8 value_04;
    u8 unknown_05[3];
    P01Vec3 value_08;
    P01Vec3 value_14;
    float value_20;
    s16 value_24;
    u16 value_26;
    P01ChildObject *object_28;
} P01ChildState;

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

typedef struct P04RootState {
    u8 *context;
    u8 *pointer;
    u8 value_08;
} P04RootState;

typedef struct P04ListState {
    u8 *context;
    u8 *volatile pointer;
    u8 value_08;
    u8 unknown_09;
    s16 count;
} P04ListState;

typedef struct P01SixByteRecord {
    u8 bytes[6];
} P01SixByteRecord;

typedef struct P01F730State {
    u8 *context;
    u8 value_04;
    u8 unknown_05[3];
    P01Vec3 value_08;
    P01Vec3 value_14;
    float value_20;
    u8 value_24;
    u8 unknown_25;
    s16 value_26;
    s16 value_28;
    s16 value_2A;
    P01SixByteRecord *value_2C;
} P01F730State;

typedef struct P04ShortState {
    u8 *context;
    u8 unknown_04[4];
    u8 value_08;
} P04ShortState;

typedef struct P03LoopState {
    u8 *context;
    u8 *values;
    u8 first;
    u8 unknown_09;
    s16 index;
} P03LoopState;

/* Scalar context stores keep the write ahead of the shared pointer load. */
extern u8 *p01_context_80220F68;
extern u8 *p01_pointer_80220F6C;
extern u8 p01_data_80209780[];
extern u8 p01_data_8020978C[];
extern u8 p01_data_80209792[];
extern u8 p01_data_802097C8[];
extern const double p01_double_8020A240;
extern u8 p01_data_80209786[];
extern u8 p01_data_802097D0[];
extern u8 p01_data_80209798[];
extern u8 p01_data_8020979E[];
extern u8 p01_data_802097D8[];
extern u8 D_802097A4[];
extern u8 D_802097AA[];
extern u8 D_802097B0[];
extern u8 D_802097E0[];
extern u8 D_802097E8[];
extern u8 D_802097B6[];
extern u8 D_802097BC[];
extern u8 D_802097F0[];
extern u8 D_802097F8[];
/* This access view retains the two observed shared-pointer loads. */
extern u8 *volatile D_80220F6C;
extern u8 D_800EB240[];
extern u8 D_802097C2[];
extern u8 D_80209800[];
extern u8 D_80209808[];
extern u8 p01_byte_80220F6D;
extern P01SixByteRecord *p01_pointer_80220F70;
extern P01SixByteRecord p01_records_80209810[];
extern u8 p01_data_80209816[];
extern u8 p01_data_8020984C[];
extern P01SixByteRecord p01_records_8020981C[];
extern u8 p01_data_80209822[];
extern u8 p01_data_80209854[];
extern u8 D_80209828[];
extern u8 D_8020982E[];
extern u8 D_80209834[];
extern u8 D_8020985C[];
extern u8 D_80209864[];
extern u8 D_80209868[];
extern u8 D_8020983A[];
extern u8 D_80209840[];
extern u8 D_80209870[];
extern u8 D_80209878[];
extern u8 D_8020987C[];
extern u8 D_80209846[];
extern u8 D_80209884[];
extern u8 D_8020988C[];
extern u8 p03_data_80209894[];
extern u8 p03_data_802098AC[];
extern u8 p03_data_802098B4[];
extern u8 p03_data_802098A0[];
extern u8 p03_data_802098BC[];
extern u8 p03_data_802098C4[];
extern u8 p03_data_8020989A[];
extern P01SixByteRecord p01_records_802098CC[];
extern u8 p01_data_802098D8[];
extern u8 p01_data_80209920[];
extern u8 p01_data_80209928[];
extern u8 p01_data_802098DE[];
extern u8 p01_data_80209930[];
extern u8 p01_data_80209938[];
extern u8 D_802098E4[];
extern u8 D_802098F0[];
extern u8 D_80209940[];
extern u8 D_80209948[];
extern u8 D_8020990E[];
extern u8 D_80209950[];
extern u8 D_80209958[];
extern u8 D_80209914[];
extern u8 D_80209960[];
extern u8 D_80209968[];

extern u32 func_00022e60(void);
extern float func_001FF7EC(s16, s16);
extern s32 func_00251FF8(u16, u8 *);

s32 func_0024EA70(u32 command, void *payload)
{
    u16 message = (u16)command;
    P01ChildState *state = payload;
    P01Vec3 initial;
    P01Vec3 emitted;
    P01ChildObject *object;
    s16 remainder;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->context = p01_context_80220F68;
        state->value_04 = *(u8 *)&p01_pointer_80220F6C;
        func_0024C204(state->context, &state->value_08, 0x20);
        func_0024BF04(state->value_04, &initial, 0);
        func_0024C7A4(&state->value_14, &initial, &state->value_08);
        state->value_20 = func_0025EF78(&state->value_14);
        func_0025EFC8(&state->value_14);
        state->value_24 = 0x1C;
        state->value_26 = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024D180(&state->value_08, p01_data_80209780);
        func_0024E9BC(0, state->context[0], 0x27);
        func_0025DB00(state->context, (const struct Func0025DAB0Input *)p01_data_802097C8);
        func_00262C64(0xA, 0x1001);
        break;
    case 0x1001:
        state->object_28 = func_0024E510(&state->value_08, p01_data_80209792);
        func_00262C64(8, 0x1002);
        break;
    case 0x1002:
        object = state->object_28;
        if (--state->value_24 < 0) {
            state->value_24 = 0;
        }
        object->value_1C.x += (float)state->value_24 * state->value_14.x;
        object->value_1C.y += (float)state->value_24 * state->value_14.y;
        object->value_1C.z += (float)state->value_24 * state->value_14.z;
        state->value_20 -= (float)state->value_24;
        func_0026CCB4(object->value_1C.x, object->value_1C.y,
                      object->value_1C.z, 0xFF);
        if (state->value_20 < (float)state->value_24) {
            func_00262C80();
            func_00262830(0x1003);
            break;
        }
        if ((state->value_26++ & 1) == 0) {
            s32 paritySign;

            emitted.x = object->value_1C.x;
            emitted.y = object->value_1C.y;
            emitted.z = object->value_1C.z;
            /* This consumer interprets the returned word as signed. */
            remainder = (s16)((s32)func_00022e60() % 7);
            /* Keep the integer multiplier at +1 for odd values and -1 for even values. */
            paritySign = -((remainder & 1) == 0) | 1;
            emitted.z += (float)(paritySign * remainder);
            func_0024D180(&emitted, p01_data_8020978C);
        }
        break;
    case 0x1003: {
        P01ChildObject *current = state->object_28;

        if ((current->value_34 -= p01_double_8020A240) < 0.0f) {
            current->value_34 = 0.0f;
            func_002623C4(state->object_28);
            func_00262830(0x1004);
        }
        break;
    }
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

/* Initialization reads a pointer at 0x80220F6C. The child handoff writes
 * only its first byte. These accesses establish no further layout. */
s32 func_0024EE08(u16 message, P01RootState *state)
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
        func_00262AB0((void *)func_0024EA70);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, p01_data_80209786);
        func_0024E9BC(0, state->context[0], 0x28);
        func_0025CAF0(state->value_08, 8, 5);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_802097D0);
        func_00262C64(0x1C, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024EF74(u16 message, P01ExtendedRootState *state)
{
    P01Vec3 positions[4];
    u8 *value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        value = p01_pointer_80220F6C;
        state->value_04 = value;
        state->value_08 = *value;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p01_context_80220F68 = state->context;
        *(u8 *)&p01_pointer_80220F6C = state->value_08;
        func_00262AB0((void *)func_0024EA70);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, p01_data_80209786);
        func_0024E9BC(0, state->context[0], 0x2A);
        func_0025CAF0(state->value_08, 8, 5);
        func_00262C64(0xE, 0x1003);
        break;
    case 0x1003:
        func_0024DA10(state->value_08, p01_data_8020979E);
        func_00262C64(0x12, 0x1004);
        break;
    case 0x1004:
        func_0024C57C(state->value_08, positions, 0);
        func_0024DFCC(positions, p01_data_80209798, 4);
        func_0025CB60((u32)(state->value_04 + 1), 3, 5);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_802097D8);
        func_00262C64(0x13, 0x1005);
        break;
    case 0x1005:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024F174(u16 message, P04RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_08 = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_08, D_802097A4);
        func_0024E9BC(0, state->context[0], 0x2B);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_802097E0);
        func_00262C64(0x18, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, D_802097AA);
        func_00262C64(5, 0x1003);
        break;
    case 0x1003:
        func_0024DC20(state->value_08, (struct Dc20InputRecord *)(D_802097B0), 0);
        func_0025CAF0(state->value_08, 5, 5);
        func_0025CB60((u32)(state->pointer + 1), 10, 0);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_802097E8);
        func_00262C64(0x1D, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024F334(u16 message, P04RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_08 = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_08, D_802097A4);
        func_0024E9BC(0, state->context[0], 0x2C);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_802097F0);
        func_00262C64(0x18, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, D_802097B6);
        func_00262C64(5, 0x1003);
        break;
    case 0x1003:
        func_0024DC20(state->value_08, (struct Dc20InputRecord *)(D_802097BC), 0);
        func_0025CAF0(state->value_08, 10, 5);
        func_0025CB60((u32)(state->pointer + 1), 15, 0);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_802097F8);
        func_00262C64(0x2C, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024F4F4(u16 message, P04ListState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100: {
        u8 first;
        u8 *base;

        *(u8 **)state = p01_context_80220F68;
        state->pointer = D_80220F6C;
        first = *D_80220F6C;
        base = state->pointer;
        /* Capture the byte before potentially aliasing state writes. */
        state->count = 0;
        state->value_08 = first;
        if (*base != 0xFF) {
            s32 end = 0xFF;
            u8 *cursor = base;
            do {
                cursor++;
                state->count++;
            } while (*cursor != end);
        }
        func_00262830(0x1000);
        break;
    }
    case 0x1000: {
        s16 next = state->count == 1 ? 0x1001 : 0x1002;

        state->count = 0;
        func_0025C8A4(state->context);
        func_00262C64(-1, next);
        break;
    }
    case 0x1001:
        func_0024DA10(state->value_08, D_802097C2);
        func_0024E9BC((s32)D_800EB240, state->context[0], 0x2D);
        func_0025CAF0(state->value_08, 8, 5);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_80209800);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_80209808);
        func_00262C64(0x1C, 0x1003);
        break;
    case 0x1002: {
        u8 value = state->pointer[state->count];

        if (value != 0xFF) {
            func_0024DA10(value, D_802097C2);
            func_0024E8DC(state->context[0], 0x2D);
            func_0025CAF0(value, 8, 5);
        }
        if (state->pointer[++state->count] == 0xFF) {
            func_00262C64(0x1C, 0x1003);
        } else {
            func_00262C64(5, 0x1002);
        }
        break;
    }
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024F730(u32 command, void *payload)
{
    u16 message = (u16)command;
    P01F730State *state = payload;
    P01Vec3 initial;
    P01Vec3 *point;
    s16 index;
    s16 noise;
    u16 next;
    s32 alpha;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->value_04 = *(u8 *)&p01_pointer_80220F6C;
        state->value_24 = p01_byte_80220F6D;
        state->value_2C = p01_pointer_80220F70;
        if (state->value_24 & 1) {
            state->value_2A = 3;
            state->value_26 = 0x26;
        } else {
            state->value_2A = 1;
            state->value_26 = 0x13;
        }
        state->value_28 = 1;
        func_0024C204(state->context, &state->value_08, 0);
        func_0024BF04(state->value_04, &initial, 0);
        func_0024C7A4(&state->value_14, &initial, &state->value_08);
        state->value_20 = func_0025EF78(&state->value_14);
        func_0025EFC8(&state->value_14);
        func_00262830(0x1000);
        break;
    case 0x1000:
        if (state->value_24 & 1) {
            noise = 0;
            index = 0;
        } else {
            index = state->value_28 % 2;
            noise = (s32)func_00022e60() % 10;
        }
        point = func_0024CDD8(&state->value_2C[index]);
        point->x = state->value_08.x
            + (float)(state->value_26 * state->value_28) * state->value_14.x
            + (float)noise;
        point->z = state->value_08.z
            + (float)(state->value_26 * state->value_28) * state->value_14.z
            + (float)noise;
        point->y = func_001FF7EC((s16)point->x, (s16)point->z);
        state->value_28++;
        next = 0x1000;
        if ((state->value_20 -= (float)state->value_26) <= (float)state->value_26) {
            next = 0x1001;
        }
        if (state->value_24 & 1) {
            alpha = state->value_28 * 255 / 4;
            if (alpha > 255) {
                alpha = 255;
            }
            func_0026CCB4(point->x, point->y, point->z, (s16)alpha);
        }
        func_00262C64(state->value_2A, next);
        break;
    case 0x1001:
        func_00262C80();
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024FA70(u16 message, P01RootState *state)
{
    u8 value;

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
        value = state->value_08;
        p01_byte_80220F6D = 1;
        p01_pointer_80220F70 = p01_records_80209810;
        *(u8 *)&p01_pointer_80220F6C = value;
        func_00262AB0((void *)func_0024F730);
        func_0024E9BC(0, state->context[0], 0x31);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, p01_data_80209816);
        func_0024E9BC(0, state->context[0], 0x32);
        func_0025CAF0(state->value_08, 5, 0xA);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_8020984C);
        func_00262C64(0x1C, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024FC0C(u16 message, P01ExtendedRootState *state)
{
    P01Vec3 positions[4];
    u8 *value;
    u8 byte;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        value = p01_pointer_80220F6C;
        state->value_04 = value;
        state->value_08 = *value;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p01_context_80220F68 = state->context;
        byte = state->value_08;
        p01_byte_80220F6D = 1;
        p01_pointer_80220F70 = p01_records_8020981C;
        *(u8 *)&p01_pointer_80220F6C = byte;
        func_00262AB0((void *)func_0024F730);
        func_0024E9BC(0, state->context[0], 0x33);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, p01_data_80209816);
        func_0024E9BC(0, state->context[0], 0x34);
        func_0025CAF0(state->value_08, 5, 0xA);
        func_00262C64(0x14, 0x1003);
        break;
    case 0x1003:
        func_0024C57C(state->value_08, positions, 0);
        func_0024DFCC(positions, p01_data_80209822, 4);
        func_0025CB60((u32)(state->value_04 + 1), 5, 0xA);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_80209854);
        func_00262C64(0x14, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024FE10(u16 message, P04RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_08 = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_08, D_80209828);
        func_0024E9BC(0, state->context[0], 0x35);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_8020985C);
        func_00262C64(0x35, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, D_8020982E);
        func_0025D678(D_80209864);
        func_00262C64(0xC, 0x1003);
        break;
    case 0x1003:
        func_0024DA10(state->value_08, D_80209834);
        func_0025CAF0(state->value_08, 3, 5);
        func_0025CB60((u32)(state->pointer + 1), 8, 2);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_80209868);
        func_00262C64(0x10, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024FFD8(u16 message, P04RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_08 = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_08, D_80209828);
        func_0024E9BC(0, state->context[0], 0x36);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_80209870);
        func_00262C64(0x35, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, D_8020983A);
        func_0025D678(D_80209878);
        func_00262C64(9, 0x1003);
        break;
    case 0x1003:
        func_0024DA10(state->value_08, D_80209840);
        func_0025CAF0(state->value_08, 3, 5);
        func_0025CB60((u32)(state->pointer + 1), 8, 0);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_8020987C);
        func_00262C64(0x21, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002501A0(u16 message, P04ShortState *state)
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
        func_0024DA10(state->value_08, D_80209846);
        func_0024E9BC(0, state->context[0], 0x37);
        func_0025CAF0(state->value_08, 0x1E, 0xF);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_80209884);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_8020988C);
        func_00262C64(0x31, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002502DC(u16 message, P03LoopState *state)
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
        if ((s16)func_0024BCA0(state->values[0]) != 0) {
            state->index++;
        }
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0025DAB0(state->first, (const Func0025DAB0Input *)p03_data_802098AC);
        func_00262830(0x1002);
        /* fall through */
    case 0x1002:
        value = state->values[state->index];
        if (value != 0xFF) {
            func_0024DA10(value, p03_data_80209894);
            func_0024E9BC(0, state->context[0], 0x45);
            func_0025CAF0(value, 5, 0x14);
            func_0024E898(value, 0xFF);
        }
        state->index++;
        if (state->values[state->index] == 0xFF) {
            func_0025DAB0(value, (const Func0025DAB0Input *)p03_data_802098B4);
            func_00262C64(0x2A, 0x1003);
        } else {
            func_00262C64(0xF, 0x1002);
        }
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002504C4(u16 message, P03LoopState *state)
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
        func_0024DA10(state->first, p03_data_8020989A);
        func_0024E9BC(0, state->context[0], 0x47);
        func_0025DAB0(state->first, (const Func0025DAB0Input *)p03_data_802098BC);
        func_00262C64(0x30, 0x1002);
        break;
    case 0x1002:
        value = state->values[state->index];
        if (value != 0xFF) {
            func_0024DA10(value, p03_data_802098A0);
            *(u8 *)&p01_context_80220F68 = value;
            func_00262AB0((void *)func_00251FF8);
            func_0024E9BC(0, state->context[0], 0x45);
            func_0025CAF0(value, 5, 0x14);
            func_0024E898(value, 0xFF);
        }
        state->index++;
        if (state->values[state->index] == 0xFF) {
            func_0025DAB0(value, (const Func0025DAB0Input *)p03_data_802098C4);
            func_00262C64(0x39, 0x1003);
        } else {
            func_00262C64(0xF, 0x1002);
        }
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002506EC(u16 message, P01RootState *state)
{
    u8 value;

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
        value = state->value_08;
        p01_byte_80220F6D = 2;
        p01_pointer_80220F70 = p01_records_802098CC;
        *(u8 *)&p01_pointer_80220F6C = value;
        func_00262AB0((void *)func_0024F730);
        func_0024E9BC(0, state->context[0], 0x49);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, p01_data_802098D8);
        func_0024E9BC(0, state->context[0], 0x4A);
        func_0025CAF0(state->value_08, 0xA, 5);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_80209920);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_80209928);
        func_00262C64(0x30, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00250898(u16 message, P01ExtendedRootState *state)
{
    u8 value;
    u8 *pointer;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        pointer = p01_pointer_80220F6C;
        state->value_04 = pointer;
        state->value_08 = *pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p01_context_80220F68 = state->context;
        value = state->value_08;
        p01_byte_80220F6D = 2;
        p01_pointer_80220F70 = p01_records_802098CC;
        *(u8 *)&p01_pointer_80220F6C = value;
        func_00262AB0((void *)func_0024F730);
        func_0024E9BC(0, state->context[0], 0x4B);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA50(state->value_08, p01_data_802098DE);
        func_0024E9BC(0, state->context[0], 0x4C);
        func_0025CAF0(state->value_08, 0xA, 0xA);
        func_0025CB60((u32)(state->value_04 + 1), 0x1E, 0);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_80209930);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_80209938);
        func_00262C64(0x3A, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00250A5C(u16 message, P04RootState *state)
{
    P01Vec3 positions[4];

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_08 = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024E490(state->value_08, D_802098E4, 2);
        func_0024E9BC((s32)D_800EB240, state->context[0], 0x4D);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_80209940);
        func_00262C64(0xB, 0x1002);
        break;
    case 0x1002:
        func_0024C57C(state->value_08, positions, 0);
        func_0024D180(&positions[0], D_802098F0 + 12);
        func_0024D180(&positions[1], D_802098F0);
        func_0024D180(&positions[2], D_802098F0 + 6);
        func_0024D180(&positions[3], D_802098F0 + 18);
        func_0025CAF0(state->value_08, 0xF, 0);
        func_0025CB60((u32)(state->pointer + 1), 0xA, 0);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_80209948);
        func_00262C64(0x41, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00250C24(u16 message, P04RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_08 = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_08, D_802098E4);
        func_0024DA10(state->value_08, D_802098E4 + 0x24);
        func_0024E9BC(0, state->context[0], 0x4E);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_80209950);
        func_00262C64(0xB, 0x1002);
        break;
    case 0x1002: {
        P01Vec3 positions[4];
        s16 positionIndex;

        func_0024C57C(state->value_08, positions, 0);
        func_0024D180(&positions[0], D_802098F0 + 12);
        func_0024D180(&positions[1], D_802098F0);
        func_0024D180(&positions[2], D_802098F0 + 6);
        func_0024D180(&positions[3], D_802098F0 + 18);
        func_0025CAF0(state->value_08, 0xF, 0);
        for (positionIndex = 0; positionIndex < 4; positionIndex++) {
            s16 value = func_0024C2F8(&positions[positionIndex]);

            if (value != -1) {
                s16 index;

                for (index = 1; state->pointer[index] != (u8)value; index++) {
                }
                func_0025CAF0(state->pointer[index], 0xA, 0);
            }
        }
        func_00262C64(0x1A, 0x1003);
        break;
    }
    case 0x1003: {
        P01Vec3 positions[4];
        s16 positionIndex;

        func_0024C57C(state->value_08, positions, 1);
        func_0024DA50(state->value_08, D_8020990E);
        for (positionIndex = 0; positionIndex < 4; positionIndex++) {
            s16 value = func_0024C2F8(&positions[positionIndex]);

            if (value != -1) {
                s16 index;

                for (index = 1; state->pointer[index] != (u8)value; index++) {
                }
                func_0025CAF0(state->pointer[index], 0xA, 0);
            }
        }
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_80209958);
        func_00262C64(0x28, 0x1004);
        break;
    }
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00250F9C(u16 message, P04ShortState *state)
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
        func_0024E490(state->value_08, D_80209914, 2);
        func_0024E9BC((s32)D_800EB240, state->context[0], 0x4F);
        func_0025CAF0(state->value_08, 0x19, 5);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_80209960);
        func_0025DAB0(state->value_08, (const struct Func0025DAB0Input *)D_80209968);
        func_00262C64(0x30, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}
