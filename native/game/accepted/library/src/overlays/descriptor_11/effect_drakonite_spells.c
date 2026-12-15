/*
 * Stage Tempest, Annihilation, Meteor Strike and White Mute for
 * Drakonite effect IDs 0x2F through 0x32. Coordinate actor fades,
 * scene color changes and strike contacts.
 */
#include "common/types.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_callbacks_p02.h"
#include "game/effect_commands_e09.h"
#include "game/effect_presentation_p04.h"
#include "game/effect_presentation_p05.h"
#include "game/effect_runtime_e03.h"

typedef struct P05LoopState {
    u8 *context;
    u8 *values;
    u8 first;
    u8 unknown_09;
    s16 index;
} P05LoopState;

typedef struct P05ValueObject {
    u8 unknown_00[0xC];
    s32 value_0C;
} P05ValueObject;

typedef struct P05StepState {
    u8 value_00;
    u8 unknown_01[3];
    u8 phase_04;
    u8 unknown_05;
    s16 counter_06;
} P05StepState;

typedef struct P05CountdownState {
    u8 value_00;
    u8 unknown_01[5];
    s16 counter_06;
} P05CountdownState;

typedef struct P05PointerState {
    u8 *context;
    u8 *values;
    u8 first;
} P05PointerState;

typedef struct P05IndexedByteState {
    u8 value_00;
    u8 value_01;
    s16 index_02;
} P05IndexedByteState;

extern P05FactoryRecord p03_data_802098A0[];
extern P05FactoryRecord D_80209970[];
extern P05FactoryRecord D_80209994[];
extern P05FactoryRecord D_802099A0[];
extern P05FactoryRecord D_802099AC[];
extern s16 D_802099D8[];
extern s16 D_802099E4[];
extern u8 D_802099EC[];
extern s16 D_802099F0[];
extern u16 D_802099F4[];
extern s16 D_802099FC[];
extern s16 D_80209A04[];
extern u8 D_80209A08[];
extern u8 D_80209A0C[];
extern s16 D_80209A10[];
extern s16 D_80209A14[];
extern s16 D_80209A1C[];
extern u8 D_80209A20[];
extern u8 D_80209A24[];
extern s16 D_80209A2C[];
extern s16 D_80209A38[];
extern u8 D_80209A40[];

extern u8 *p01_context_80220F68;
extern u8 *p01_pointer_80220F6C;
extern u8 p01_byte_80220F69;
extern u8 p01_byte_80220F68;

/* Scalar accesses keep the store and reload order across the shared parameter views. */
s32 func_002510E0(u16 message, P05LoopState *state)
{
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
    case 0x1001: {
        s16 index;

        func_0025D8A4((s16 *)(D_802099D8), (s16 *)(D_802099E4));
        for (index = 0; state->context[index] != 0xFF; index++) {
            func_0025CA7C(state->context[index], D_802099EC);
        }
        func_00262830(0x1002);
        /* The original immediately enters the next command's body. */
    }
        /* fall through */
    case 0x1002:
        func_0024E408(0x71);
        func_0024E9BC(0, state->context[0], 0x53);
        func_00262C64(0xE, 0x1003);
        break;
    case 0x1003: {
        P05SixByteRecord *records = D_80209970;
        P05ValueObject *object;

        object = func_0024DA10(0x21, &records[0]);
        object->value_0C = 30000;
        object = func_0024DA10(0x21, &records[1]);
        object->value_0C = 20000;
        object = func_0024DA10(0x21, &records[2]);
        object->value_0C = 10000;
        func_00262C64(0x4C, 0x1004);
        break;
    }
    case 0x1004:
        func_0024DA10(0x21, &D_80209970[3]);
        func_0024E9BC(0, state->context[0], 0x54);
        func_00262C64(4, 0x1005);
        break;
    case 0x1005:
        func_0024DA10(0x21, &D_80209970[4]);
        func_00262C64(0x1D, 0x1006);
        break;
    case 0x1006:
        func_0024E408(0x77);
        func_00262C64(0x23, 0x1007);
        break;
    case 0x1007:
        func_0024E408(0x78);
        func_00262830(0x1008);
        break;
    case 0x1008: {
        u8 value = state->values[state->index];

        if (value != 0xFF) {
            func_0024DA10(value, &D_80209970[5]);
            func_0025CAF0(value, 1, 0);
        }
        state->index++;
        if (state->values[state->index] == 0xFF) {
            func_00262C64(0x18, 0x1009);
        } else {
            func_00262C64(2, 0x1008);
        }
        break;
    }
    case 0x1009:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025145C(u16 message, P05StepState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->phase_04 = 0;
        state->value_00 = 12;
        state->counter_06 = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_00262C64(0x15, 0x1002);
        break;
    case 0x1002:
        if (state->counter_06 & 1) {
            state->value_00--;
        }
        func_0024E7AC(state->value_00, 2);
        state->counter_06++;
        if (state->phase_04 < 2 &&
            D_802099F0[state->phase_04] < state->counter_06) {
            state->counter_06 = 0;
            state->value_00 = 15;
            state->phase_04++;
        }
        if (state->value_00 == 0) {
            func_00262830(0x1005);
        }
        break;
    case 0x1005:
        func_0024E7AC(0xFF, 0xFF);
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002515B4(u16 message, P05LoopState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->values = p01_pointer_80220F6C;
        state->first = state->values[0];
        state->index = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001: {
        s16 index;

        func_0025D8A4((s16 *)(D_802099FC), (s16 *)(D_80209A04));
        func_0025D678(D_80209A08);
        for (index = 0; state->context[index] != 0xFF; index++) {
            func_0025CA7C(state->context[index], D_80209A0C);
        }
        func_00262830(0x1002);
    }
        /* fall through */
    case 0x1002:
        func_0024E408(0x7F);
        func_0024E9BC(0, state->context[0], 0x55);
        func_00262C64(0x28, 0x1003);
        break;
    case 0x1003:
        func_0024DA10(0x21, &D_802099AC[2]);
        func_00262C64(4, 0x1004);
        break;
    case 0x1004:
        func_0024DA10(0x21, &D_802099AC[0]);
        func_00262C64(9, 0x1005);
        break;
    case 0x1005:
        func_0024DC20(0x21, (struct Dc20InputRecord *)(&D_802099AC[1]), 1);
        func_00262C64(0x32, 0x1006);
        break;
    case 0x1006:
        func_00262AB0((void *)func_002520C4);
        func_0024E9BC(0, state->context[0], 0x56);
        func_00262C64(0xF, 0x1007);
        break;
    case 0x1007:
        func_00262AB0((void *)func_0025145C);
        func_00262830(0x1008);
        /* fall through */
    case 0x1008:
        p01_byte_80220F69 = state->first;
        p05_halfword_80220F6A = *(s16 *)((u8 *)state + 0xA);
        func_00262AB0((void *)func_00252198);
        if (state->index == 2) {
            func_0025CAF0(state->first, 0x14, 0xF);
            func_0025CB60((u32)(state->values + 1), 0x14, 0xF);
            func_00262C64(-1, 0x1009);
        } else {
            func_00262C64(D_80209A10[state->index], 0x1008);
        }
        state->index++;
        break;
    case 0x1009:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002518EC(u16 message, P05CountdownState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->counter_06 = 0x3E;
        state->value_00 = 3;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_00262C64(8, 0x1004);
        break;
    case 0x1002:
        if (state->counter_06 & 1) {
            state->value_00--;
        }
        func_0024E7AC(state->value_00, 2);
        state->counter_06++;
        if (state->counter_06 == 0x14) {
            func_00262830(0x1005);
        }
        break;
    case 0x1004:
        if (state->counter_06-- > 0) {
            func_0024E7AC(state->value_00, 2);
        } else {
            state->value_00 = 0x1E;
            func_00262830(0x1002);
        }
        break;
    case 0x1005:
        func_0024E7AC(0xFF, 0xFF);
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00251A64(u16 message, P05PointerState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->values = p01_pointer_80220F6C;
        state->first = state->values[0];
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001: {
        s16 index;

        func_0025D8A4((s16 *)(D_80209A14), (s16 *)(D_80209A1C));
        for (index = 0; state->context[index] != 0xFF; index++) {
            func_0025CA7C(state->context[index], D_80209A20);
        }
        func_00262830(0x1002);
    }
        /* fall through */
    case 0x1002:
        func_0024DA10(0x18, &D_802099AC[3]);
        func_0024E9BC(0, state->context[0], 0x57);
        func_00262C64(0x14, 0x1003);
        break;
    case 0x1003:
        func_0024DA10(0x2A, &D_802099AC[3]);
        func_00262C64(5, 0x1004);
        break;
    case 0x1004:
        func_0025D678(D_80209A24);
        func_0024DA10(0x18, &D_802099AC[4]);
        func_00262C64(0x14, 0x1005);
        break;
    case 0x1005:
        func_0025D678(D_80209A24 + 4);
        func_0024DA10(0x2A, &D_802099AC[4]);
        func_00262C64(0xB, 0x1006);
        break;
    case 0x1006:
        func_00262AB0((void *)func_002518EC);
        func_0024DA10(0x1F, &D_802099AC[5]);
        func_0024E9BC(0, state->context[0], 0x58);
        func_00262C64(0x45, 0x1007);
        break;
    case 0x1007:
        func_0024DA10(0x1F, &D_802099AC[6]);
        func_0025CAF0(state->first, 0x1E, 0);
        func_0025CB60((u32)(state->values + 1), 0x1E, 0);
        func_00262C64(0x28, 0x1008);
        break;
    case 0x1008:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00251D5C(u16 message, P05PointerState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->values = p01_pointer_80220F6C;
        state->first = state->values[0];
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001: {
        s16 index;

        func_0025D8A4((s16 *)(D_80209A2C), (s16 *)(D_80209A38));
        for (index = 0; state->context[index] != 0xFF; index++) {
            func_0025CA7C(state->context[index], D_80209A40);
        }
        func_00262830(0x1002);
    }
        /* fall through */
    case 0x1002:
        func_0024E408(0x89);
        func_0024E430(0x8A, 1.2f);
        func_0024E9BC(0, state->context[0], 0x59);
        func_00262C64(0x1B, 0x1003);
        break;
    case 0x1003:
        func_0024E408(0x86);
        func_00262C64(0x30, 0x1004);
        break;
    case 0x1004:
        func_0024E408(0x8B);
        func_0024E9BC(0, state->context[0], 0x5A);
        func_00262C64(0x14, 0x1005);
        break;
    case 0x1005:
        func_0024E430(0x87, 1.2f);
        func_00262C64(0x14, 0x1006);
        break;
    case 0x1006:
        func_0024E430(0x88, 1.1f);
        func_0025CAF0(state->first, 0x32, 0);
        func_0025CB60((u32)(state->values + 1), 0x32, 0);
        func_00262C64(0x36, 0x1007);
        break;
    case 0x1007:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00251FF8(u16 message, u8 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *state = p01_byte_80220F68;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_00262C64(0x1A, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(*state, &p03_data_802098A0[1]);
        func_00262830(0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002520C4(u16 message, void *unused)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(0x21, &D_80209994[0]);
        func_00262C64(0xC, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(0x21, &D_80209994[1]);
        func_00262C64(0x46, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00252198(u16 message, P05IndexedByteState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->value_01 = p01_byte_80220F69;
        state->index_02 = p05_halfword_80220F6A;
        state->value_00 = D_802099F4[state->index_02];
        if (func_0024BCE8(state->value_01) != 0) {
            state->value_00 += 0x12;
        }
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(state->value_00, &D_802099A0[1]);
        func_00262C64(0x11, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_00, &D_802099A0[0]);
        func_00262C64(0x22, 0x1002);
        break;
    case 0x1002:
        if (state->index_02 == 2) {
            func_00262C80();
        }
        func_002628E4(0x101);
        break;
    }
    return 0;
}
