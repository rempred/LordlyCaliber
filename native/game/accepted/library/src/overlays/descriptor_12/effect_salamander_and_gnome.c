/*
 * Stage Salamander and Gnome using the shared radial
 * draw task func_0026d918. Dispatch the spell motion
 * for each target and restore the casting side after impact.
 */
#include "game/effect_setup_lists.h"
#include "common/bcopy.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_callbacks_p02.h"
#include "game/effect_commands_e09.h"
#include "game/effect_dispatch_e07.h"
#include "game/effect_geometry_e05.h"
#include "game/effect_math_e04.h"
#include "game/effect_presentation_p06_internal.h"
#include "game/effect_task_700b0.h"

typedef struct P02Vec3 { float x, y, z; } P02Vec3;

typedef struct P02SlotD770 {
    u8 unknown_00[8];
    float value_08;
    u8 unknown_0C[8];
    float value_14[16];
    u16 unknown_54;
    u16 value_56, value_58, value_5A, value_5C;
    u16 value_5E, value_60, value_62;
    void *value_64;
    u16 value_68, value_6A;
} P02SlotD770;

typedef struct P02SecondD770 {
    u8 unknown_00[0x14];
    float value_14[16];
    u8 value_54, value_55, value_56, value_57;
    u16 value_58, value_5A, value_5C, value_5E;
} P02SecondD770;

typedef struct P02ThirdD770 {
    u8 unknown_00[0x14];
    float value_14[16];
    void *value_54;
} P02ThirdD770;

typedef struct P02RenderObject {
    u8 unknown_00[0xA];
    u16 flags_0A;
    u8 unknown_0C[4];
    s32 value_10;
    u8 unknown_14[8];
    float value_1C[16];
} P02RenderObject;

typedef struct P02StateD770 {
    u32 value_00;
    u32 unknown_04;
    P02Vec3 value_08;
    P02SlotD770 *value_14;
    P02SecondD770 *value_18;
    P02ThirdD770 *value_1C;
    P02RenderObject *value_20;
    u32 unknown_24;
    P02Vec3 value_28;
    s32 value_34;
    u32 unknown_38;
    u32 value_3C;
    void *value_40;
} P02StateD770;

typedef struct P02SlotD918 {
    u8 unknown_00[0x56];
    u16 value_56;
    u16 unknown_58, unknown_5A;
    u16 value_5C;
} P02SlotD918;

typedef struct P02RenderD918 {
    u8 unknown_00[0x1C];
    float value_1C[16];
} P02RenderD918;

typedef struct P02StateD918 {
    /* Retail rereads this counter between arithmetic stages. */
    volatile s32 value_00;
    s32 value_04;
    P02Vec3 value_08;
    P02SlotD918 *value_14;
    P02SlotD918 *value_18;
    void *value_1C;
    P02RenderD918 *value_20;
    float value_24;
    P02Vec3 value_28;
    s32 value_34, value_38;
    u32 value_3C;
    void *value_40;
} P02StateD918;

typedef struct P02MotionDCF0 {
    P02Vec3 value_00, value_0C;
    float value_18, value_1C, value_20;
} P02MotionDCF0;

typedef struct P02StateDCF0 {
    P02Vec3 value_00, value_0C, value_18;
    u8 unknown_24[3];
    u8 value_27;
    u32 value_28;
    s32 value_2C;
    P02RenderObject *value_30;
    s16 value_34;
    u16 value_36;
    P02MotionDCF0 value_38;
} P02StateDCF0;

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
    float value_00, value_04;
    u32 value_08;
    s32 value_0C, value_10, value_14;
} P02Parameters;

typedef struct P02CreatedE5C8 {
    u8 unknown_00[0x48];
    u32 value_48;
    u32 value_4C;
    s32 value_50;
} P02CreatedE5C8;

typedef struct P02MotionE64C {
    P02Vec3 value_00, value_0C;
    float value_18, value_1C, value_20;
    P02Vec3 value_24;
    float value_30[4], value_40[4], value_50[4];
} P02MotionE64C;

typedef struct P02StateE64C {
    P02Vec3 value_00, value_0C;
    u8 unknown_18[3];
    u8 value_1B;
    u32 value_1C;
    s32 value_20;
    P02RenderObject *value_24;
    s16 value_28;
    u16 value_2A;
    P02MotionE64C *value_2C;
} P02StateE64C;

typedef struct P02CreatedEDC0 {
    u8 unknown_00[0x3C];
    u32 value_3C;
    u32 value_40;
    s32 value_44;
} P02CreatedEDC0;

extern P02Vec3 p02_data_802206DC;
extern P02Vec3 p02_data_802206D0;
extern void *D_801D0770;
extern float p02_f32_80220F68[];
extern float p02_f32_80220F6C[];
extern float p02_f32_80220F70[];
extern s32 p02_word_80220F74[];
extern s32 p02_word_80220F7C[];
extern u32 p02_word_80220F78[];
extern P02Vec3 p02_data_802206E8;
extern P02Vec3 p02_data_802206F4;
extern u8 *p01_context_80220F68;
extern u8 D_800EB290[];
extern u8 D_800EB240[];
extern u8 *p01_pointer_80220F6C;
extern void *p01_pointer_80220F70;
extern s32 D_80220F68;
extern P02Vec3 p02_data_80220700;
extern float D_80220EE0[16];

extern void guTranslateF(void *, float, float, float);
extern void battle_call_callback_f4(s16, s32);

void func_0026d770(void *stateView)
{
    /* This helper uses the documented offset view of its caller's payload. */
    P02StateD770 *state = stateView;
    P02SlotD770 *first;
    P02SecondD770 *second;
    P02ThirdD770 *third;
    float *matrix;
    u32 value;
    u32 depth;

    state->value_14 = func_00263120((void *)func_00266484, 1);
    state->value_14->value_08 = 1000.0f;
    first = state->value_14;
    func_00264fc0((struct E05Header *)(state->value_40), (struct E05Descriptor *)(&first->value_64));
    first->value_5A = 0x20;
    first->value_5C = 2;
    first->value_5E = first->value_68 >> 1;
    first->value_60 = first->value_6A >> 1;
    first->value_56 = state->value_00;
    first->value_58 = state->value_3C;
    first->value_62 = 1;
    matrix = first->value_14;
    func_0025F530(&p02_data_802206DC, &p02_data_802206D0, matrix);
    func_0025F150(matrix, &state->value_08);
    state->value_18 = second = func_00263120((void *)func_00266DB0, 1);
    second->value_58 = 0;
    second->value_5A = 0;
    depth = first->value_58;
    second->value_5E = 0x20;
    second->value_56 = 0;
    second->value_55 = 0;
    second->value_54 = 0;
    second->value_57 = 0xFF;
    second->value_5C = depth - 2;
    func_0025F058(matrix, second->value_14);
    state->value_1C = third = func_00263120((void *)func_00267038, 0);
    guTranslateF(third->value_14, state->value_08.x, state->value_08.y, state->value_08.z);
    third->value_54 = p02_data_802206A0;
    value = func_0025F73C(state->value_34);
    state->value_20 = func_00269A64(0x22, 8, value, 8, value);
    state->value_20->flags_0A |= 0x4000;
    bzero(state->value_20->value_1C, 0x10);
    state->value_28.x = state->value_28.y = state->value_28.z = 0.0f;
}

s32 func_0026d918(u16 message, P02StateD918 *state)
{
    s32 result = 0;
    s32 duration;
    s32 intensity;
    s32 amount;
    s32 count;
    void *matrix;
    P02SlotD918 *first;

    switch (message) {
    case 0x101:
        if (state->value_04) {
            func_002623C4(state->value_20);
            func_002630CC(state->value_14);
            func_002630CC(state->value_18);
            func_002630CC(state->value_1C);
        }
        if (D_801D0770 != state->value_40)
            resource_free(state->value_40);
        func_00262B68();
        break;
    case 0x100:
        bzero(state, 0x44);
        state->value_08.x = p02_f32_80220F68[0];
        state->value_08.y = p02_f32_80220F6C[0];
        state->value_08.z = p02_f32_80220F70[0];
        state->value_38 = p02_word_80220F74[0];
        state->value_3C = p02_word_80220F78[0];
        state->value_34 = p02_word_80220F7C[0];
        state->value_00 = 0;
        state->value_40 = (void *)func_00200474();
        func_00262830(0x1000);
        break;
    /* Explicit idle cases preserve the retail decision tree. */
    case 0x1000:
    case 0x1001:
    case 0x1002:
        break;
    case 0x1003:
        duration = state->value_38;
        count = state->value_00 + 1;
        state->value_00 = count;
        if (count >= duration) {
            state->value_00 = duration;
            func_00262830(0x1001);
        }
        amount = -160 * state->value_00;
        amount /= duration;
        /* Keep the 255-product in two steps for the retail word registers. */
        count = state->value_00;
        intensity = count * 256;
        intensity -= count;
        intensity /= duration;
        state->value_24 = amount + 200;
        state->value_28.x = state->value_28.z = (float)(state->value_00 + 1) / 64.0f;
        state->value_28.y = state->value_24 / 120.0f;
        /* Joining before argument preparation sinks the integer division;
         * keep this real call in each arm for the pinned compiler. */
        func_0026CCB4(state->value_08.x, state->value_08.y, state->value_08.z, intensity);
        goto update_objects;
    case 0x1004:
        duration = state->value_38;
        count = state->value_00 - 1;
        state->value_00 = count;
        if (count <= 0) {
            state->value_00 = 0;
            func_00262830(0x1002);
        }
        count = state->value_00;
        intensity = count * 256;
        intensity -= count;
        intensity /= duration;
        state->value_28.x = state->value_28.z = (float)(state->value_00 + 1) / 64.0f;
        state->value_28.y = state->value_24 / 120.0f;
        func_0026CCB4(state->value_08.x, state->value_08.y, state->value_08.z, intensity);
update_objects:
        matrix = state->value_20->value_1C;
        func_0025F530(&p02_data_802206E8, &p02_data_802206F4, matrix);
        func_0025F080(&state->value_28, matrix, matrix);
        func_0025F150(matrix, &state->value_08);
        first = state->value_14;
        state->value_18->value_5C = state->value_00 + 2;
        first->value_56 = state->value_00;
        break;
    case 0x1005:
        if (*(u16 *)((u8 *)state - 0x1C) == 0x1001)
            result = 1;
        break;
    case 0x1006:
        if (*(u16 *)((u8 *)state - 0x1C) == 0x1002)
            result = 1;
        break;
    case 0x1007:
    case 0x1008:
        if (!state->value_04) {
            func_0026d770(state);
            state->value_04 = 1;
        }
        if (message == 0x1007)
            func_00262830(0x1003);
        else
            func_00262830(0x1004);
        break;
    }
    return result;
}

/* Keep the complete phase inline to preserve its pointer and vector lifetimes. */
static __inline__ void p02_message_1006(P02StateDCF0 *state)
{
    P02Vec3 target;
    void *pointer;
    P02RenderObject *object;
    s32 value;

    func_002623C4(state->value_30);
    pointer = battle_roster_lookup_actor(state->value_28);
    func_0026C7C4(pointer, &target);
    object = func_00269798(0x35);
    object->flags_0A |= 0x8000;
    func_0026C684(pointer, object->value_1C);
    pointer = object->value_1C;
    func_0025F150(pointer, &target);
    object = func_0026a45c(0x36);
    object->flags_0A |= 0x8000;
    func_0026C3F8(object->value_1C);
    pointer = object->value_1C;
    func_0025F150(pointer, &target);
    battle_call_callback_f4((s16)state->value_28, 10);
    value = 0xE0;
    switch (state->value_2C) {
    case 14: value = 0xE2; break;
    case 15: value = 0xE4; break;
    }
    func_0024E9BC((s32)D_800EB240, state->value_27, value);
    func_00262830(0x1007);
}

/* Use the payload address directly to retain KMC register allocation. */
#define state ((P02StateDCF0 *)payload)

s32 func_0026dcf0(u32 command, void *payload)
{
    u16 message = (u16)command;
    s32 result = 0;
    P02Vec3 position;
    void *matrix;
    s32 value;
    s32 i;
    float zero;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        bzero(state, 0x5C);
        state->value_30 = func_0026BF74(0x37);
        state->value_00.y = state->value_00.x =
            state->value_18.x = state->value_18.y = state->value_18.z = 0.0f;
        state->value_00.z = 1.0f;
        state->value_0C.x = state->value_0C.y = state->value_0C.z = 1.0f;
        func_00262830(0x1002);
        break;
    case 0x1002:
        func_00262830(0x1003);
        /* Fall through. */
    case 0x1003: {
        P02MotionDCF0 *motion = &state->value_38;
        if (func_0024BCE8(state->value_27))
            state->value_18.x = 75.0f;
        else
            state->value_18.x = -75.0f;
        zero = state->value_18.y = state->value_18.z = 0.0f;
        func_0026C834((u32)state->value_28, &position);
        state->value_00.x = position.x - state->value_18.x;
        state->value_00.y = position.y - state->value_18.y;
        state->value_00.z = position.z - state->value_18.z;
        motion->value_1C = func_0025EF78(&state->value_00);
        func_0025EE90(&state->value_00, 1.0f / motion->value_1C, &motion->value_0C);
        motion->value_18 = zero;
        motion->value_20 = 6.0f;
        motion->value_1C -= 30.0f;
        motion->value_00.x = state->value_18.x;
        motion->value_00.y = state->value_18.y;
        motion->value_00.z = state->value_18.z;
        matrix = state->value_30;
        matrix = ((P02RenderObject *)matrix)->value_1C;
        func_0026C230(state, matrix);
        func_0025F080(&state->value_0C, matrix, matrix);
        func_0025F150(matrix, &state->value_18);
        func_00262830(0x1004);
        break;
    }
    case 0x1004:
        if (state->value_30->value_10 >= 20) {
            func_0026241C(state->value_30, 0x15, 0x24);
            value = 0xDF;
            switch (state->value_2C) {
            case 14: value = 0xE1; break;
            case 15: value = 0xE3; break;
            }
            func_0024E9BC((s32)D_800EB290, state->value_27, value);
            func_00262830(0x1005);
        }
        matrix = state->value_30;
        matrix = ((P02RenderObject *)matrix)->value_1C;
        func_0026C230(state, matrix);
        func_0025F080(&state->value_0C, matrix, matrix);
        func_0025F150(matrix, &state->value_18);
        break;
    case 0x1005: {
        P02MotionDCF0 *motion;
        float *values;
        state->value_38.value_18 += state->value_38.value_20;
        motion = &state->value_38;
        values = (float *)&motion->value_00;
        if (motion->value_18 > motion->value_1C) {
            motion->value_18 = motion->value_1C;
            func_00262830(0x1006);
        }
        for (i = 0; i < 3; ++i)
            ((float *)&state->value_18)[i] = values[i + 3] * motion->value_18 + values[i];
        matrix = state->value_30;
        matrix = ((P02RenderObject *)matrix)->value_1C;
        func_0026C230(state, matrix);
        func_0025F080(&state->value_0C, matrix, matrix);
        func_0025F150(matrix, &state->value_18);
        if (motion->value_18 >= motion->value_1C / 2.0f)
            state->value_36 = 1;
        if (++state->value_34 >= 5) {
            void *created;
            state->value_34 = 0;
            p01_context_80220F68 = (u8 *)state->value_30->value_10;
            created = func_00262AB0((void *)func_0026e520);
            func_0025F058(state->value_30->value_1C, (u8 *)created + 0x24);
        }
        break;
    }
    case 0x1006:
        p02_message_1006(state);
        break;
    /* The explicit idle phase preserves the retail decision tree. */
    case 0x1007:
        break;
    case 0x1000:
        result = state->value_36;
        break;
    case 0x1001:
        if (*(u16 *)((u8 *)state - 0x1C) == 0x1007)
            result = 1;
        break;
    }
    return result;
}
#undef state

s32 func_0026e20c(u16 message, P02RootState *state)
{
    void *temporary;
    P02Parameters *parameters;
    s32 value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)((u8 *)state + 4) = p01_context_80220F68;
        *(u8 **)((u8 *)state + 8) = p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->value_04);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
    case 0x1002:
        /* Retain the real parameter-address lifetime across the direction query. */
        parameters = (P02Parameters *)&p01_context_80220F68;
        if (func_0024BCE8(state->value_04[0]))
            parameters->value_00 = 95.0f;
        else
            parameters->value_00 = -95.0f;
        parameters->value_04 = -1.0f;
        parameters->value_08 = 0;
        parameters->value_0C = 30;
        parameters->value_10 = 64;
        parameters->value_14 = 2;
        temporary = func_00262AB0((void *)func_0026d918);
        func_0026285C(temporary, 0x1007);
        state->value_18 = temporary;
        state->value_20 = func_0026F548(
            battle_actor_is_side_zero(battle_roster_lookup_actor(state->value_04[0])), 20);
        state->value_0C = state->value_10 = state->value_14 = 0;
        value = 0x2E;
        switch (state->value_00) {
        case 14: value = 0x2F; break;
        case 15: value = 0x30; break;
        }
        func_0024E9BC((s32)D_800EB240, state->value_04[0], value);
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
        p01_pointer_80220F6C = *(u8 **)((u8 *)state + 8);
        p01_pointer_80220F70 = (void *)func_0026e5c8;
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

s32 func_0026e520(u32 command, void *payload)
{
    E09State700B0 *state = payload;
    /* Retail narrows the command before comparing and forwarding it. */
    u16 message = command;
    s32 result = 0;

    if (message == 0x100) {
        state->value_44 = (u32)p01_context_80220F68;
        state->value_40 = func_0026C010(0x37);
        state->value_40->value_10 = state->value_44;
        state->value_40->value_0A |= 0x2000;
        state->value_4C = 0x20;
        state->value_4E = 0xC8;
        state->value_50 = 0xFF;
        state->value_52 = 0x3C;
        func_00262830(0x1000);
    } else {
        /* Forward the registered payload itself; this preserves its retail lifetime. */
        result = func_002700B0(message, payload);
    }
    return result;
}

void *func_0026e5c8(s16 value, u32 first, u32 second, s32 unusedOrdinal)
{
    P02CreatedE5C8 *created = func_00262AB0((void *)func_0026dcf0);

    created->value_48 = first;
    created->value_4C = second;
    created->value_50 = value;
    /* F578 supplies this fourth argument; this creator does not consume it. */
    (void)unusedOrdinal;
    return created;
}

void func_0026e620(s32 a)
{
    D_80220F68 = a;
    func_00262AB0(func_0026F12C);
}

/* The complete phase preserves the target-vector and real matrix lifetimes. */
static __inline__ void p02_message_1009(P02StateE64C *state)
{
    P02Vec3 target;
    void *pointer;
    void *matrix;
    P02RenderObject *object;
    s32 value;

    pointer = battle_roster_lookup_actor(state->value_1C);
    func_0026C7C4(pointer, &target);
    object = func_00269798(0x44);
    matrix = object->value_1C;
    object->flags_0A |= 0x8000;
    func_0025F058(D_80220EE0, matrix);
    func_0025F150(matrix, &target);
    object = func_00269798(0x42);
    matrix = object->value_1C;
    object->flags_0A |= 0x8000;
    func_0026C55C(pointer, matrix);
    func_0025F150(matrix, &target);
    object = func_0026a45c(0x43);
    object->flags_0A |= 0x8000;
    func_0025F058(matrix, object->value_1C);
    battle_call_callback_f4((s16)state->value_1C, 10);
    value = 0xE6;
    switch (state->value_20) {
    case 22: value = 0xE8; break;
    case 23: value = 0xEA; break;
    }
    func_0024E9BC((s32)D_800EB240, state->value_1B, value);
    func_002623C4(state->value_24);
    func_00262830(0x100A);
}

/* Use the payload address directly to retain KMC register allocation. */
#define state ((P02StateE64C *)payload)

s32 func_0026e64c(u32 command, void *payload)
{
    u16 message = (u16)command;
    s32 result = 0;
    P02Vec3 target;
    P02Vec3 position;
    void *pointer;
    void *matrix;
    s32 value;
    s32 i;
    float amount;

    switch (message) {
    case 0x101:
        resource_free(state->value_2C);
        func_00262B68();
        break;
    case 0x100:
        bzero(state, 0x30);
        state->value_2C = resource_alloc(0x60);
        state->value_24 = func_0026BF74(0x45);
        state->value_24->flags_0A |= 0x2000;
        state->value_0C.x = state->value_0C.y = state->value_0C.z = 0.0f;
        state->value_00.y = state->value_00.x = 0.0f;
        state->value_00.z = 1.0f;
        func_00262830(0x1002);
        break;

    case 0x1002:
    case 0x1003:
        if (func_0024BCE8(state->value_1B)) {
            state->value_0C.x = 95.0f;
            state->value_0C.z = -10.0f;
            state->value_00.x = -1.0f;
        } else {
            state->value_0C.x = -95.0f;
            state->value_0C.z = 10.0f;
            state->value_00.x = 1.0f;
        }
        state->value_00.y = state->value_00.z = 0.0f;
        state->value_0C.y = -40.0f;
        matrix = state->value_24;
        matrix = ((P02RenderObject *)matrix)->value_1C;
        func_0026C230(state, matrix);
        func_0025F150(matrix, &state->value_0C);
        value = 0xE5;
        switch (state->value_20) {
        case 22: value = 0xE7; break;
        case 23: value = 0xE9; break;
        }
        func_0024E9BC((s32)D_800EB290, state->value_1B, value);
        func_00262830(0x1004);
        break;
    case 0x1004:
        state->value_0C.y += 5.0f;
        if (30.0f <= state->value_0C.y) {
            state->value_0C.y = 30.0f;
            func_00262830(0x1005);
        }
        matrix = state->value_24;
        matrix = ((P02RenderObject *)matrix)->value_1C;
        func_0026C230(state, matrix);
        func_0025F150(matrix, &state->value_0C);
        break;
    case 0x1005:
        state->value_24->flags_0A &= ~0x2000;
        func_00262C94(state->value_24, 11, 0x1006);
        break;
    case 0x1006: {
        /* Separate phase views preserve the pinned compiler's saved registers. */
        P02MotionE64C *motion;
        void *actor;
        func_0026241C(state->value_24, 13, 25);
        actor = battle_roster_lookup_actor(state->value_1C);
        func_0026C7C4(actor, &target);
        target.y += (float)(battle_actor_get_pose_y_offset((struct SupplementBoundsRecord *)actor) / 2);
        motion = state->value_2C;
        motion->value_0C.x = target.x - state->value_0C.x;
        motion->value_0C.y = target.y - state->value_0C.y;
        motion->value_0C.z = target.z - state->value_0C.z;
        motion->value_1C = func_0025EF78(&motion->value_0C);
        func_0025EEF8(&p02_data_80220700, &motion->value_0C, &motion->value_24);
        func_0025EE90(&motion->value_24, -1.0f, &motion->value_24);
        func_0025EFC8(&motion->value_24);
        func_0025EE90(&motion->value_0C, 1.0f / motion->value_1C, &motion->value_0C);
        motion->value_00.x = state->value_0C.x;
        motion->value_00.y = state->value_0C.y;
        motion->value_00.z = state->value_0C.z;
        motion->value_18 = 0.0f;
        motion->value_20 = 8.0f;
        /* Keep the endpoint load in this array-index initialization order.
         * The pinned compiler then retains the retail FP allocation. */
        motion->value_30[0] = 0.0f;
        motion->value_30[1] = motion->value_1C / 3.0f;
        motion->value_30[2] = (motion->value_1C * 2.0f) / 3.0f;
        motion->value_30[3] = motion->value_1C;
        motion->value_40[0] = 0.0f;
        motion->value_40[1] = motion->value_1C / 4.0f;
        motion->value_40[2] = motion->value_1C / 4.0f;
        motion->value_40[3] = 0.0f;
        func_0026C9CC(4, motion->value_30, motion->value_40, motion->value_50);
        motion->value_1C -= 40.0f;
        matrix = state->value_24;
        matrix = ((P02RenderObject *)matrix)->value_1C;
        func_0026C230(state, matrix);
        func_0025F150(matrix, &state->value_0C);
        state->value_2A = 1;
        func_00262830(0x1007);
        break;
    }
    case 0x1007: {
        P02MotionE64C *motion;
        motion = state->value_2C;
        if (state->value_24->value_10 < 21)
            motion->value_20 = 10.0f;
        else
            motion->value_20 = 7.0f;
        motion->value_18 += motion->value_20;
        if (motion->value_1C <= motion->value_18) {
            motion->value_18 = motion->value_1C;
            func_00262830(0x1008);
        }
        amount = func_0026CBDC(motion->value_18, 4, motion->value_30,
                             motion->value_40, motion->value_50);
        for (i = 0; i < 3; ++i) {
            ((float *)&position)[i] = ((float *)&motion->value_0C)[i] * motion->value_18
                                   + ((float *)&motion->value_00)[i];
            ((float *)&position)[i] += amount * ((float *)&motion->value_24)[i];
        }
        for (i = 0; i < 3; ++i) {
            ((float *)&state->value_00)[i] = ((float *)&position)[i]
                                         - ((float *)&state->value_0C)[i];
            ((float *)&state->value_0C)[i] = ((float *)&position)[i];
        }
        matrix = state->value_24;
        matrix = ((P02RenderObject *)matrix)->value_1C;
        func_0026C230(state, matrix);
        func_0025F150(matrix, &state->value_0C);
        goto update_counter;
    }
    case 0x1008:
        if (state->value_24->value_10 < 15)
            func_00262830(0x1009);
update_counter:
        if (++state->value_28 >= 4) {
            state->value_28 = 0;
            p01_context_80220F68 = (u8 *)state->value_24->value_10;
            pointer = func_00262AB0((void *)func_0026F12C);
            func_0025F058(state->value_24->value_1C, (u8 *)pointer + 0x24);
        }
        break;
    case 0x1009:
        p02_message_1009(state);
        break;
    case 0x100A:
        break;
    /* Keep the query cases after the update phases for retail block layout. */
    case 0x1000:
        result = state->value_2A;
        break;
    case 0x1001:
        if (*(u16 *)((u8 *)state - 0x1C) == 0x100A)
            result = 1;
        break;
    }
    return result;
}
#undef state

void *func_0026edc0(s16 value, u32 first, u32 second, s32 unusedOrdinal)
{
    P02CreatedEDC0 *created = func_00262AB0((void *)func_0026e64c);

    created->value_3C = first;
    created->value_40 = second;
    created->value_44 = value;
    /* F578 supplies this fourth argument; this creator does not consume it. */
    (void)unusedOrdinal;
    return created;
}

s32 func_0026ee18(u16 message, P02RootState *state)
{
    void *temporary;
    P02Parameters *parameters;
    s32 value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)((u8 *)state + 4) = p01_context_80220F68;
        *(u8 **)((u8 *)state + 8) = p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->value_04);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
    case 0x1002:
        /* Retain the real parameter-address lifetime across the direction query. */
        parameters = (P02Parameters *)&p01_context_80220F68;
        if (func_0024BCE8(state->value_04[0]))
            parameters->value_00 = 95.0f;
        else
            parameters->value_00 = -95.0f;
        parameters->value_04 = -1.0f;
        parameters->value_08 = 0;
        parameters->value_0C = 50;
        parameters->value_10 = 80;
        parameters->value_14 = 3;
        temporary = func_00262AB0((void *)func_0026d918);
        func_0026285C(temporary, 0x1007);
        state->value_18 = temporary;
        state->value_20 = func_0026F548(
            battle_actor_is_side_zero(battle_roster_lookup_actor(state->value_04[0])), 20);
        state->value_0C = state->value_10 = state->value_14 = 0;
        value = 0x38;
        switch (state->value_00) {
        case 22: value = 0x39; break;
        case 23: value = 0x3A; break;
        }
        func_0024E9BC((s32)D_800EB240, state->value_04[0], value);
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
        p01_pointer_80220F6C = *(u8 **)((u8 *)state + 8);
        p01_pointer_80220F70 = (void *)func_0026edc0;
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

s32 func_0026F12C(u32 command, void *payload)
{
    E09State700B0 *state = payload;
    /* Retail narrows the command before comparing and forwarding it. */
    u16 message = command;
    s32 result = 0;

    if (message == 0x100) {
        state->value_44 = (u32)p01_context_80220F68;
        state->value_40 = func_0026C010(0x45);
        state->value_40->value_10 = state->value_44;
        state->value_40->value_0A |= 0x2000;
        state->value_4C = 0x10;
        state->value_4E = 0xFF;
        state->value_50 = 0xC8;
        state->value_52 = 0x40;
        func_00262830(0x1000);
    } else {
        /* Forward the registered payload itself; this preserves its retail lifetime. */
        result = func_002700B0(message, payload);
    }
    return result;
}
