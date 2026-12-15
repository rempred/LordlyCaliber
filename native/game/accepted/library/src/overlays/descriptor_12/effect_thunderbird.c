/*
 * Stage Thunderbird for each target. Fade the casting side, move the model
 * along a four-point spline and trigger impact objects, sound and strike
 * contact in func_0026ce74.
 */
#include "common/bcopy.h"
#include "game/sound_channel.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_callbacks_p02.h"
#include "game/effect_commands_e09.h"
#include "game/effect_dispatch_e07.h"
#include "game/effect_math_e04.h"
#include "game/effect_presentation_p06_internal.h"
#include "game/effect_task_700b0.h"

typedef struct P02MotionState {
    P06Vec3 value_00;
    P06Vec3 value_0C;
    float value_18;
    float value_1C;
    float value_20;
    u8 unknown_24[0xC];
    float value_30[4];
    float value_40[4];
    float value_50[4];
} P02MotionState;

typedef struct P02Object {
    u8 unknown_00[0xC];
    P06Vec3 value_0C;
    u8 unknown_18[0x10];
    void *value_28;
    u8 unknown_2C[0x10];
    P02MotionState *value_3C;
} P02Object;

typedef struct P02RenderObject {
    u8 unknown_00[0xA];
    u16 flags_0A;
    u8 unknown_0C[4];
    u32 value_10;
    u8 unknown_14[8];
    u8 value_1C[0x40];
} P02RenderObject;

typedef struct P02ChildState {
    P06Vec3 value_00, value_0C, value_18;
    u8 unknown_24[3];
    u8 value_27;
    u32 value_28;
    s32 value_2C;
    P02RenderObject *value_30;
    s16 value_34;
    u16 value_36;
    u32 unknown_38;
    P02MotionState *value_3C;
} P02ChildState;

typedef struct P02RootState {
    s16 value_00;
    u16 unknown_02;
    u8 *value_04;
    void *value_08;
    s32 value_0C;
    s32 value_10;
    s32 value_14;
    void *value_18;
    void *value_1C;
    void *value_20;
} P02RootState;

typedef struct P02Parameters {
    s32 value_00;
    float value_04;
    float value_08;
    float value_0C;
    s32 value_10;
} P02Parameters;

typedef struct P02CreatedD714 {
    u8 unknown_00[0x48];
    u32 value_48;
    u32 value_4C;
    s32 value_50;
} P02CreatedD714;

extern s32 D_80220F68;
extern u8 *p01_context_80220F68;
extern SoundChannel D_800EB290;
extern SoundChannel D_800EB240;
extern u8 *p01_pointer_80220F6C;
extern void *p01_pointer_80220F70;

extern void battle_call_callback_f4(s16, s32);

void func_0026CCF0(s32 a)
{
    D_80220F68 = a;
    func_00262AB0(func_0026d670);
}

void func_0026cd1c(void *stateView)
{
    /* This helper uses the documented offset view of its caller's payload. */
    P02Object *object = stateView;
    P02MotionState *state = object->value_3C;
    P06Vec3 position;

    state->value_00.x = object->value_0C.x;
    state->value_00.y = object->value_0C.y;
    state->value_00.z = object->value_0C.z;
    func_0026C834((u32)object->value_28, &position);
    state->value_0C.x = position.x - object->value_0C.x;
    state->value_0C.y = position.y - object->value_0C.y;
    state->value_0C.z = position.z - object->value_0C.z;
    state->value_1C = func_0025EF78(&state->value_0C);
    state->value_18 = 0.0f;
    state->value_20 = 10.0f;
    func_0025EE90(&state->value_0C, 1.0f / state->value_1C, &state->value_0C);
    state->value_30[0] = 0.0f;
    state->value_40[0] = 0.0f;
    state->value_40[3] = 0.0f;
    state->value_30[3] = state->value_1C;
    state->value_30[1] = state->value_1C / 6.0f;
    state->value_30[2] = state->value_1C / 2.0f;
    state->value_40[2] = state->value_1C / 6.0f;
    state->value_40[1] = -state->value_1C / 20.0f;
    func_0026C9CC(4, state->value_30, state->value_40, state->value_50);
    state->value_1C -= 40.0f;
}

/* Keeping the complete phase inline lets the pinned compiler rematerialize
 * the target-vector address at each call, preserving the retail saved registers. */
static __inline__ void p02_message_1004(P02ChildState *state)
{
    s32 value;
    P06Vec3 target;
    void *ptr;
    P02RenderObject *object;
    func_002623C4(state->value_30);
    ptr = battle_roster_lookup_actor(state->value_28);
    func_0026C7C4(ptr, &target);
    object = func_00269798(0x23);
    object->flags_0A |= 0x8000;
    func_0026C684(ptr, object->value_1C);
    ptr = object->value_1C;
    func_0025F150(ptr, &target);
    object = func_0026a45c(0x24);
    object->flags_0A |= 0x8000;
    func_0026C3F8(object->value_1C);
    ptr = object->value_1C;
    func_0025F150(ptr, &target);
    object = func_0026a45c(0x25);
    object->flags_0A |= 0x8000;
    func_0026C3F8(object->value_1C);
    ptr = object->value_1C;
    func_0025F150(ptr, &target);
    battle_call_callback_f4((s16)state->value_28, 10);
    value = 0xDA;
    switch (state->value_2C) {
    case 6: value = 0xDC; break;
    case 7: value = 0xDE; break;
    }
    func_0024E9BC((s32)&D_800EB240, state->value_27, value);
    func_00262830(0x1005);
}

/* Use the payload address directly to retain KMC register allocation. */
#define state ((P02ChildState *)payload)

s32 func_0026ce74(u32 command, void *payload)
{
    u16 message = (u16)command;
    s32 result = 0;
    void *transform_data;
    P06Vec3 position;
    float height;
    float zero;
    s32 value;

    switch (message) {
    case 0x101:
        resource_free(state->value_3C);
        func_00262B68();
        break;
    case 0x100:
        bzero(state, 0x40);
        state->value_3C = resource_alloc(0x60);
        state->value_30 = func_0026BF74(0x28);
        func_0026241C(state->value_30, 1, 15);
        func_00262830(0x1002);
        break;
    case 0x1002: {
        if (func_0024BCE8(state->value_27)) {
            state->value_0C.x = 247.0f;
            state->value_00.x = -1.0f;
        } else {
            state->value_0C.x = -247.0f;
            state->value_00.x = 1.0f;
        }
        state->value_0C.z = 0.0f;
        state->value_0C.y = 60.0f;
        zero = state->value_0C.z;
        state->value_00.z = zero;
        state->value_00.y = zero;
        state->value_18.x = zero;
        state->value_18.y = 1.0f;
        state->value_18.z = zero;
        func_0026cd1c(state);
        transform_data = state->value_30;
        transform_data = ((P02RenderObject *)transform_data)->value_1C;
        func_0025F530(&state->value_00, &state->value_18, transform_data);
        func_0025F150(transform_data, &state->value_0C);
        value = 0xD9;
        switch (state->value_2C) {
        case 6: value = 0xDB; break;
        case 7: value = 0xDD; break;
        }
        func_0024E9BC((s32)&D_800EB290, state->value_27, value);
        func_00262830(0x1003);
        break;
    }
    case 0x1003: {
        P02MotionState *motion;
        P02RenderObject *object;
        motion = state->value_3C;
        if (motion->value_1C <= (motion->value_18 += motion->value_20)) {
            motion->value_18 = motion->value_1C;
            func_00262830(0x1004);
        }
        height = func_0026CBDC(motion->value_18, 4, motion->value_30,
                               motion->value_40, motion->value_50);
        func_0025EE90(&motion->value_0C, motion->value_18, &position);
        position.x += motion->value_00.x + height * 0.0f;
        position.y += motion->value_00.y + height;
        position.z += motion->value_00.z + height * 0.0f;
        state->value_00.x = position.x - state->value_0C.x;
        state->value_00.y = position.y - state->value_0C.y;
        state->value_00.z = position.z - state->value_0C.z;
        transform_data = state->value_30;
        state->value_0C.x = position.x;
        state->value_0C.y = position.y;
        state->value_0C.z = position.z;
        transform_data = ((P02RenderObject *)transform_data)->value_1C;
        func_0025F530(&state->value_00, &state->value_18, transform_data);
        func_0025F150(transform_data, &state->value_0C);
        if (++state->value_34 >= 4) {
            state->value_34 = 0;
            p01_context_80220F68 = (u8 *)state->value_30->value_10;
            func_0025F058(state->value_30->value_1C,
                          (u8 *)func_00262AB0((void *)func_0026d670) + 0x24);
        }
        if (motion->value_1C / 2.0f <= motion->value_18) {
            state->value_36 = 1;
            func_00262434(state->value_30);
            state->value_30->value_10 = 0x10;
        }
        break;
    }
    case 0x1004:
        p02_message_1004(state);
        break;
    case 0x1000:
        if (state->value_36) result = 1;
        break;
    case 0x1001:
        if (*(u16 *)((u8 *)state - 0x1C) == 0x1005) result = 1;
        break;
    }
    return result;
}
#undef state

s32 func_0026d354(u16 message, P02RootState *state)
{
    void *temporary;
    P02Parameters *parameters;
    s32 direction;
    s32 value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)((u8 *)state + 4) = p01_context_80220F68;
        *(u8 **)((u8 *)state + 8) = p01_pointer_80220F6C;
        state->value_00 = *(u16 *)&p01_pointer_80220F70;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->value_04);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
    case 0x1002:
        /* Keep this parameter address live across the direction query.  Moving
         * its initialization below the call changes the saved-register choice
         * in the pinned compiler, even though the final address setup is later.
         */
        parameters = (P02Parameters *)&p01_context_80220F68;
        direction = func_0024BCE8(state->value_04[0]);
        p01_context_80220F68 = (u8 *)direction;
        if (direction) {
            *(float *)&p01_pointer_80220F6C = 228.0f;
        } else {
            *(float *)&p01_pointer_80220F6C = -228.0f;
        }
        parameters->value_08 = 50.0f;
        parameters->value_0C = 0.0f;
        parameters->value_10 = 1;
        temporary = func_00262AB0((void *)func_0026FBF0);
        func_0026285C(temporary, 0x1007);
        state->value_18 = temporary;
        state->value_20 = func_0026F548(
            battle_actor_is_side_zero(battle_roster_lookup_actor(state->value_04[0])), 20);
        state->value_0C = state->value_10 = state->value_14 = 0;
        value = 0x24;
        switch (state->value_00) {
        case 6: value = 0x25; break;
        case 7: value = 0x26; break;
        }
        func_0024E9BC((s32)&D_800EB240, state->value_04[0], value);
        func_00262830(0x1003);
        break;
    case 0x1003:
        ++state->value_0C;
        if (func_0026285C(state->value_18, 0x1005)) {
            func_00262830(0x1004);
        }
        break;
    case 0x1004: {
        u8 byte = state->value_04[0];
        ((u8 *)&p01_context_80220F68)[2] = byte;
        *(u16 *)&p01_context_80220F68 = byte;
        p01_pointer_80220F6C = *(u8 **)((u8 *)state + 8);
        p01_pointer_80220F70 = (void *)func_0026d714;
        state->value_1C = func_00262AB0((void *)func_0026F578);
        func_00262830(0x1005);
        break;
    }
    case 0x1005:
        if (func_0026285C(state->value_1C, 0x1003)) {
            func_0026285C(state->value_1C, 0x101);
            func_0026285C(state->value_18, 0x1008);
            func_00262830(0x1006);
        }
        break;
    case 0x1006:
        ++state->value_10;
        if (!state->value_14 && state->value_10 >= state->value_0C - 20) {
            func_0026285C(state->value_20, 0x1003);
            state->value_14 = 1;
        }
        if (func_0026285C(state->value_18, 0x1006)) {
            func_0026285C(state->value_18, 0x101);
            func_00262830(0x1007);
        }
        break;
    case 0x1007:
        func_00262830(0x101);
        break;
    }
    return 0;
}

s32 func_0026d670(u32 command, void *payload)
{
    E09State700B0 *state = payload;
    /* Retail narrows the command before comparing and forwarding it. */
    u16 message = command;
    s32 result = 0;

    if (message == 0x100) {
        state->value_44 = (u32)p01_context_80220F68;
        state->value_40 = func_0026C010(0x28);
        state->value_40->value_10 = state->value_44;
        state->value_40->value_0A |= 0x2000;
        state->value_4C = 0xFF;
        state->value_4E = 0x40;
        state->value_50 = 0x80;
        state->value_52 = 0;
        func_00262830(0x1000);
    } else {
        /* Forward the registered payload itself; this preserves its retail lifetime. */
        result = func_002700B0(message, payload);
    }
    return result;
}

void *func_0026d714(s16 value, u32 first, u32 second, s32 unusedOrdinal)
{
    P02CreatedD714 *created = func_00262AB0((void *)func_0026ce74);

    created->value_48 = first;
    created->value_4C = second;
    created->value_50 = value;
    /* F578 supplies this fourth argument; this creator does not consume it. */
    (void)unusedOrdinal;
    return created;
}
