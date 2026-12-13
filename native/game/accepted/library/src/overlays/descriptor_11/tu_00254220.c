#include "common/types.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_commands_e09.h"
#include "game/effect_math_e04.h"
#include "game/effect_presentation_p04.h"
#include "game/effect_presentation_p05.h"
#include "game/effect_runtime_e03.h"

typedef struct P01Vec3 {
    float x, y, z;
} P01Vec3;

typedef struct P01PlacementState {
    u8 *context;
    u8 value_04;
    u8 unknown_05[3];
    P01Vec3 value_08;
    P01Vec3 value_14;
    P01Vec3 value_20;
    s16 index_2C;
} P01PlacementState;

typedef struct P01PlacementObject {
    u8 unknown_00[0x30];
    P01Vec3 value_30;
} P01PlacementObject;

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

typedef struct P03LoopState {
    u8 *context;
    u8 *values;
    u8 first;
    u8 unknown_09;
    s16 index;
} P03LoopState;

typedef struct P04ShortState {
    u8 *context;
    u8 unknown_04[4];
    u8 value_08;
} P04ShortState;

typedef struct P04CounterState {
    u8 *context;
    u8 *pointer;
    u8 value_08;
    u8 unknown_09;
    s16 counter_0A;
} P04CounterState;

typedef struct P05PointerState {
    u8 *context;
    u8 *values;
    u8 first;
} P05PointerState;

extern u8 *p01_context_80220F68;
extern u8 *p01_pointer_80220F6C;
extern u8 p01_data_80209BB0[];
extern u8 p01_data_80209BBC[];
extern u8 p01_data_80209C14[];
extern u8 p01_data_80209C0C[];
extern u8 p01_data_80209BD4[];
extern u8 p01_data_80209C24[];
extern u8 p01_data_80209C1C[];
extern u8 D_80209BE0[];
extern u8 D_80209C2C[];
extern u8 D_80209C34[];
extern u8 D_80209BF2[];
extern u8 D_80209C3C[];
extern u8 D_80209C44[];
extern u8 p03_data_80209C04[];
extern u8 p03_data_80209C4C[];
extern u8 p03_data_80209C54[];
extern u8 D_800EB240[];
extern u8 D_80209C62[];
extern u8 D_80209C5C[];
extern u8 D_80209CD4[];
extern u8 D_80209CDC[];
extern u8 D_80209C68[];
extern u8 D_80209C6E[];
extern u8 D_80209CE4[];
extern u8 D_80209CEC[];
extern u8 D_80209CF4[];
extern s16 D_80209CFC[];
extern s16 D_80209D04[];
extern u8 D_80209D0C[];
extern u8 D_80209C7A[];
extern u8 D_80209D14[];
extern u8 D_80209D1C[];
extern u8 D_80209C98[];
extern u8 D_80209CB6[];
extern u8 D_80209D24[];
extern s32 D_80209D2C[];
extern u8 D_80209D3C[];
extern u8 p03_data_80209CBC[];
extern u8 p03_data_80209D44[];
extern u8 p03_data_80209D4C[];
extern u8 D_80209D54[];
extern u8 D_80209D90[];
extern u8 D_80209D98[];
extern u8 D_80209DA0[];
extern u8 D_80209DA8[];
/* Descriptor 11 views remain inside original data_0025e890. */
extern P05BuilderSpec D_80209D66[];
extern u8 D_80209DB0[];
extern u8 D_80209DB8[];
extern u8 D_80209DBC[];
extern u8 D_80209DC4[];
extern u8 D_80209DCC[];
extern u8 D_80209DD4[];
extern u8 D_80209DD8[];
extern u8 D_80209DE0[];
extern u8 p03_data_80209D8A[];
extern u8 p03_data_80209DE8[];
extern u8 p03_data_80209DF0[];
extern u8 p01_byte_80220F68;
extern u8 p03_data_80209CC8[];
extern u8 p03_data_80209CC2[];

extern void func_0024C7A4(void *, void *, void *);
extern P01PlacementObject *func_0024CFAC(void *, s32);

s32 func_0025630C(u16 message, u8 *state);

static inline s32 p01_select_index(P01PlacementState *state, const s16 *cells)
{
    /* The halfword flag preserves the observed return/join scheduling. */
    s16 valid = 1;

    switch (cells[1]) {
    case 2:
        state->index_2C = cells[0] + 1;
        break;
    case 1:
        if (cells[0] != 0) {
            state->index_2C = cells[0];
        } else {
            valid = 0;
        }
        break;
    case 0:
        if (cells[0] == 2) {
            state->index_2C = 1;
        } else {
            valid = 0;
        }
        break;
    }
    return valid;
}

s32 func_00254220(u16 message, P01PlacementState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100: {
        P01Vec3 *from = &state->value_08;
        P01Vec3 *to = &state->value_14;
        P01Vec3 *direction = &state->value_20;

        state->context = p01_context_80220F68;
        state->value_04 = *(u8 *)&p01_pointer_80220F6C;
        state->index_2C = 0;
        func_0024C204(state->context, from, 0);
        func_0024BF04(state->value_04, to, 0);
        func_0024C7A4(direction, to, from);
        func_0025EFC8(direction);
        func_00262830(0x1000);
        break;
    }
    case 0x1000: {
        s16 cells[2];
        s32 endX;
        s32 startX;

        endX = (s32)state->value_14.x;
        cells[0] = (endX < 0 ? -endX : endX) / 38 - 2;
        startX = (s32)state->value_08.x;
        cells[1] = (startX < 0 ? -startX : startX) / 38 - 2;
        func_00262830(p01_select_index(state, cells) ? 0x1002 : 0x1004);
        break;
    }
    case 0x1002: {
        P01PlacementObject *object = func_0024CFAC(p01_data_80209BB0, 4);
        P01PlacementObject *auxiliary = func_0024CDD8(p01_data_80209BB0 + 30);

        func_0024C7D8(&state->value_20, object);
        object->value_30.x = state->value_08.x
            + (state->index_2C * 38) * state->value_20.x;
        object->value_30.y = state->value_08.y
            + (state->index_2C * 38) * state->value_20.y;
        object->value_30.z = state->value_08.z
            + (state->index_2C * 38) * state->value_20.z;
        func_0025F058(object, auxiliary);
        func_0024E9BC(0, state->context[0], 0x7A);
        func_00262C64(0xB, 0x1003);
        break;
    }
    case 0x1003: {
        P01PlacementObject *object = func_0024CDD8(p01_data_80209BB0 + 6);
        P01Vec3 position;

        func_0024C7D8(&state->value_20, object);
        position.x = state->value_08.x
            + ((state->index_2C + 2) * 38) * state->value_20.x;
        position.y = state->value_08.y
            + ((state->index_2C + 2) * 38) * state->value_20.y;
        position.z = state->value_08.z
            + ((state->index_2C + 2) * 38) * state->value_20.z;
        object->value_30.x = position.x;
        object->value_30.y = position.y;
        object->value_30.z = position.z;
        func_0024D180(&position, p01_data_80209BB0 + 18);
        func_00262C64(4, 0x1004);
        break;
    }
    case 0x1004: {
        P01PlacementObject *object = func_0024CFAC(p01_data_80209BB0, 4);
        P01PlacementObject *auxiliary = func_0024CDD8(p01_data_80209BB0 + 30);

        func_0024C7D8(&state->value_20, object);
        object->value_30.x = state->value_14.x + -76.0f * state->value_20.x;
        object->value_30.y = state->value_14.y + -76.0f * state->value_20.y;
        object->value_30.z = state->value_14.z + -76.0f * state->value_20.z;
        func_0025F058(object, auxiliary);
        func_0024E9BC(0, state->context[0], 0x7A);
        func_00262C64(0xB, 0x1005);
        break;
    }
    case 0x1005:
        func_00262C80();
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00254718(u16 message, P01RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Keep the first context store before the following shared load. */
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
        func_00262AB0((void *)func_00254220);
        func_0025DB00(state->context, (const Func0025DAB0Input *)(p01_data_80209C0C));
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, p01_data_80209BBC);
        func_0024DA10(state->value_08, p01_data_80209BBC + 12);
        func_0024E9BC(0, state->context[0], 0x7B);
        func_0025CAF0(state->value_08, 0xA, 0xF);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_80209C14);
        func_00262C64(0x17, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002548AC(u16 message, P01ExtendedRootState *state)
{
    u8 *value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Keep the first context store before the following shared load. */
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
        func_00262AB0((void *)func_00254220);
        func_0025DB00(state->context, (const Func0025DAB0Input *)(p01_data_80209C1C));
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, p01_data_80209BD4);
        func_0024DA10(state->value_08, p01_data_80209BD4 + 6);
        func_0024E9BC(0, state->context[0], 0x7D);
        func_0025CAF0(state->value_08, 0xF, 0xF);
        func_0025CB60((u32)(state->value_04 + 1), 0x14, 0xA);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)p01_data_80209C24);
        func_00262C64(0x31, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00254A58(u16 message, P04RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Retain the observed context store before the shared-pointer load. */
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
        func_0024DA10(state->value_08, D_80209BE0);
        func_0024DA10(state->value_08, D_80209BE0 + 12);
        func_0024DC20(state->value_08, (struct Dc20InputRecord *)(D_80209BE0 + 6), 5);
        func_0024E9BC(0, state->context[0], 0x7E);
        func_0025CAF0(state->value_08, 0x37, 5);
        func_0025CB60((u32)(state->pointer + 1), 0x41, 0);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209C2C);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209C34);
        func_00262C64(0x48, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00254BD4(u16 message, P04RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Retain the observed context store before the shared-pointer load. */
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
        func_0024DA10(state->value_08, D_80209BF2);
        func_0024DA10(state->value_08, D_80209BF2 + 12);
        func_0024DC20(state->value_08, (struct Dc20InputRecord *)(D_80209BF2 + 6), 5);
        func_0024E9BC(0, state->context[0], 0x7F);
        func_0025CAF0(state->value_08, 0x37, 5);
        func_0025CB60((u32)(state->pointer + 1), 0x41, 0);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209C3C);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209C44);
        func_00262C64(0x48, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00254D50(u16 message, P03LoopState *state)
{
    u8 value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* The first scalar pointer store preserves the observed access order. */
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
        func_0025DAB0(state->first, (const Func0025DAB0Input *)p03_data_80209C4C);
        func_00262830(0x1002);
        /* fall through */
    case 0x1002:
        value = state->values[state->index];
        if (value != 0xFF) {
            func_0024DA10(value, p03_data_80209C04);
            func_0024E9BC(0, state->context[0], 0x80);
            func_0025CAF0(value, 0x1E, 0xA);
            func_0024E898(value, 0xFF);
        }
        state->index++;
        if (state->values[state->index] == 0xFF) {
            func_0025DAB0(value, (const Func0025DAB0Input *)p03_data_80209C54);
            func_00262C64(0x34, 0x1003);
        } else {
            func_00262C64(0x19, 0x1002);
        }
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00254F34(u16 message, P04ShortState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Retain the observed context store before the shared-pointer load. */
        *(u8 **)state = p01_context_80220F68;
        state->value_08 = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DC20(state->value_08, (struct Dc20InputRecord *)(D_80209C62), 6);
        func_0024E9BC((s32)D_800EB240, state->context[0], 0x83);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209CD4);
        func_00262C64(0x17, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, D_80209C5C);
        func_0025CAF0(state->value_08, 5, 0xA);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209CDC);
        func_00262C64(0x12, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002550A4(u16 message, P04CounterState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100: {
        u8 first;

        /* Capture the byte before the following state writes. */
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        first = *state->pointer;
        state->counter_0A = 0;
        state->value_08 = first;
        func_00262830(0x1000);
        break;
    }
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_08, D_80209C68);
        func_0024DC20(state->value_08, (struct Dc20InputRecord *)(D_80209C68 + 12), 6);
        func_0024E9BC(0, state->context[0], 0x84);
        func_0025CAF0(state->value_08, 7, 0xA);
        if (state->pointer[1] == 0xFF) {
            func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209CE4);
            func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209CEC);
            func_00262C64(0x2D, 0x1003);
        } else {
            func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209CF4);
            func_00262C64(0xD, 0x1002);
        }
        break;
    case 0x1002: {
        P01Vec3 positions[4];
        s16 value;

        func_0024C57C(state->value_08, positions, 0);
        value = func_0024C2F8(&positions[D_80209D04[state->counter_0A]]);
        if (value != -1) {
            s16 index;

            for (index = 0; state->pointer[index] != (u8)value; index++) {
            }
            func_0024DA10(state->pointer[index], D_80209C6E);
            func_0025CAF0(state->pointer[index], 7, 0);
        }
        if (state->counter_0A == 3) {
            func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209D0C);
            func_00262C64(0x12, 0x1003);
        } else {
            func_00262C64(D_80209CFC[state->counter_0A++], 0x1002);
        }
        break;
    }
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00255344(u16 message, P04RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Retain the observed context store before the shared-pointer load. */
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
        func_0024DA10(state->value_08, D_80209C7A);
        func_0024DA10(state->value_08, D_80209C7A + 24);
        func_0024E9BC(0, state->context[0], 0x85);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209D14);
        func_00262C64(0xD, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, D_80209C7A + 18);
        func_00262830(0x1003);
        break;
    case 0x1003:
        func_0024DA10(state->value_08, D_80209C7A + 6);
        func_00262C64(0x1C, 0x1004);
        break;
    case 0x1004:
        func_0024DA10(state->value_08, D_80209C7A + 12);
        func_0025CAF0(state->value_08, 3, 5);
        func_0025CB60((u32)(state->pointer + 1), 5, 0);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209D1C);
        func_00262C64(0x23, 0x1005);
        break;
    case 0x1005:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00255540(u16 message, P04CounterState *state)
{
    P01Vec3 positions[4];

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Retain the observed context store before the shared-pointer load. */
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_08 = *state->pointer;
        state->counter_0A = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_08, D_80209C98);
        func_0024DA10(state->value_08, D_80209C98 + 24);
        func_0024E9BC(0, state->context[0], 0x86);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209D24);
        func_00262C64(0xD, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, D_80209C98 + 18);
        func_00262830(0x1003);
        break;
    case 0x1003:
        func_0024DA10(state->value_08, D_80209C98 + 6);
        func_00262C64(0x1C, 0x1004);
        break;
    case 0x1004:
        func_0024DA10(state->value_08, D_80209C98 + 12);
        func_0025CAF0(state->value_08, 8, 5);
        func_0025CB60((u32)(state->pointer + 1), 0xC, 0);
        func_00262C64(4, 0x1005);
        break;
    case 0x1005:
        func_0024C57C(state->value_08, positions, 0);
        func_0024D180(&positions[D_80209D2C[state->counter_0A]], D_80209CB6);
        if (state->counter_0A++ == 3) {
            func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209D3C);
            func_00262C64(0x17, 0x1006);
        } else {
            func_00262C64(2, 0x1005);
        }
        break;
    case 0x1006:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002557C4(u16 message, P03LoopState *state)
{
    u8 value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* The first scalar pointer store preserves the observed access order. */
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
        func_0025DAB0(state->first, (const Func0025DAB0Input *)p03_data_80209D44);
        func_00262830(0x1002);
        /* fall through */
    case 0x1002:
        value = state->values[state->index];
        if (value != 0xFF) {
            func_0024DA10(value, p03_data_80209CBC);
            func_0024DC20(value, (struct Dc20InputRecord *)(p03_data_80209CBC + 0x12), 7);
            *(u8 *)&p01_context_80220F68 = value;
            func_00262AB0((void *)func_0025630C);
            func_0024E9BC(0, state->context[0], 0x87);
            func_0025CAF0(value, 0x1E, 7);
            func_0024E898(value, 0xFF);
        }
        state->index++;
        if (state->values[state->index] == 0xFF) {
            func_0025DAB0(value, (const Func0025DAB0Input *)p03_data_80209D4C);
            func_00262C64(0x39, 0x1003);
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

s32 func_002559E0(u16 message, P04ShortState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Retain the observed context store before the shared-pointer load. */
        *(u8 **)state = p01_context_80220F68;
        state->value_08 = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024E490(state->value_08, D_80209D54, 2);
        func_0024E9BC(0, state->context[0], 0x8A);
        func_0025CAF0(state->value_08, 0x1E, 0xF);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209D90);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209D98);
        func_00262C64(0x48, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00255B20(u16 message, P04RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Retain the observed context store before the shared-pointer load. */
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
        func_0024DA10(state->value_08, D_80209D54);
        func_0024DA10(state->value_08, D_80209D54 + 12);

        func_0024E9BC(0, state->context[0], 0x8B);
        func_0025CAF0(state->value_08, 0x1E, 0xF);
        func_0025CB60((u32)(state->pointer + 1), 0x32, 0xC);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209DA0);
        func_0025DAB0(state->value_08, (const Func0025DAB0Input *)D_80209DA8);
        func_00262C64(0x58, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00255C8C(u16 message, P05PointerState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Preserve the observed first store before the shared-pointer load. */
        *(u8 **)state = p01_context_80220F68;
        state->values = p01_pointer_80220F6C;
        state->first = state->values[0];
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0025D8A4((s16 *)(D_80209DB0), (s16 *)(D_80209DB8));
        func_00262830(0x1002);
        /* fall through */
    case 0x1002: {
        float scale = 0.75f;
        P05BuilderSpec *records = &D_80209D66[3];

        func_0024DA90(state->first, &records[0], scale);
        func_0024DA90(state->first, &records[1], scale);
        func_0024E9BC(0, state->context[0], 0x8C);
        func_0025DAB0(state->first, (const Func0025DAB0Input *)D_80209DBC);
        func_00262C64(0x13, 0x1003);
        break;
    }
    case 0x1003:
        func_0024DA90(state->first, &D_80209D66[1], 0.75f);
        func_00262C64(9, 0x1004);
        break;
    case 0x1004:
        func_0024DA90(state->first, &D_80209D66[2], 0.75f);
        func_00262C64(8, 0x1005);
        break;
    case 0x1005: {
        float scale = 0.75f;
        P05BuilderSpec *records = D_80209D66;

        func_0024DA90(state->first, &records[0], scale);
        func_0024DA90(state->first, &records[5], scale);
        func_0025CAF0(state->first, 0xA, 0xA);
        func_0025CB60((u32)(state->values + 1), 0xA, 0xA);
        func_0025DAB0(state->first, (const Func0025DAB0Input *)D_80209DC4);
        func_00262C64(0x22, 0x1006);
        break;
    }
    case 0x1006:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00255F00(u16 message, P05PointerState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Preserve the observed first store before the shared-pointer load. */
        *(u8 **)state = p01_context_80220F68;
        state->values = p01_pointer_80220F6C;
        state->first = state->values[0];
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0025D8A4((s16 *)(D_80209DCC), (s16 *)(D_80209DD4));
        func_00262830(0x1002);
        /* fall through */
    case 0x1002:
        func_0024E490(state->first, (const u8 *)&D_80209D66[3], 2);
        func_0024E9BC(0, state->context[0], 0x8D);
        func_0025DAB0(state->first, (const Func0025DAB0Input *)D_80209DD8);
        func_00262C64(0x13, 0x1003);
        break;
    case 0x1003:
        func_0024DA10(state->first, &D_80209D66[1]);
        func_00262C64(9, 0x1004);
        break;
    case 0x1004:
        func_0024DA10(state->first, &D_80209D66[2]);
        func_00262C64(8, 0x1005);
        break;
    case 0x1005: {
        P05BuilderSpec *records = D_80209D66;

        func_0024DA10(state->first, &records[0]);
        func_0024DA10(state->first, &records[5]);
        func_0025CAF0(state->first, 0xA, 0xA);
        func_0025CB60((u32)(state->values + 1), 0xA, 0xA);
        func_0025DAB0(state->first, (const Func0025DAB0Input *)D_80209DE0);
        func_00262C64(0x22, 0x1006);
        break;
    }
    case 0x1006:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00256128(u16 message, P03LoopState *state)
{
    u8 value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* The first scalar pointer store preserves the observed access order. */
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
        func_0025DAB0(state->first, (const Func0025DAB0Input *)p03_data_80209DE8);
        func_00262830(0x1002);
        /* fall through */
    case 0x1002:
        value = state->values[state->index];
        if (value != 0xFF) {
            func_0024DA10(value, p03_data_80209D8A);
            func_0024E9BC(0, state->context[0], 0x8E);
            func_0025CAF0(value, 0x1E, 2);
            func_0024E898(value, 0xFF);
        }
        state->index++;
        if (state->values[state->index] == 0xFF) {
            func_0025DAB0(value, (const Func0025DAB0Input *)p03_data_80209DF0);
            func_00262C64(0x2B, 0x1003);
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

s32 func_0025630C(u16 message, u8 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *state = p01_byte_80220F68;
        func_00262830(0x1001);
        break;
    case 0x1001:
        func_00262C64(0x15, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(*state, p03_data_80209CC8);
        func_00262C64(0x13, 0x1003);
        break;
    case 0x1003:
        func_0024DA10(*state, p03_data_80209CC2);
        func_00262C64(0x28, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}
