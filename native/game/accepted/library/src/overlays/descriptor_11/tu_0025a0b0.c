#include "common/types.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_callbacks_p02.h"
#include "game/effect_commands_e09.h"
#include "game/effect_model_e06.h"
#include "game/effect_presentation_p04.h"
#include "game/effect_presentation_p05.h"
#include "game/effect_runtime_e03.h"

typedef struct P04Value0CState {
    u8 *context;
    u8 *pointer;
    u8 unknown_08[4];
    u8 value_0C;
} P04Value0CState;

typedef struct P04Halfword0AObject {
    u8 unknown_00[0xA];
    u16 value_0A;
} P04Halfword0AObject;

typedef struct P04ObjectPointerState {
    u8 *context;
    u8 *pointer;
    u8 unknown_08[4];
    u8 value_0C;
    u8 unknown_0D[3];
    P04Halfword0AObject *object_10;
} P04ObjectPointerState;

typedef struct P05FlagObject {
    u8 unknown_00[0xA];
    u16 flags_0A;
} P05FlagObject;

typedef struct P05ObjectRootState {
    u8 *context;
    u8 *values;
    u8 unknown_08[4];
    u8 value_0C;
    u8 unknown_0D[3];
    P05FlagObject *object;
} P05ObjectRootState;

typedef struct P05ThreeStepState {
    u8 unknown_00;
    u8 value_01;
    s16 index;
} P05ThreeStepState;

typedef struct P05Value0CState {
    u8 *context;
    u8 *values;
    u8 unknown_08[4];
    u8 value_0C;
} P05Value0CState;

typedef struct P05TableRootState {
    u8 *context;
    u8 *values;
    u8 unknown_08[4];
    u8 value_0C;
    u8 unknown_0D;
    s16 index;
} P05TableRootState;

/* Scalar context stores keep the write ahead of the shared pointer load. */
extern u8 *p01_context_80220F68;
extern u8 *p01_pointer_80220F6C;
extern u8 D_80209FE0[];
extern u8 D_80209FFE[];
extern u8 D_8020A01C[];
extern u8 D_8020A034[];
extern u8 D_8020A03A[];
extern u8 D_8020A046[];
extern u8 D_8020A05E[];
extern u8 D_8020A070[];
extern P05FactoryRecord D_8020A07C[];
extern u8 D_8020A13C[];
extern u8 D_8020A144[];
extern u8 p01_byte_80220F69;
extern u8 D_8020A094[];
extern s16 D_8020A148[];
extern P05FactoryRecord D_8020A09A[];
extern u8 D_8020A150[];
extern u8 D_8020A158[];
extern u8 D_8020A0CA[];
extern P05FactoryRecord D_8020A0E2[];
extern u8 D_8020A15C[];
extern u8 D_8020A100[];
extern u8 D_8020A106[];
extern u8 D_8020A10C[];
extern u8 D_8020A118[];
extern u8 D_8020A11E[];
extern u8 D_8020A160[];
extern u8 D_8020A168[];
extern u8 D_8020A124[];

extern void *battle_roster_lookup_actor(u32);
extern s32 battle_actor_primary_class_is_135_136_or_161(void *);
extern void battle_call_callback_f4(s16, s32);

s32 func_0025A0B0(u16 message, P04Value0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_0C = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024E490(state->value_0C, D_80209FE0, 5);
        func_0024E9BC(0, state->context[0], 0xA9);
        func_0025CAF0(state->value_0C, 5, 5);
        func_0025CB60((u32)(state->pointer + 1), 8, 5);
        func_00262C64(0x19, 0x1001);
        break;
    case 0x1001:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025A1BC(u16 message, P04Value0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_0C = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024E490(state->value_0C, D_80209FFE, 3);
        func_0024DC20(state->value_0C, (struct Dc20InputRecord *)(D_80209FFE + 0x12), 9);
        func_0024DA10(state->value_0C, D_80209FFE + 0x18);
        func_0024E9BC(0, state->context[0], 0xAA);
        func_0025CAF0(state->value_0C, 5, 5);
        func_0025CB60((u32)(state->pointer + 1), 0xA, 3);
        func_00262C64(0x26, 0x1001);
        break;
    case 0x1001:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025A2F0(u16 message, P04Value0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_0C = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(state->value_0C, D_8020A01C);
        func_0024DA50(state->value_0C, D_8020A01C + 6);
        func_0024E490(state->value_0C, D_8020A01C + 12, 2);
        func_0024E9BC(0, state->context[0], 0xAB);
        func_0025CAF0(state->value_0C, 5, 5);
        func_0025CB60((u32)(state->pointer + 1), 0x11, 0);
        func_00262C64(0x14, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_0C, D_8020A034);
        func_00262C64(0x19, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025A450(u16 message, P04ObjectPointerState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_0C = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(state->value_0C, D_8020A03A);
        state->object_10 = func_0024DA10(state->value_0C, D_8020A03A + 6);
        func_0024E9BC(0, state->context[0], 0xAC);
        func_0025CAF0(state->value_0C, 8, 5);
        func_0025CB60((u32)(state->pointer + 1), 0x1C, 0);
        func_00262C64(0x1A, 0x1001);
        break;
    case 0x1001:
        state->object_10->value_0A &= ~0x1000;
        func_00262C64(0xD, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025A5A4(u16 message, P04Value0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_0C = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024E490(state->value_0C, D_8020A046, 4);
        func_0024E9BC(0, state->context[0], 0xAD);
        func_0025CAF0(state->value_0C, 0xA, 0xA);
        func_0025CB60((u32)(state->pointer + 1), 0x14, 5);
        func_00262C64(0x26, 0x1001);
        break;
    case 0x1001:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025A6B0(u16 message, P04Value0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_0C = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024E490(state->value_0C, D_8020A05E, 3);
        func_0024DA10(state->value_0C, D_8020A05E + 0x18);
        func_0024E9BC(0, state->context[0], 0xAE);
        func_0025CAF0(state->value_0C, 0xA, 0xA);
        func_0025CB60((u32)(state->pointer + 1), 0x23, 5);
        func_00262C64(0x13, 0x1001);
        break;
    case 0x1001:
        func_0024DA50(state->value_0C, D_8020A070);
        func_00262C64(0x2D, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025A804(u16 message, P05ObjectRootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->values = p01_pointer_80220F6C;
        state->value_0C = state->values[0];
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025D8A4((s16 *)(D_8020A13C), (s16 *)(D_8020A144));
        func_00262830(0x1001);
        /* fall through */
    case 0x1001: {
        P05FactoryRecord *record = &D_8020A07C[0];

        state->object = func_0024DA10(state->value_0C, record);
        func_0024DA50(state->value_0C, record + 1);
        func_0024DA10(state->value_0C, record + 3);
        func_0024E9BC(0, state->context[0], 0xAF);
        func_00262C64(0x11, 0x1002);
        break;
    }
    case 0x1002:
        func_0024DA10(state->value_0C, &D_8020A07C[2]);
        func_00262C64(0x12, 0x1003);
        break;
    case 0x1003:
        func_00269324((struct E06RepackStateA *)(state->object));
        state->object->flags_0A &= 0xEFFF;
        func_0025CAF0(state->value_0C, 0xF, 5);
        func_0025CB60((u32)(state->values + 1), 0x12, 0);
        func_00262C64(0x23, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025A9D0(u16 message, P05ThreeStepState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->value_01 = p01_byte_80220F69;
        state->index = 0;
        func_00262830(0x1000);
        break;
    case 0x1000: {
        s16 nextMessage = state->index == 2 ? 0x1001 : 0x1000;

        func_0024DA10(state->value_01, D_8020A094);
        func_00262C64(D_8020A148[state->index++], nextMessage);
        break;
    }
    case 0x1001:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025AACC(u16 message, P05Value0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->values = p01_pointer_80220F6C;
        state->value_0C = state->values[0];
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025D8A4((s16 *)(D_8020A150), (s16 *)(D_8020A158));
        func_00262830(0x1001);
        /* fall through */
    case 0x1001:
        p01_byte_80220F69 = state->value_0C;
        func_00262AB0((void *)func_0025A9D0);
        func_0024DA10(state->value_0C, &D_8020A09A[2]);
        func_0024E9BC(0, state->context[0], 0xB0);
        func_00262830(0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_0C, &D_8020A09A[0]);
        func_00262C64(3, 0x1003);
        break;
    case 0x1003:
        func_0024DA10(state->value_0C, &D_8020A09A[1]);
        func_00262C64(0x14, 0x1004);
        break;
    case 0x1004: {
        P05FactoryRecord *record = &D_8020A09A[3];

        func_0024DA10(state->value_0C, record);
        func_0024DA50(state->value_0C, record + 1);
        func_0024DA10(state->value_0C, record + 2);
        func_0025CAF0(state->value_0C, 0xF, 5);
        func_0025CB60((u32)(state->values + 1), 0x14, 3);
        func_00262830(0x1005);
        break;
    }
    case 0x1005:
        func_0024DA10(state->value_0C, &D_8020A09A[6]);
        func_00262C64(7, 0x1006);
        break;
    case 0x1006:
        func_0024DA10(state->value_0C, &D_8020A09A[7]);
        func_00262C64(0x19, 0x1007);
        break;
    case 0x1007:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025AD30(u16 message, P04Value0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_0C = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024E490(state->value_0C, D_8020A0CA, 2);
        func_0024DC20(state->value_0C, (struct Dc20InputRecord *)(D_8020A0CA + 0xC), 0xA);
        func_0024DA10(state->value_0C, D_8020A0CA + 0x12);
        func_0024E9BC(0, state->context[0], 0xB1);
        func_0025CAF0(state->value_0C, 0x2D, 5);
        func_0025CB60((u32)(state->pointer + 1), 0x32, 3);
        func_00262C64(0x48, 0x1001);
        break;
    case 0x1001:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025AE64(u16 message, P05TableRootState *state)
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
        if ((s16)func_0024BCA0(state->value_0C) != 0) {
            state->index++;
        }
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(state->value_0C, &D_8020A0E2[2]);
        func_0024E9BC(0, state->context[0], 0xB2);
        func_00262C64(8, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_0C, &D_8020A0E2[3]);
        func_00262C64(4, 0x1002);
        break;
    case 0x1002: {
        P05FactoryRecord *record = &D_8020A0E2[0];

        func_0025D678(D_8020A15C);
        func_0024DA50(state->value_0C, record);
        func_0024DC20(state->value_0C, (struct Dc20InputRecord *)(record + 4), 0xB);
        func_00262C64(2, 0x1003);
        break;
    }
    case 0x1003: {
        u8 value;

        func_0024DA10(state->value_0C, &D_8020A0E2[1]);
        if (battle_actor_primary_class_is_135_136_or_161(battle_roster_lookup_actor(state->values[state->index])) == 0) {
            func_0025D394(state->values + state->index);
        }
        value = state->values[state->index];
        if (value == 0xFF) {
            battle_call_callback_f4(value, -1);
        }
        func_0025CB60((u32)(state->values + state->index), 0x32, 0);
        func_00262C64(0x41, 0x1004);
        break;
    }
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025B0A4(u16 message, P04Value0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_0C = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(state->value_0C, D_8020A100);
        func_0024DC20(state->value_0C, (struct Dc20InputRecord *)(D_8020A100 + 0x12), 0xC);
        func_0024E9BC(0, state->context[0], 0xB3);
        func_00262C64(5, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_0C, D_8020A106);
        func_00262C64(5, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_0C, D_8020A118);
        func_00262C64(4, 0x1003);
        break;
    case 0x1003:
        func_0024DC20(state->value_0C, (struct Dc20InputRecord *)(D_8020A10C), 0xD);
        func_0025CAF0(state->value_0C, 0xA, 0xA);
        func_0025CB60((u32)(state->pointer + 1), 0x28, 3);
        func_00262C64(0x41, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025B264(u16 message, P05Value0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->values = p01_pointer_80220F6C;
        state->value_0C = state->values[0];
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025D8A4((s16 *)(D_8020A160), (s16 *)(D_8020A168));
        func_00262830(0x1001);
        /* fall through */
    case 0x1001:
        func_0024DA10(state->value_0C, D_8020A11E);
        func_0024E9BC(0, state->context[0], 0xB4);
        func_0025CAF0(state->value_0C, 0x32, 5);
        func_0025CB60((u32)(state->values + 1), 0x37, 0);
        func_00262C64(0x40, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025B394(u16 message, P04Value0CState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_0C = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024E490(state->value_0C, D_8020A124, 4);
        func_0024E9BC(0, state->context[0], 0xB5);
        func_0025CAF0(state->value_0C, 0x3C, 5);
        func_0025CB60((u32)(state->pointer + 1), 0x41, 2);
        func_00262C64(0x51, 0x1001);
        break;
    case 0x1001:
        func_002628E4(0x101);
        break;
    }
    return 0;
}
