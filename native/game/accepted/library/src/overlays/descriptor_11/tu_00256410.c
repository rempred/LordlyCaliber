#include "common/types.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_callbacks_p02.h"
#include "game/effect_commands_e09.h"
#include "game/effect_geometry_e05.h"
#include "game/effect_math_e04.h"
#include "game/effect_presentation_p04.h"
#include "game/effect_presentation_p05.h"
#include "game/effect_presentation_p06_internal.h"

typedef struct P06Object4C {
    u8 unknown_00[0x10];
    s32 value_10;
    u8 unknown_14[0x38];
    P06Vec3 value_4C;
} P06Object4C;

typedef struct P06State56410 {
    u8 value_00, value_01;
    u16 unknown_02;
    P06Vec3 value_04;
    float value_10[3];
    P06Vec3 value_1C;
    float value_28;
    s16 value_2C, value_2E;
    u16 value_30, unknown_32;
    P06Object4C *value_34;
} P06State56410;

typedef struct P06State56940 {
    u8 *value_00;
    u8 unknown_04[8];
    u8 value_0C;
} P06State56940;

typedef struct P06State56AC8 {
    u8 value_00, value_01;
    u16 unknown_02;
    P06Vec3 value_04, value_10, value_1C;
    float value_28;
    s16 value_2C, unknown_2E, value_30, unknown_32;
    P06Object4C *value_34, *value_38;
} P06State56AC8;

typedef struct P06State56F58 {
    u8 *value_00;
    u8 *value_04;
    u32 unknown_08;
    u8 value_0C, unknown_0D;
    s16 value_0E;
} P06State56F58;

typedef struct P01Vec3 {
    float x, y, z;
} P01Vec3;

/* Same observed placement prefix used by the accepted P01 callers. */
typedef struct P01PlacementObject {
    u8 unknown_00[0x30];
    P01Vec3 value_30;
} P01PlacementObject;

typedef struct P05PlacedNode {
    u8 unknown_00[0xA];
    u16 flags_0A;
    u8 unknown_0C[0x10];
    P01PlacementObject placement_1C;
    u8 unknown_58[4];
    float value_5C;
} P05PlacedNode;

typedef struct P05CoordinateState {
    u8 value_00;
    u8 value_01;
    u8 unknown_02[2];
    P01Vec3 value_04;
    P01Vec3 value_10;
    P01Vec3 value_1C;
    float value_28;
    s16 value_2C;
    u8 unknown_2E[6];
    P05PlacedNode *object_34;
} P05CoordinateState;

/* Observed fields only. This prefix does not define the allocation extent. */
typedef struct EffectContext0CState {
    u8 *context;
    u8 unknown_04[8];
    u8 value_0C;
} EffectContext0CState;

typedef struct P04Value0CState {
    u8 *context;
    u8 *pointer;
    u8 unknown_08[4];
    u8 value_0C;
} P04Value0CState;

typedef struct P04Pointers0CState {
    u8 *context;
    u8 *pointer;
    u8 *pointer_08;
    u8 value_0C;
    u8 unknown_0D;
    u16 unknown_0E;
} P04Pointers0CState;

/* Accessed prefixes only. The remaining record extents are unresolved. */
typedef struct P05CopyObject57F54 {
    u32 unknown_00;
    s32 value_04;
    u32 unknown_08;
    s32 value_0C;
    u8 unknown_10[8];
    float value_18[16];
    float value_58;
    u16 value_5C;
    u16 value_5E;
    u16 value_60;
} P05CopyObject57F54;

typedef struct P05CopyState {
    float value_00[16];
    u16 value_40;
    u16 value_42;
    s16 value_44;
    u16 unknown_46;
    P05CopyObject57F54 *object_48;
} P05CopyState;

/* Only the two signed words read by this comparator are established. */
typedef struct P05ComparisonRecord {
    u8 unknown_00[0x54];
    s32 value_54;
    s32 value_58;
} P05ComparisonRecord;

/* Refined numeric views of the existing P01 child prefix. */
typedef struct P01ChildObject {
    u8 unknown_00[0xA];
    u16 flags_0A;
    s32 value_0C;
    u8 unknown_10[0xC];
    P01Vec3 value_1C;
    u8 unknown_28[0xC];
    float value_34;
} P01ChildObject;

/* This view begins at offset 0x18 in the copied object. */
typedef struct P05CopyView18 {
    float value_00[4][4];
    float value_40;
    s16 value_44;
    u16 value_46;
    u16 value_48;
} P05CopyView18;

typedef struct P05CopyObject58178 {
    u32 unknown_00;
    s32 value_04;
    u32 unknown_08;
    s32 value_0C;
    u8 unknown_10[8];
    P05CopyView18 value_18;
} P05CopyObject58178;

typedef struct P05ChoreographyState {
    u8 value_00;
    u8 unknown_01[3];
    u8 *values_04;
    P01Vec3 value_08;
    P01Vec3 value_14;
    float value_20;
    float value_24;
    float value_28;
    s16 value_2C;
    s16 value_2E;
    s16 value_30;
    u8 unknown_32[6];
    P05CopyObject58178 *object_38;
    P01ChildObject *object_3C;
} P05ChoreographyState;

/* Only this returned-object prefix is used here. */
/* Observed state prefix. No allocation extent is asserted. */
typedef struct P05ChoreographyRootState {
    u8 *context;
    u8 *values_04;
} P05ChoreographyRootState;

/* Numeric view of the fields used in these factory outputs. */
typedef struct P05NineEntryObject {
    u8 unknown_00[0xA];
    u16 flags_0A;
    s32 value_0C;
    s32 value_10;
    u8 unknown_14[8];
    P01Vec3 value_1C;
    float value_28;
    float value_2C;
} P05NineEntryObject;

typedef struct P05NineEntry {
    P05NineEntryObject *object;
    u8 done;
    u8 unknown_05[3];
} P05NineEntry;

/* The observed nine-entry prefix does not define the allocation extent. */
typedef struct P05NineEntryState {
    u8 value_00;
    u8 unknown_01[3];
    P01Vec3 value_04;
    float value_10;
    s16 value_14;
    u8 unknown_16[2];
    P05NineEntry entries[9];
} P05NineEntryState;

/* The producer writes at most nine entries and its 0xFF terminator. */
typedef struct P05ScanState {
    u8 values[10];
    s16 index;
} P05ScanState;

/* Numeric state prefix. The allocation extent remains unspecified. */
typedef struct P05TableRootState {
    u8 *context;
    u8 *values;
    u8 unknown_08[4];
    u8 value_0C;
    u8 unknown_0D;
    s16 index;
} P05TableRootState;

typedef struct P06State59480 {
    u8 *value_00;
    u8 value_04, unknown_05[3];
    P06Vec3 value_08, value_14, value_20;
    float value_2C, value_30, value_34;
    float *value_38, *value_3C, *value_40;
    s16 value_44, unknown_46;
    P06Object4C *value_48, *value_4C;
} P06State59480;

typedef struct P06State59904 {
    u8 *value_00;
    u8 unknown_04[8];
    u8 value_0C;
} P06State59904;

extern u8 p06_data_80220F68, p06_data_80220F69;
extern u16 p06_data_80220F6A;
extern u8 p06_data_80209E00[], p06_data_80209E06[], p06_data_80209E0C[];
extern u8 p06_data_80209E18[];
extern u8 *p06_pointer_80220F68, *p06_pointer_80220F6C;
extern float p06_data_80209FB8[][2];
extern u8 p06_data_80209E24[], p06_data_80209E2A[], p06_data_80209E36[];
extern u8 p06_data_80209E1E[], p06_data_80209E3C[];
extern s16 p06_data_80209FD0[];
extern u8 p01_byte_80220F68;
extern u8 p01_byte_80220F69;
/* Descriptor 11 view remains inside original data_0025e890. */
extern P05FactoryRecord D_80209E42[];
extern u8 *p01_context_80220F68;
extern u8 *p01_pointer_80220F6C;
extern u8 D_80209E5A[];
extern u8 D_80209E66[];
extern u8 *D_80220F70;
extern u8 D_80209E84[];
extern u8 D_80209E8A[];
extern u8 D_80209E90[];
extern u8 D_80209E96[];
extern u8 D_80209EA8[];
extern u8 D_80209EB4[];
extern u8 D_80209EBA[];
extern u8 D_80209EC0[];
extern u8 D_80209ECC[];
extern u8 D_80209EC6[];
extern float p02_f32_80220F68[];
/* The records at ROM 0x25EAA4 and 0x25EAAA remain in data_0025e890. */
extern P05FactoryRecord D_80209EE4[];
/* Two six-byte records at ROM 0x25EA98 and 0x25EA9E remain in original data_0025e890. */
extern P05FactoryRecord D_80209ED8[];
/* Indices 0x28 and 0x29 refer to records in data_0025e890. */
extern P05FactoryRecord D_80209E00[];
/* The doubles at ROM 0x25EE30, 0x25EE38 and 0x25EE40 remain in float_0025edc0. */
extern const double D_8020A270;
extern const double D_8020A278;
extern const double D_8020A280;
/* These numeric views remain within original data_0025e890. */
extern P05FactoryRecord D_80209EFC[];
extern u8 D_80209FD4[];
extern u8 D_80209FD8[];
extern P05FactoryRecord D_80209F20[];
extern P05FactoryRecord D_80209F1A[];
extern u8 p06_data_80220F6C;
extern u8 p06_data_80209F3E[];
extern const P06Vec3 p06_data_8020A288;
extern const double p06_double_8020A298;
extern u8 p06_data_80209F4A[];
extern u8 D_80209F62[];
extern u8 D_80209F68[];
extern u8 D_80209F6E[];
extern u8 D_80209F74[];
extern P05FactoryRecord D_80209F80[];
extern u8 D_80209FAA[];
/* Two six-byte records retained in original data_0025e890. */
extern u8 D_80209F32[];

extern float func_001FF7EC(s16, s16);
extern void func_002101DC(void *, s32, s32,
                        s32 (*)(const void *, const void *));
extern void func_00022e90(float [4][4], float, float, float);
extern void guMtxCatF(float [4][4], float [4][4], float [4][4]);
extern u32 func_00022e60(void);
extern float sinf(float);
extern float func_00020bf0(float);

/* Keep the hit-only vector workspace with its distance calculation. */
static __inline__ float p05_half_distance(P01Vec3 *origin, u8 index)
{
    P01Vec3 delta;
    P01Vec3 position;

    func_0024BF04(index, &position, 0x10);
    func_0024C7A4(&delta, &position, origin);
    return func_0025EF78(&delta) / 2.0f;
}

s32 func_00256410(u16 message, P06State56410 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100: {
        P06Vec3 *first;
        P06Vec3 *second;
        P06Vec3 *direction;
        float value;
        s32 selected;

        first = &state->value_04;
        state->value_00 = p06_data_80220F68;
        state->value_01 = p06_data_80220F69;
        state->value_30 = p06_data_80220F6A;
        func_0024BF04(state->value_00, (struct P01Vec3 *)(first), 0);
        second = (P06Vec3 *)state->value_10;
        func_0024BF04(state->value_01, (struct P01Vec3 *)(second), 0);
        direction = &state->value_1C;
        func_0024C7A4(direction, second, first);
        state->value_28 = func_0025EF78(direction);
        if (state->value_30 & 2) {
            state->value_2C = 13;
            value = state->value_1C.x / state->value_2C;
            /* Convert to a word before narrowing at the halfword store. */
            selected = (value > 0.0f) ? value - 6.0f : -value - 6.0f;
            state->value_2E = selected;
        } else {
            state->value_2C = 18;
            state->value_2E = 4;
        }
        func_0025EFC8(&state->value_1C);
        func_00262830(0x1000);
        break;
    }
    case 0x1000: {
        P01PlacementObject *payload;
        P06Object4C *object;

        payload = func_0024CDD8(p06_data_80209E00);
        func_0024C7D8((struct P01Vec3 *)(&state->value_1C), payload);
        payload->value_30.x = state->value_04.x + (state->value_2C * state->value_2E) * state->value_1C.x;
        payload->value_30.y = state->value_04.y + (state->value_2C * state->value_2E) * state->value_1C.y;
        payload->value_30.z = state->value_04.z + (state->value_2C * state->value_2E) * state->value_1C.z;
        state->value_28 -= state->value_2C * state->value_2E;
        object = (P06Object4C *)((u8 *)payload - 0x1C);
        state->value_34 = object;
        func_0026241C(object, 4, 6);
        func_00262830(0x1001);
        break;
    }
    case 0x1001: {
        P06Object4C *object = state->value_34;
        P01PlacementObject *previous;

        object->value_4C.x += state->value_2C * state->value_1C.x;
        object->value_4C.y += state->value_2C * state->value_1C.y;
        object->value_4C.z += state->value_2C * state->value_1C.z;
        previous = (P01PlacementObject *)((u8 *)object + 0x1C);
        state->value_28 -= state->value_2C;
        if (state->value_28 >= state->value_2C && state->value_28 < state->value_2C * 2) {
            func_0024DA10(state->value_01, p06_data_80209E18);
        }
        if (state->value_28 < state->value_2C) {
            func_00262434(state->value_34);
            state->value_34->value_10 = 6;
            func_00262C80();
            func_00262830(0x1002);
        } else {
            state->value_2E++;
            if (state->value_2E & 1) {
                P01PlacementObject *payload;

                payload = func_0024CDD8(p06_data_80209E06);
                func_0025F058(previous, payload);
                payload->value_30.x -= state->value_2C * state->value_1C.x;
                payload->value_30.y -= state->value_2C * state->value_1C.y;
                payload->value_30.z -= state->value_2C * state->value_1C.z;
            }
        }
        break;
    }
    case 0x1002: {
        P01PlacementObject *payload;

        payload = func_0024CDD8(p06_data_80209E0C);
        func_0024C7D8((struct P01Vec3 *)(&state->value_1C), payload);
        func_0025F150(payload, state->value_10);
        func_0025CAF0(state->value_01, 3, 0);
        func_00262C64(3, 0x1003);
        break;
    }
    case 0x1003: {
        s32 step = state->value_2C;
        /* Separate sign arms retain the observed store and call-delay order. */
        if (state->value_10[0] < 0.0f) {
            step = -step;
            state->value_10[0] += step;
        } else {
            state->value_10[0] += step;
        }
        func_0024D180(state->value_10, p06_data_80209E00 + 0x12);
        func_00262C64(0x1C, 0x1004);
        break;
    }
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00256940(u16 message, P06State56940 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Scalar views retain the observed order with shared context reads. */
        (*(u8 **)state) = p06_pointer_80220F68;
        state->value_0C = p06_pointer_80220F6C[0];
        func_00262830(0x1000);
        break;
    case 0x1000:
        p06_data_80220F68 = (*(u8 **)state)[0];
        p06_data_80220F69 = state->value_0C;
        p06_data_80220F6A = 1;
        func_00262AB0(func_00256410);
        func_0024E9BC(0, (*(u8 **)state)[0], 0x91);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p06_data_80220F68 = state->value_0C;
        p06_data_80220F69 = (*(u8 **)state)[0];
        p06_data_80220F6A = 2;
        func_00262AB0(func_00256410);
        func_0024E9BC(0, (*(u8 **)state)[0], 0x92);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_00262C64(0x18, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00256AC8(u16 message, P06State56AC8 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100: {
        P06Vec3 *first;
        P06Vec3 *second;
        P06Vec3 *direction;

        state->value_00 = p06_data_80220F68;
        state->value_01 = p06_data_80220F69;
        state->value_30 = p06_data_80220F6A;
        first = &state->value_04;
        func_0024C0DC(state->value_00, (struct P01Vec3 *)(first), 0.0f,
            p06_data_80209FB8[state->value_30][0], p06_data_80209FB8[state->value_30][1]);
        second = &state->value_10;
        func_0024C0DC(state->value_01, (struct P01Vec3 *)(second), 0.0f,
            p06_data_80209FB8[state->value_30][0], p06_data_80209FB8[state->value_30][1]);
        direction = &state->value_1C;
        func_0024C7A4(direction, second, first);
        state->value_28 = func_0025EF78(direction);
        func_0025EFC8(direction);
        state->value_2C = 30;
        func_00262830(0x1000);
        break;
    }
    case 0x1000: {
        u8 *records = p06_data_80209E2A;
        P01PlacementObject *first = func_0024CDD8(records);
        P01PlacementObject *second = func_0024CDD8(records + 6);
        P06Object4C *firstObject;
        P06Object4C *secondObject;

        func_0024C7D8((struct P01Vec3 *)(&state->value_1C), first);
        first->value_30.x = state->value_04.x + state->value_2C * state->value_1C.x;
        first->value_30.y = state->value_04.y + state->value_2C * state->value_1C.y;
        first->value_30.z = state->value_04.z + state->value_2C * state->value_1C.z;
        func_0025F058(first, second);
        second->value_30.y = func_001FF7EC((s16)second->value_30.x, (s16)second->value_30.z);
        state->value_28 -= state->value_2C;
        firstObject = (P06Object4C *)((u8 *)first - 0x1C);
        state->value_34 = firstObject;
        func_0026241C(firstObject, 5, 11);
        secondObject = (P06Object4C *)((u8 *)second - 0x1C);
        state->value_38 = secondObject;
        func_0026241C(secondObject, 5, 11);
        func_00262830(0x1001);
        break;
    }
    case 0x1001: {
        P06Object4C *first = state->value_34;
        P06Object4C *second = state->value_38;
        P01PlacementObject *firstPayload;

        first->value_4C.x += state->value_2C * state->value_1C.x;
        first->value_4C.y += state->value_2C * state->value_1C.y;
        first->value_4C.z += state->value_2C * state->value_1C.z;
        firstPayload = (P01PlacementObject *)((u8 *)first + 0x1C);
        func_0025F058(firstPayload, (u8 *)second + 0x1C);
        second->value_4C.y = func_001FF7EC((s16)second->value_4C.x, (s16)second->value_4C.z);
        state->value_28 -= state->value_2C;
        if (state->value_30 == 0 && state->value_28 >= 38.0f && state->value_28 < state->value_2C + 38) {
            func_0024DA10(state->value_01, p06_data_80209E24);
        }
        if (state->value_28 < 38.0f) {
            func_00262434(state->value_34);
            state->value_34->value_10 = 12;
            func_00262434(state->value_38);
            state->value_38->value_10 = 12;
            if (state->value_30 == 2) {
                func_00262C80();
            } else if (state->value_30 == 0) {
                func_0025CAF0(state->value_01, 3, 5);
            }
            func_00262830(0x1002);
        } else {
            func_0025F058(firstPayload, func_0024CDD8(p06_data_80209E36));
        }
        break;
    }
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00256F58(u16 message, P06State56F58 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Scalar view preserves the first-field store before the global load. */
        *(u8 **)state = p06_pointer_80220F68;
        state->value_04 = p06_pointer_80220F6C;
        state->value_0C = state->value_04[0];
        state->value_0E = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(state->value_00[0], p06_data_80209E1E);
        func_0024E9BC(0, state->value_00[0], 0x93);
        func_00262C64(21, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_00[0], p06_data_80209E3C);
        func_00262C64(6, 0x1002);
        break;
    case 0x1002:
        p06_data_80220F68 = state->value_00[0];
        p06_data_80220F69 = state->value_0C;
        /* Keep the shared byte store before this observed halfword read. */
        p06_data_80220F6A = *(u16 *)&state->value_0E;
        func_00262AB0(func_00256AC8);
        if (state->value_0E == 2) {
            func_00262C64(-1, 0x1003);
        } else {
            func_00262C64(p06_data_80209FD0[state->value_0E], 0x1002);
        }
        state->value_0E++;
        break;
    case 0x1003:
        func_00262C64(20, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00257124(u16 message, P05CoordinateState *state)
{
    P01Vec3 offset;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100: {
        P01Vec3 *from;
        P01Vec3 *to;
        P01Vec3 *direction;

        state->value_00 = p01_byte_80220F68;
        state->value_01 = p01_byte_80220F69;
        if (func_0024BCE8(state->value_00) != 0) {
            offset.x = -10.0f;
            offset.y = 10.0f;
            offset.z = 20.0f;
        } else {
            offset.x = 20.0f;
            offset.y = 8.0f;
            offset.z = -10.0f;
        }
        from = &state->value_04;
        func_0024C0DC(state->value_00, from, offset.x, offset.y, offset.z);
        to = &state->value_10;
        func_0024BF04(state->value_01, to, 0x10);
        direction = &state->value_1C;
        func_0024C7A4(direction, to, from);
        state->value_28 = func_0025EF78(direction);
        func_0025EFC8(direction);
        state->value_2C = 0x1A;
        func_00262830(0x1000);
        break;
    }
    case 0x1000:
        func_0024D180(&state->value_04, &D_80209E42[0]);
        func_0024E9BC(0, state->value_00, 0x94);
        func_00262C64(6, 0x1001);
        break;
    case 0x1001: {
        P01PlacementObject *object = func_0024CF10(&D_80209E42[1]);

        func_0024C7D8(&state->value_1C, object);
        object->value_30.x = state->value_04.x
            + state->value_2C * state->value_1C.x;
        object->value_30.y = state->value_04.y
            + state->value_2C * state->value_1C.y;
        object->value_30.z = state->value_04.z
            + state->value_2C * state->value_1C.z;
        state->value_28 -= state->value_2C;
        state->object_34 = (P05PlacedNode *)((u8 *)object - 0x1C);
        func_00262830(0x1002);
        break;
    }
    case 0x1002: {
        P05PlacedNode *object = state->object_34;

        object->placement_1C.value_30.x += state->value_2C * state->value_1C.x;
        object->placement_1C.value_30.y += state->value_2C * state->value_1C.y;
        object->placement_1C.value_30.z += state->value_2C * state->value_1C.z;
        state->value_28 -= state->value_2C;
        if (state->value_2C <= state->value_28 &&
            state->value_28 < state->value_2C * 2) {
            func_00262C80();
        }
        if (state->value_28 < state->value_2C) {
            func_00262830(0x1003);
        }
        break;
    }
    case 0x1003:
        state->object_34->flags_0A |= 0x2000;
        func_00262830(0x1004);
        /* Fall through to apply the update immediately. */
    case 0x1004: {
        P05PlacedNode *object = state->object_34;

        if ((object->value_5C -= 0.11f) <= 0.0f) {
            object->value_5C = 0.0f;
            func_002623C4(state->object_34);
            func_00262830(0x1005);
        }
        break;
    }
    case 0x1005:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025753C(u16 message, EffectContext0CState *state)
{
    P01Vec3 difference;
    P01Vec3 from;
    P01Vec3 to;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Reuse the scalar first-store form of the P05 pointer views. */
        *(u8 **)state = p01_context_80220F68;
        state->value_0C = p01_pointer_80220F6C[0];
        func_00262830(0x1000);
        break;
    case 0x1000:
        p01_byte_80220F68 = state->context[0];
        p01_byte_80220F69 = state->value_0C;
        func_00262AB0((void *)func_00257124);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_0C, &D_80209E42[2]);
        func_0025CAF0(state->value_0C, 2, 5);
        func_0024E9BC(0, state->context[0], 0x95);
        func_00262C64(7, 0x1002);
        break;
    case 0x1002: {
        P01PlacementObject *object = func_0024CDD8(&D_80209E42[3]);

        func_0024BF04(state->context[0], &from, 0x10);
        func_0024BF04(state->value_0C, &to, 0x10);
        func_0024C7A4(&difference, &to, &from);
        func_0025EFC8(&difference);
        func_0024C7D8(&difference, object);
        object->value_30.x = to.x;
        object->value_30.y = to.y;
        object->value_30.z = to.z;
        func_00262C64(0x12, 0x1003);
        break;
    }
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00257718(u16 message, P04Value0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Retain the observed context store before the shared-pointer load. */
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_0C = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024E490(0x21, D_80209E5A, 2);
        func_0024E9BC(0, state->context[0], 0x96);
        func_00262C64(0x27, 0x1001);
        break;
    case 0x1001:
        func_0024E490(state->value_0C, D_80209E66, 5);
        func_0024E9BC(0, state->context[0], 0x97);
        func_0025CAF0(state->value_0C, 0x14, 0);
        func_0025CB60((u32)(state->pointer + 1), 0x19, 0);
        func_00262C64(0x26, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025786C(u16 message, P04Pointers0CState *state)
{
    P01Vec3 position;
    P01Vec3 offset;
    u8 *extra;
    u8 *pointer;
    s16 count;
    s16 index;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        *(u8 **)((u8 *)state + 4) = p01_pointer_80220F6C;
        extra = D_80220F70;
        /* This access retains the init-only reload at offset 4. The loop uses
         * ordinary accesses, as its condition supplies the body pointer. */
        pointer = *(u8 *volatile *)&state->pointer;
        state->pointer_08 = extra;
        state->value_0C = *pointer;
        state->unknown_0E = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        if (func_0024BCE8(state->context[0]) != 0) {
            offset.x = -30.0f;
            offset.y = 20.0f;
            offset.z = 0.0f;
        } else {
            offset.x = 20.0f;
            offset.y = 5.0f;
            offset.z = -15.0f;
        }
        func_0024C0DC(state->context[0], &position, offset.x, offset.y, offset.z);
        func_0024D41C(&position, D_80209E84);
        func_0024E9BC(0, state->context[0], 0x98);
        func_00262C64(0x13, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_0C, D_80209E8A);
        func_0024E9BC(0, state->context[0], 0x99);
        func_00262830(0x1002);
        break;
    case 0x1002:
        func_0025CAF0(state->value_0C, 3, 0);
        if (state->pointer_08[0] != 0) {
            func_0024DA50(state->value_0C, D_80209E90);
        }
        func_00262C64(0x16, 0x1003);
        break;
    case 0x1003:
        func_0025CB60((u32)(state->pointer + 1), 3, 0);
        count = 1;
        for (index = 1; state->pointer[index] != 0xFF; index++) {
            if (state->pointer_08[index] != 0) {
                func_0024DA50(state->pointer[index], D_80209E90);
                count++;
            }
        }
        if (count == 1) {
            func_00262C64(7, 0x1004);
        } else {
            func_00262C64(0xF, 0x1004);
        }
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00257B44(u16 message, EffectContext0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Retain the observed context store before the shared-pointer load. */
        *(u8 **)state = p01_context_80220F68;
        state->value_0C = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024E490(state->value_0C, D_80209E96, 3);
        func_0024E9BC(0, state->context[0], 0x9A);
        func_0025CAF0(state->value_0C, 0x28, 0xA);
        func_00262C64(0x3C, 0x1001);
        break;
    case 0x1001:
        func_0025CAF0(state->context[0], 0xA, 0x19);
        func_00262C64(0x23, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00257C6C(u16 message, EffectContext0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Retain the observed context store before the shared-pointer load. */
        *(u8 **)state = p01_context_80220F68;
        state->value_0C = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(state->context[0], D_80209EA8);
        func_0024DA50(state->context[0], D_80209EA8 + 6);
        func_0024E9BC(0, state->context[0], 0x9B);
        func_00262C64(0x17, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_0C, D_80209EB4);
        func_0024E9BC(0, state->context[0], 0x9C);
        func_00262C64(7, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_0C, D_80209EBA);
        func_0025CAF0(state->value_0C, 0xA, 0x19);
        func_00262C64(0x29, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00257DEC(u16 message, EffectContext0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Retain the observed context store before the shared-pointer load. */
        *(u8 **)state = p01_context_80220F68;
        state->value_0C = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(state->context[0], D_80209EC0);
        func_0024E9BC(0, state->context[0], 0x9D);
        func_00262C64(0xA, 0x1001);
        break;
    case 0x1001:
        func_0024E490(state->value_0C, D_80209ECC, 2);
        func_0024E9BC(0, state->context[0], 0x9E);
        func_0025CAF0(state->value_0C, 0xF, 0x19);
        func_00262C64(0x32, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_0C, D_80209EC6);
        func_00262C64(0x11, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00257F54(u16 message, P05CopyState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        func_0025F058(p02_f32_80220F68, state->value_00);
        /* Scalar stores retain each write before the next shared load. */
        *(u16 *)((u8 *)state + 0x40) = p05_halfword_80220FA8;
        *(u16 *)((u8 *)state + 0x42) = p05_halfword_80220FAA;
        state->value_44 = (s16)p05_halfword_80220FAC;
        func_00262830(0x1000);
        break;
    case 0x1000: {
        P05CopyObject57F54 *object = func_00261DA8((void *)func_002673C4);

        state->object_48 = object;
        object->value_04 = object->value_0C = state->value_44;
        func_0025F058(state->value_00, object->value_18);
        object->value_60 = 1;
        object->value_58 = 1.0f;
        object->value_5C = state->value_40;
        object->value_5E = state->value_42;
        func_00262830(0x1001);
        break;
    }
    case 0x1001: {
        P05CopyObject57F54 *object = state->object_48;

        if ((object->value_58 -= 0.1f) < 0.0f) {
            object->value_58 = 0.0f;
            func_00262830(0x1002);
        }
        break;
    }
    case 0x1002:
        func_00261E30(state->object_48);
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002580DC(const void *leftView, const void *rightView)
{
    u8 index = *(const u8 *)leftView;
    P05ComparisonRecord *first = battle_roster_lookup_actor(index);
    P05ComparisonRecord *second = battle_roster_lookup_actor(*(const u8 *)rightView);
    s32 direction = -(func_0024BCE8(index) != 0) | 1;

    if (first->value_54 > second->value_54) {
        return direction;
    }
    if (first->value_54 < second->value_54 ||
        first->value_58 < second->value_58) {
        return -direction;
    }
    /* The original returns this direction even when both words tie. */
    return direction;
}

s32 func_00258178(u16 message, P05ChoreographyState *state)
{
    P01Vec3 point;
    P01Vec3 difference;
    P01Vec3 offset;
    float rotation[4][4];

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100: {
        u8 firstIndex;
        u8 secondIndex;
        P01Vec3 *from;
        s16 i;
        s16 count;
        u8 *values;

        state->value_00 = p01_byte_80220F68;
        state->values_04 = p01_pointer_80220F6C;
        state->value_30 = func_0024BCE8(state->value_00);
        if (state->value_30 != 0) {
            offset.x = 0.0f;
            offset.y = 38.0f;
            offset.z = 15.0f;
            firstIndex = 0x3B;
            secondIndex = 0x3E;
        } else {
            offset.x = 5.0f;
            offset.y = 25.0f;
            offset.z = -10.0f;
            firstIndex = 0x4A;
            secondIndex = 0x47;
        }
        from = &state->value_08;
        func_0024C0DC(state->value_00, from, offset.x, offset.y, offset.z);
        func_0024BF04(firstIndex, &point, 0x10);
        func_0024C7A4(&difference, &point, from);
        state->value_20 = func_0024C8B4((float *)&difference);
        for (i = 0; i < 3; i++) {
            ((float *)&state->value_14)[i] = ((float *)&difference)[i];
        }
        func_0025EFC8(&state->value_14);
        func_0024BF04(secondIndex, &point, 0x10);
        func_0024C7A4(&difference, &point, &state->value_08);
        state->value_24 = func_0024C8B4((float *)&difference);
        state->value_2C = 0;
        state->value_2E = -1;
        state->value_28 = 1.0f;
        values = state->values_04;
        for (count = 0; values[count] != 0xFF; count++) {
        }
        func_002101DC(values, count, 1, func_002580DC);
        for (i = 0; state->values_04[i] != 0xFF; i++) {
            /* Observed byte-list view. Its capacity is not established here. */
            state->unknown_32[i] = state->values_04[i];
        }
        func_00262830(0x1000);
        break;
    }
    case 0x1000: {
        P05CopyObject58178 *object = func_00261DA8((void *)func_002673C4);

        state->object_38 = object;
        func_0024C7D8(&state->value_14,
                    (P01PlacementObject *)object->value_18.value_00);
        object->value_18.value_00[3][0] = state->value_08.x;
        object->value_18.value_00[3][1] = state->value_08.y;
        object->value_18.value_00[3][2] = state->value_08.z;
        object->value_18.value_48 = 1;
        object->value_18.value_44 = 0;
        object->value_18.value_46 = 1;
        object->value_18.value_40 = 1.0f;
        state->object_3C = func_0024E510(&state->value_08, &D_80209EE4[0]);
        if (state->value_30 != 0) {
            state->object_3C->flags_0A |= 0x1000;
            state->object_3C->value_0C = -1000;
        }
        func_0026241C(state->object_3C, 1, 0xA);
        func_00262830(0x1001);
        break;
    }
    case 0x1001: {
        P05CopyObject58178 *object = state->object_38;

        if ((object->value_18.value_44 += 30) > 250) {
            object->value_18.value_44 = 250;
            func_00262C64(0xA, 0x1002);
        }
        break;
    }
    case 0x1002: {
        P05CopyObject58178 *object = state->object_38;
        P05CopyView18 *view = &object->value_18;
        s16 i;

        if (state->value_20 < state->value_24) {
            u16 previous;

            func_0025F058(view->value_00, p02_f32_80220F68);
            /* Scalar address views keep the snapshot copy sequence explicit. */
            p05_halfword_80220FA8 = (u16)view->value_44;
            p05_halfword_80220FAA = *(u16 *)((u8 *)object + 0x5E);
            previous = (*(u16 *)((u8 *)state + 0x2C))++;
            p05_halfword_80220FAC = previous;
            if (*(s16 *)((u8 *)object + 0x5C) == 250 && state->value_30 == 0) {
                p05_halfword_80220FAC = previous + 10000;
            }
            func_00262AB0((void *)func_00257F54);
        }
        func_00022e90(rotation, 0.0f, state->value_28, 0.0f);
        guMtxCatF(rotation, view->value_00, view->value_00);
        state->value_20 += state->value_28;
        view->value_44 = 250;
        for (i = 0; state->values_04[i] != 0xFF; i++) {
            if (state->unknown_32[i] != 0xFF) {
                s16 status = func_0024C964((float *)&state->value_08,
                                         state->values_04[i], state->value_20);

                if (status == 1) {
                    view->value_44 = (s16)(s32)p05_half_distance(
                        &state->value_08, state->values_04[i]);
                    if (i != state->value_2E) {
                        state->value_2E = i;
                        func_0024DA10(state->values_04[i], &D_80209EE4[1]);
                        func_0025CAF0(state->values_04[i], 0, 5);
                        func_0024E9BC(0, state->value_00, 0xA0);
                    }
                    break;
                } else if (status == 2) {
                    state->unknown_32[i] = 0xFF;
                }
            }
        }
        if (state->value_20 > state->value_24) {
            state->object_3C->flags_0A |= 0x2000;
            func_00262830(0x1003);
        }
        break;
    }
    case 0x1003: {
        P01ChildObject *secondary = state->object_3C;
        P05CopyObject58178 *object;
        float value;

        value = secondary->value_34 - 0.1f;
        object = state->object_38;
        secondary->value_34 = value;
        if ((object->value_18.value_44 -= 30) < 0) {
            object->value_18.value_44 = 0;
            secondary->value_34 = 0.0f;
            func_002623C4(state->object_3C);
            func_00261E30(state->object_38);
            func_00262830(0x1004);
        }
        break;
    }
    case 0x1004:
        func_0026C90C(state->value_00, 0x2A);
        func_00262C80();
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002587EC(u16 message, P05ChoreographyRootState *state)
{
    P01Vec3 position;
    P01Vec3 offset;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Reuse the scalar first-store form of related root pointer views. */
        *(u8 **)state = p01_context_80220F68;
        state->values_04 = p01_pointer_80220F6C;
        func_0026C90C(state->context[0], 0x29);
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(state->context[0], &D_80209ED8[0]);
        func_0024E9BC(0, state->context[0], 0x9F);
        func_00262C64(0x23, 0x1001);
        break;
    case 0x1001: {
        P01ChildObject *object;

        if (func_0024BCE8(state->context[0]) != 0) {
            offset.x = -5.0f;
            offset.y = 22.0f;
            offset.z = 8.0f;
        } else {
            offset.x = 5.0f;
            offset.y = 20.0f;
            offset.z = -10.0f;
        }
        func_0024C0DC(state->context[0], &position,
                    offset.x, offset.y, offset.z);
        object = func_0024D180(&position, &D_80209ED8[1]);
        if (func_0024BCE8(state->context[0]) != 0) {
            object->value_0C = -1000;
            object->flags_0A |= 0x1000;
        }
        func_00262C64(0xA, 0x1002);
        break;
    }
    case 0x1002:
        p01_byte_80220F68 = state->context[0];
        /* Scalar view keeps this read after the shared byte store. */
        p01_pointer_80220F6C = *(u8 **)((u8 *)state + 0x4);
        func_00262AB0((void *)func_00258178);
        func_00262C64(-1, 0x1003);
        break;
    case 0x1003:
        func_00262830(0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00258A28(u16 message, P05NineEntryState *state)
{
    P01Vec3 offset;
    /* All paths carry commands 0x1000..0x1003 to the existing short provider. */
    s16 nextMessage;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->value_00 = p01_byte_80220F68;
        state->value_10 = 0.0f;
        state->value_14 = p05_halfword_80220F6A;
        if (func_0024BCE8(state->value_00) != 0) {
            offset.x = -15.0f;
            offset.y = 50.0f;
            offset.z = 5.0f;
        } else {
            offset.x = 18.0f;
            offset.y = 50.0f;
            offset.z = -5.0f;
        }
        func_0024C0DC(state->value_00, &state->value_04,
                    offset.x, offset.y, offset.z);
        nextMessage = 0x1000;
advance:
        /* The staged commands share this advancement call. */
        func_00262830(nextMessage);
        break;
    case 0x1000: {
        s32 recordIndex;
        s16 i;
        s32 randomValue;

        recordIndex = func_0024BCE8(state->value_00) != 0 ? 0x29 : 0x28;
        state->entries[0].object =
            func_0024D180(&state->value_04, &D_80209E00[recordIndex]);
        state->entries[0].done = 0;
        func_0026241C(state->entries[0].object, 3, 8);
        nextMessage = 0x1001;
        if (state->value_14 == 0) {
            goto advance;
        }
        for (i = 1; i < 9; i++) {
            state->entries[i].object =
                func_0024D180(&state->value_04, &D_80209E00[recordIndex]);
            state->entries[i].done = 0;
            randomValue = (s32)func_00022e60();
            state->entries[i].object->value_10 = randomValue % 8;
            func_0026241C(state->entries[i].object, 3, 8);
        }
        /* Read the mode again after the additional factory calls. */
        nextMessage = 0x1001;
        if (state->value_14 != 0) {
            nextMessage = 0x1002;
        }
        goto advance;
    }
    case 0x1001: {
        P05NineEntryObject *object = state->entries[0].object;

        object->value_1C.y += 15.0f;
        /* Keep this order for the compiler's paired-update schedule. */
        object->value_28 += D_8020A270;
        object->value_2C += D_8020A270;
        if (object->value_1C.y > 300.0f) {
            func_00262434(state->entries[0].object);
            func_002623C4(state->entries[0].object);
            func_00262C80();
            nextMessage = 0x1003;
            goto advance;
        }
        break;
    }
    case 0x1002: {
        s16 i;
        s16 done = 0;
        float angle;
        float x;
        float z;
        P05NineEntryObject *object;

        for (i = 0; i < 9; i++) {
            if (state->entries[i].done != 0) {
                done++;
                continue;
            }
            angle = (i * 36 / D_8020A278) * D_8020A280;
            object = state->entries[i].object;
            x = state->value_10 * sinf(angle);
            z = state->value_10 * func_00020bf0(angle);
            object->value_1C.y += (s32)func_00022e60() % 10 + 5;
            object->value_1C.x = state->value_04.x + x;
            object->value_1C.z = state->value_04.z + z;
            if (object->value_1C.y > 250.0f) {
                func_00262434(state->entries[i].object);
                func_002623C4(state->entries[i].object);
                state->entries[i].done = 1;
            }
        }
        state->value_10 += 3.0f;
        /* Only entries already marked at loop entry contribute to this count. */
        if (done == 9) {
            func_00262C80();
            nextMessage = 0x1003;
            goto advance;
        }
        break;
    }
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00258E68(u16 message, EffectContext0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Reuse the scalar first-store form of the P05 pointer views. */
        *(u8 **)state = p01_context_80220F68;
        state->value_0C = p01_pointer_80220F6C[0];
        func_0026C90C(state->context[0], 0x28);
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_00262C64(0x11, 0x1001);
        break;
    case 0x1001: {
        /* Capture this byte before resetting the shared halfword. */
        u8 value = state->context[0];

        p05_halfword_80220F6A = 0;
        p01_byte_80220F68 = value;
        func_00262AB0((void *)func_00258A28);
        func_00262C64(-1, 0x1002);
        break;
    }
    case 0x1002:
        func_0024E490(state->value_0C, (const u8 *)&D_80209EFC[3], 2);
        func_0024E9BC(0, state->context[0], 0xA1);
        func_00262C64(3, 0x1003);
        break;
    case 0x1003:
        func_0024DA10(state->value_0C, &D_80209EFC[2]);
        func_00262C64(0x10, 0x1004);
        break;
    case 0x1004:
        func_0024DA50(state->value_0C, &D_80209EFC[1]);
        func_0025CA7C(state->value_0C, D_80209FD4);
        func_0025D678(D_80209FD8);
        func_00262C64(0xC, 0x1005);
        break;
    case 0x1005:
        func_0024DA10(state->value_0C, &D_80209EFC[0]);
        func_0025CAF0(state->value_0C, 0, 0);
        func_00262C64(0xA, 0x1006);
        break;
    case 0x1006:
        func_0026C90C(state->context[0], 0x2A);
        func_00262C64(6, 0x1007);
        break;
    case 0x1007:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002590C0(u16 message, P05ScanState *state)
{
    s16 kind;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        func_0024C428(state->values, p01_byte_80220F68);
        state->index = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        kind = (s32)func_00022e60() % 3;
        if (state->values[state->index] != 0xFF) {
            func_0024DA10(state->values[state->index], &D_80209F20[kind]);
            if (kind == 2) {
                p01_byte_80220F68 = state->values[state->index];
                func_00262AB0((void *)func_00259FD4);
            }
            state->index++;
            func_00262C64(4, 0x1000);
        } else {
            func_00262C64(0x2D, 0x1001);
        }
        break;
    case 0x1001:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00259230(u16 message, P05TableRootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->values = p01_pointer_80220F6C;
        state->value_0C = state->values[0];
        state->index = 0;
        func_0026C90C(state->context[0], 0x28);
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_00262C64(0x11, 0x1001);
        break;
    case 0x1001: {
        u8 value = state->context[0];

        p05_halfword_80220F6A = 1;
        p01_byte_80220F68 = value;
        func_00262AB0((void *)func_00258A28);
        func_00262C64(-1, 0x1002);
        break;
    }
    case 0x1002:
        p01_byte_80220F68 = state->value_0C;
        func_00262AB0((void *)func_002590C0);
        func_0024E9BC(0, state->context[0], 0xA2);
        func_00262830(0x1003);
        break;
    case 0x1003: {
        u8 value = state->values[state->index];

        if (value != 0xFF) {
            func_0024DA10(value, &D_80209F1A[0]);
            func_0025CAF0(value, 0xF, 0);
        }
        state->index++;
        if (state->values[state->index] == 0xFF) {
            func_0025CAF0(state->context[0], 0x1E, 0);
            func_00262C64(0x19, 0x1004);
        } else {
            func_00262C64(7, 0x1003);
        }
        break;
    }
    case 0x1004:
        func_0026C90C(state->context[0], 0x2A);
        func_00262C64(0x14, 0x1005);
        break;
    case 0x1005:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00259480(u16 message, P06State59480 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100: {
        u8 value;
        P06Vec3 *first;
        P06Vec3 *second;
        P06Vec3 *direction;

        state->value_00 = p06_pointer_80220F68;
        state->value_04 = p06_data_80220F6C;
        value = func_0024C3EC(state->value_00[0]);
        if (func_0024BCE8(state->value_00[0]) != 0) {
            value -= 3;
        } else {
            value += 3;
        }
        first = &state->value_08;
        func_0024BF04(value, (struct P01Vec3 *)(first), 0x10);
        second = &state->value_14;
        func_0024C0DC(state->value_04, (struct P01Vec3 *)(second), 0.0f, 75.26275634765625f, 0.0f);
        direction = &state->value_20;
        func_0024C7A4(direction, second, first);
        state->value_2C = func_0025EF78(direction);
        func_0025EFC8(direction);
        state->value_34 = state->value_2C / 14.0f;
        state->value_38 = resource_alloc(16);
        state->value_3C = resource_alloc(16);
        state->value_40 = resource_alloc(16);
        state->value_30 = 0.0f;
        state->value_38[0] = 0.0f;
        state->value_38[1] = state->value_2C / 3.0f;
        state->value_38[2] = (state->value_2C + state->value_2C) / 3.0f;
        state->value_38[3] = state->value_2C;
        state->value_3C[0] = 0.0f;
        state->value_3C[1] = state->value_2C * p06_double_8020A298;
        state->value_3C[2] = state->value_3C[1];
        state->value_3C[3] = 0.0f;
        func_0026C9CC(4, state->value_38, state->value_3C, state->value_40);
        state->value_44 = 0;
        func_00262830(0x1000);
        break;
    }
    case 0x1000: {
        u8 *records = p06_data_80209F3E;
        /* Each result has successive payload and header pointer views. */
        union { u8 *payload; P06Object4C *header; } first;
        u8 *initial = func_0024CE74((struct Ce74InputRecord *)(records));
        union { u8 *payload; P06Object4C *header; } second;
        first.payload = initial;
        second.payload = func_0024CDD8(records + 0x1E);

        /* Convert the returned payload views back to their physical headers. */
        first.header = (P06Object4C *)(first.payload - 0x1C);
        state->value_48 = first.header;
        func_0026241C(first.header, 2, 11);
        second.header = (P06Object4C *)(second.payload - 0x1C);
        state->value_4C = second.header;
        func_0026241C(second.header, 2, 11);
        func_00262830(0x1001);
        break;
    }
    case 0x1001: {
        P06Object4C *first = state->value_48;
        P06Object4C *second = state->value_4C;
        P06Vec3 position;
        P06Vec3 output;
        P06Vec3 basis = p06_data_8020A288;
        void *firstPayload;
        void *secondPayload;

        func_0025EEF8(&basis, &state->value_20, &basis);
        func_0025EE90(&basis, -1.0f, &basis);
        firstPayload = (u8 *)first + 0x1C;
        secondPayload = (u8 *)second + 0x1C;
        if ((state->value_30 += state->value_34) >= state->value_2C) {
            state->value_30 = state->value_2C;
        }
        func_0025EE90(&basis,
            func_0026CBDC(state->value_30, 4, state->value_38, state->value_3C, state->value_40),
            &output);
        first->value_4C.x = output.x + state->value_08.x + state->value_30 * state->value_20.x;
        first->value_4C.y = output.y + state->value_08.y + state->value_30 * state->value_20.y;
        first->value_4C.z = output.z + state->value_08.z + state->value_30 * state->value_20.z;
        func_0025F058(firstPayload, secondPayload);
        second->value_4C.y = func_001FF7EC((s16)second->value_4C.x, (s16)second->value_4C.z);
        position.x = first->value_4C.x;
        position.y = first->value_4C.y - 5.0f;
        position.z = first->value_4C.z;
        func_0024D180(&position, p06_data_80209F3E + 6);
        if (state->value_44++ == 14) {
            func_00262434(state->value_48);
            state->value_48->value_10 = 9;
            func_00262434(state->value_4C);
            state->value_4C->value_10 = 2;
            func_00262C80();
            func_00262830(0x1002);
        }
        break;
    }
    case 0x1002:
        func_0024CD40(state);
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00259904(u16 message, P06State59904 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Scalar view retains the first-field store before the global load. */
        *(u8 **)state = p06_pointer_80220F68;
        state->value_0C = p06_pointer_80220F6C[0];
        func_00262830(0x1000);
        break;
    case 0x1000:
        p06_pointer_80220F68 = state->value_00;
        /* Initialization reads a pointer here. Handoff writes its first byte. */
        *(u8 *)&p06_pointer_80220F6C = state->value_0C;
        func_00262AB0(func_00259480);
        func_0024E9BC(0, state->value_00[0], 0xA3);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001: {
        u8 *records = p06_data_80209F4A;

        func_0024DA10(state->value_0C, records);
        func_0024DA10(state->value_0C, records + 0xC);
        func_0024E9BC(0, state->value_00[0], 0xA4);
        func_00262830(0x1002);
        break;
    }
    case 0x1002:
        func_0024DA10(state->value_0C, p06_data_80209F4A + 6);
        func_0025CAF0(state->value_0C, 0x19, 0);
        func_00262C64(0x23, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00259A8C(u16 message, P04Value0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Retain the observed context store before the shared-pointer load. */
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_0C = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(state->value_0C, D_80209F62);
        func_0024E9BC(0, state->context[0], 0xA5);
        func_00262C64(2, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_0C, D_80209F68);
        func_00262C64(9, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_0C, D_80209F6E);
        func_0024DA10(state->value_0C, D_80209F6E + 12);
        func_0025CAF0(state->value_0C, 0x19, 0xA);
        func_0025CB60((u32)(state->pointer + 1), 0x1B, 5);
        func_00262C64(0x15, 0x1003);
        break;
    case 0x1003:
        func_0024DA10(state->value_0C, D_80209F74);
        func_00262C64(0x19, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00259C44(u16 message, EffectContext0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->value_0C = p01_pointer_80220F6C[0];
        func_00262830(0x1000);
        break;
    case 0x1000: {
        P01Vec3 from;
        P01Vec3 to;
        P01Vec3 direction;
        P05FactoryRecord *record = &D_80209F80[3];
        P01PlacementObject *object = func_0024CDD8(record);

        func_0024BF04(state->context[0], &from, 0);
        func_0024BF04(state->value_0C, &to, 0);
        func_0024C7A4(&direction, &to, &from);
        func_0025EFC8(&direction);
        func_0024C7D8(&direction, object);
        object->value_30.x = from.x;
        object->value_30.y = from.y;
        object->value_30.z = from.z;
        func_0024E490(state->context[0], (const u8 *)(record - 3), 3);
        func_0024E9BC(0, state->context[0], 0xA6);
        func_00262C64(0x30, 0x1001);
        break;
    }
    case 0x1001: {
        P01Vec3 from;
        P01Vec3 to;
        P01Vec3 direction;
        P05FactoryRecord *record = &D_80209F80[4];
        P01PlacementObject *object = func_0024CDD8(record);

        func_0024BF04(state->context[0], &from, 0);
        func_0024BF04(state->value_0C, &to, 0);
        func_0024C7A4(&direction, &to, &from);
        func_0025EFC8(&direction);
        func_0024C7D8(&direction, object);
        object->value_30.x = to.x;
        object->value_30.y = to.y;
        object->value_30.z = to.z;
        func_0024DA10(state->value_0C, record + 1);
        func_0024E9BC(0, state->context[0], 0xA7);
        func_0025CAF0(state->value_0C, 0xA, 0xA);
        func_00262C64(7, 0x1002);
        break;
    }
    case 0x1002:
        func_0024DA10(state->value_0C, &D_80209F80[6]);
        func_00262C64(0x1F, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00259EC8(u16 message, EffectContext0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Retain the observed context store before the shared-pointer load. */
        *(u8 **)state = p01_context_80220F68;
        state->value_0C = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(state->value_0C, D_80209FAA);
        func_0024DC20(state->value_0C, (struct Dc20InputRecord *)(D_80209FAA + 6), 8);
        func_0024E9BC(0, state->context[0], 0xA8);
        func_0025CAF0(state->value_0C, 0x14, 0x14);
        func_00262C64(0x44, 0x1001);
        break;
    case 0x1001:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00259FD4(u16 message, u8 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state[0] = p01_byte_80220F68;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_00262C64(0xF, 0x1001);
        break;
    case 0x1001:
        func_0024E490(state[0], D_80209F32, 2);
        func_00262C64(0x1D, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}
