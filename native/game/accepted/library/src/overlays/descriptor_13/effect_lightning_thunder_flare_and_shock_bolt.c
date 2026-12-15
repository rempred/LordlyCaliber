/*
 * Sequence Lightning, Thunder Flare and Shock Bolt.
 * func_00275FF0 grows two bolt paths from the source to the
 * target and fades them as the spell handlers time impacts.
 */
#include "common/types.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_presentation_p04.h"
#include "game/effect_presentation_p06_internal.h"

typedef struct P06Record75FF0 {
    u16 value_00, value_02, value_04;
    u8 unknown_06[0x4A];
} P06Record75FF0;

typedef struct P06State75FF0 {
    u8 *value_00;
    u8 value_04, unknown_05;
    s16 value_06;
    u8 unknown_08[0x10];
    u8 value_18, value_19, value_1A, value_1B;
    void *value_1C;
    P06Record75FF0 *value_20;
} P06State75FF0;

/* The callback prototypes use distinct tags even when both pointers coincide.
 * Keep the initial scalar store before the shared pointer reload. */
typedef struct P06State762F0 { u8 *value_00, *value_04; } P06State762F0;

typedef struct P06PositionObject { u8 unknown_00[0x10]; s32 value_10; } P06PositionObject;

typedef struct P06State7651C { u8 *value_00, *value_04; } P06State7651C;

typedef struct P06State767BC { u8 *value_00, *value_04; } P06State767BC;

typedef struct P06State76998 { u8 *value_00, *value_04; } P06State76998;

typedef struct P06State76B0C { u8 *value_00, *value_04; } P06State76B0C;

typedef struct P06State76CE8 { u8 *value_00, *value_04; } P06State76CE8;

typedef struct P04PointersState {
    u8 *context;
    u8 *pointer;
} P04PointersState;

extern u8 *p06_pointer_80220F68;
extern u8 p06_data_80220F6C;
extern u8 p06_data_80220F6D;
extern u8 *p06_pointer_80220F6C;
extern u8 p06_data_802256AC[];
extern u8 p06_data_802256B2[];
extern u8 p06_data_802256B8[];
extern u8 p06_data_802256CA[];
extern u8 p06_data_802256C4[];
extern u8 p06_data_802256D0[];
extern u8 p06_data_802256E8[];
extern u8 p06_data_802256D6[];
extern u8 p06_data_802256DC[];
extern u8 p06_data_802256F4[];
extern u8 p06_data_802256EE[];
extern u8 p06_data_802256FA[];
extern u8 p06_data_80225712[];
extern u8 p06_data_80225700[];
extern u8 p06_data_80225706[];
extern u8 *p01_context_80220F68;
extern u8 *p01_pointer_80220F6C;
extern u8 D_80225718[];
extern u8 D_8022571E[];
extern u8 D_80225724[];

s32 func_00275FF0(u16 message, P06State75FF0 *state)
{
    float first[3], second[3];

    switch (message) {
    case 0x101:
        if (state->value_20 != 0) {
            resource_free(state->value_20);
        }
        func_00275EB0((struct P06State75EB0 *)(state->value_1C));
        func_00261E30(state->value_1C);
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p06_pointer_80220F68;
        state->value_04 = p06_data_80220F6C;
        state->value_18 = p06_data_80220F6D;
        state->value_20 = 0;
        state->value_1C = 0;
        state->value_1C = func_00261DA8(func_00275EE0);
        func_00275E68((struct P06State75E68 *)(state->value_1C));
        func_00262830(0x1000);
        break;
    case 0x1000:
        if (battle_actor_is_side_zero(battle_roster_lookup_actor(state->value_00[0]))) {
            state->value_19 = 1;
        } else {
            state->value_19 = 0;
        }
        func_0024C204(state->value_00, (struct P01Vec3 *)(first), 0x20);
        if (state->value_04 < 20) {
            func_0024BF04(state->value_04, (struct P01Vec3 *)(second), 0x10);
        } else {
            func_0024BF04(state->value_04, (struct P01Vec3 *)(second), 0);
        }
        first[1] += 20.0f;
        if (state->value_19) {
            second[1] -= 5.0f;
        } else {
            second[1] += 5.0f;
        }
        state->value_1A = 1;
        state->value_06 = 255;
        state->value_20 = resource_alloc(0x9E);
        state->value_20[0].value_00 = 0;
        state->value_20[0].value_02 = 16;
        state->value_20[0].value_04 = 48;
        state->value_20[1].value_00 = 1;
        state->value_20[1].value_02 = 14;
        state->value_20[1].value_04 = 48;
        state->value_1B = func_00279D58((struct P06Vec79A90 *)(first), (struct P06Vec79A90 *)(second), (u8 *)(state->value_20));
        func_00275E3C(state->value_1C);
        func_00275D8C(state->value_1C, (s32)state->value_20);
        func_00275DA0(state->value_1C, state->value_06);
        func_00275DC4((struct P06IntegerVector75DC4 *)(state->value_1C), first, second);
        func_00262830(0x1001);
        break;
    case 0x1001:
        func_00275DBC(state->value_1C, state->value_1A);
        if (state->value_1A++ < state->value_1B) {
            func_00262830(0x1001);
        } else {
            func_00262C64(5, 0x1002);
        }
        break;
    case 0x1002:
        func_00275DA0(state->value_1C, state->value_06);
        state->value_06 -= 20;
        if (state->value_06 < 0) {
            func_00275E4C(state->value_1C);
            func_00262C64(1, 0x101);
        }
        break;
    }
    return 0;
}

s32 func_002762F0(u16 message, P06State762F0 *state)
{
    float position[3];

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p06_pointer_80220F68;
        state->value_04 = p06_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->value_00);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_00262830(0x1003);
        break;
    case 0x1003:
        func_0024C204(state->value_00, (struct P01Vec3 *)(position), 0x20);
        position[1] += 20.0f;
        ((P06PositionObject *)func_0024D41C(position, p06_data_802256AC))->value_10 = 10;
        func_0026CCB4(position[0], position[1], position[2], 200);
        if (state->value_00[0] != state->value_04[0]) {
            func_00262C64(10, 0x1004);
        } else {
            func_00262C64(10, 0x1005);
        }
        break;
    case 0x1004:
        p06_pointer_80220F68 = *(u8 **)state;
        *(u8 *)&p06_pointer_80220F6C = (*(u8 **)((u8 *)state + 4))[0];
        func_0024E9BC(0, (*(u8 **)state)[0], 0x1D);
        p06_data_80220F6D = 0;
        func_00262AB0(func_00275FF0);
        func_00262C64(2, 0x1005);
        break;
    case 0x1005:
        func_0024E9BC(0, state->value_04[0], 0x1E);
        func_0024DA10(state->value_04[0], p06_data_802256B2);
        func_0025CAF0(state->value_04[0], 5, 25);
        func_00262C64(37, 0x1006);
        break;
    case 0x1006:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0027651C(u16 message, P06State7651C *state)
{
    float position[3];

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p06_pointer_80220F68;
        state->value_04 = p06_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->value_00);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        if (state->value_00[0] != state->value_04[0]) {
            func_00262830(0x1003);
        } else {
            func_00262C64(1, 0x1006);
        }
        break;
    case 0x1003:
        func_0024C204(state->value_00, (struct P01Vec3 *)(position), 0x20);
        position[1] += 20.0f;
        ((P06PositionObject *)func_0024D180(position, p06_data_802256AC))->value_10 = 10;
        func_0026CCB4(position[0], position[1], position[2], 100);
        func_00262C64(10, 0x1004);
        break;
    case 0x1004:
        *(u8 *)&p06_pointer_80220F6C = (*(u8 **)((u8 *)state + 4))[0];
        func_0024E9BC(0, (*(u8 **)state)[0], 0x1F);
        {
            /* Capture the pointer before the intervening shared byte clear. */
            u8 *saved = *(u8 **)state;
            p06_data_80220F6D = 0;
            p06_pointer_80220F68 = saved;
        }
        func_00262AB0(func_00275FF0);
        func_00262C64(3, 0x1006);
        break;
    case 0x1006:
        func_0024E9BC(0, state->value_04[0], 0x20);
        func_0024DA10(state->value_04[0], p06_data_802256B2);
        func_0025CAF0(state->value_04[0], 5, 20);
        func_0025CB60((u32)(state->value_04 + 1), 15, 18);
        func_00262C64(7, 0x1007);
        break;
    case 0x1007: {
        u8 *records = p06_data_802256B8;
        func_0024DA10(state->value_04[0], records);
        func_0024DA10(state->value_04[0], records + 6);
        func_00262C64(35, 0x1008);
        break;
    }
    case 0x1008:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002767bc(u16 message, P06State767BC *state)
{
    switch (message) {
    case 0x101:
        func_00262C80();
        func_00262B68();
        break;
    case 0x100:
        state->value_04 = p06_pointer_80220F6C;
        func_00262830(0x1001);
        break;
    case 0x1001: {
        u8 *records = p06_data_802256CA;
        func_0024E9BC(0, state->value_00[0], 0x21);
        func_0024DA10(state->value_04[0], records);
        func_0024DA10(state->value_04[0], records + 0x18);
        func_00262C64(5, 0x1002);
        break;
    }
    case 0x1002:
        func_0024DA10(state->value_04[0], p06_data_802256C4);
        func_00262C64(7, 0x1003);
        break;
    case 0x1003:
        func_00262C80();
        func_00262C64(12, 0x1004);
        break;
    case 0x1004:
        func_0024DA10(state->value_04[0], p06_data_802256D0);
        func_00262C64(3, 0x1005);
        break;
    case 0x1005:
        func_0024DA10(state->value_04[0], p06_data_802256E8);
        func_00262C64(13, 0x1006);
        break;
    case 0x1006:
        func_0024DA10(state->value_04[0], p06_data_802256D6);
        func_00262C64(9, 0x1007);
        break;
    case 0x1007:
        func_0024DA10(state->value_04[0], p06_data_802256DC);
        func_00262C64(35, 0x101);
        break;
    }
    return 0;
}

s32 func_00276998(u16 message, P06State76998 *state)
{
    s32 result = 0;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p06_pointer_80220F68;
        state->value_04 = p06_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->value_00);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_00262830(0x1003);
        /* This message also executes the following handoff. */
    case 0x1003:
        p06_pointer_80220F6C = state->value_04;
        func_00262AB0(func_002767bc);
        func_00262C64(-1, 0x1004);
        break;
    case 0x1004:
        func_0025CAF0(state->value_04[0], 0, 40);
        func_0025CB60((u32)(state->value_04 + 1), 35, 15);
        func_00262C64(80, 0x1005);
        break;
    case 0x1005:
        func_002628E4(0x101);
        break;
    default:
        result = 0;
        break;
    }
    return result;
}

s32 func_00276b0c(u16 message, P06State76B0C *state)
{
    switch (message) {
    case 0x101:
        func_00262C80();
        func_00262B68();
        break;
    case 0x100:
        state->value_04 = p06_pointer_80220F6C;
        func_00262830(0x1001);
        break;
    case 0x1001: {
        u8 *records = p06_data_802256F4;
        func_0024E9BC(0, state->value_00[0], 0x22);
        func_0024DA10(state->value_04[0], records);
        func_0024DA10(state->value_04[0], records + 0x18);
        func_00262C64(5, 0x1002);
        break;
    }
    case 0x1002:
        func_0024DA10(state->value_04[0], p06_data_802256EE);
        func_00262C64(1, 0x1003);
        break;
    case 0x1003:
        func_00262C80();
        func_00262C64(1, 0x1004);
        break;
    case 0x1004:
        func_0024DA10(state->value_04[0], p06_data_802256FA);
        func_00262C64(4, 0x1005);
        break;
    case 0x1005:
        func_0024DA10(state->value_04[0], p06_data_80225712);
        func_00262C64(30, 0x1006);
        break;
    case 0x1006:
        func_0024DA10(state->value_04[0], p06_data_80225700);
        func_00262C64(9, 0x1007);
        break;
    case 0x1007:
        func_0024DA10(state->value_04[0], p06_data_80225706);
        func_00262C64(35, 0x101);
        break;
    }
    return 0;
}

s32 func_00276ce8(u16 message, P06State76CE8 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p06_pointer_80220F68;
        state->value_04 = p06_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->value_00);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_00262830(0x1003);
        /* This message also executes the following handoff. */
    case 0x1003:
        p06_pointer_80220F6C = state->value_04;
        func_00262AB0(func_00276b0c);
        func_00262C64(-1, 0x1004);
        break;
    case 0x1004:
        func_0025CAF0(state->value_04[0], 5, 35);
        func_0025CB60((u32)(state->value_04 + 1), 30, 15);
        func_00262C64(90, 0x1005);
        break;
    case 0x1005:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00276e48(u16 message, P04PointersState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Retain the observed context store before the shared-pointer load. */
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024E9BC(0, state->context[0], 0x23);
        func_0024DA10(state->pointer[0], D_80225718);
        func_00262C64(0x15, 0x1003);
        break;
    case 0x1003:
        func_0024DA50(state->pointer[0], D_8022571E);
        func_00262C64(1, 0x1004);
        break;
    case 0x1004:
        func_0024DA10(state->pointer[0], D_80225724);
        func_0025CAF0(state->pointer[0], 5, 0xF);
        func_00262C64(0x28, 0x1005);
        break;
    case 0x1005:
        func_002628E4(0x101);
        break;
    }
    return 0;
}
