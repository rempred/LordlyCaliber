#include "game/effect_adapters_e08.h"
#include "game/effect_callbacks_p02.h"
#include "game/effect_commands_e09.h"
#include "game/effect_dispatch_e07.h"
#include "game/effect_geometry_e05.h"
#include "game/effect_math_e04.h"
#include "game/effect_presentation_p04.h"
#include "game/effect_presentation_p06_internal.h"
#include "game/effect_task_700b0.h"

typedef struct P02State2702A0 {
    u8 unknown_00[0x1B];
    u8 value_1B;
    u8 unknown_1C[3];
    u8 value_1F;
    u32 value_20;
    u8 unknown_24[0x50];
    u8 *value_74;
} P02State2702A0;

typedef struct P02Pair270488 { s16 value_00, value_02; } P02Pair270488;

typedef struct P02Motion {
    P06Vec3 value_00, value_0C;
    float value_18, value_1C, value_20;
} P02Motion;

typedef struct P02State270488 {
    u8 unknown_00[0xC];
    P06Vec3 value_0C;
    u32 unknown_18;
    void *value_1C;
    u32 value_20;
    u8 unknown_24[0x28];
    P02Motion value_4C;
    s32 value_70;
    s16 *value_74;
} P02State270488;

typedef struct P02Render2705EC {
    u8 unknown_00[0xA];
    u16 flags_0A;
    u32 unknown_0C, value_10;
    u8 unknown_14[8];
    u8 value_1C[0x40];
} P02Render2705EC;

typedef struct P02State2705EC {
    P06Vec3 value_00, value_0C;
    u8 unknown_18[3], value_1B;
    u32 value_1C, unknown_20;
    s32 value_24;
    P02Render2705EC *value_28;
    s16 value_2C;
    u16 value_2E, value_30, value_32;
    P06Vec3 value_34, value_40;
    P02Motion value_4C;
    s32 value_70;
    s16 *value_74;
} P02State2705EC;

/* KMC needs scalar pointer stores in the two root initializers to retain load order. */
typedef struct P02RootState {
    s16 value_00;
    u16 unknown_02;
    u8 *value_04;
    void *value_08;
    s32 value_0C, value_10, value_14;
    void *value_18, *value_1C, *value_20;
} P02RootState;

typedef struct P02Parameters {
    s32 value_00;
    float value_04, value_08;
    s32 value_0C, value_10;
} P02Parameters;

typedef struct P02Created {
    u8 unknown_00[0x3C];
    u32 value_3C, value_40;
    s32 value_44, value_48;
} P02Created;

typedef struct P02Render27109C {
    u8 unknown_00[0xA];
    u16 flags_0A;
    s32 value_0C;
    u8 unknown_10[0xC];
    float value_1C[16];
} P02Render27109C;

typedef struct P02State27109C {
    u8 unknown_00[0x1B];
    u8 value_1B;
    u32 value_1C, unknown_20;
    s32 value_24;
} P02State27109C;

typedef struct P02Motion2711DC {
    P06Vec3 value_00, value_0C;
    float value_18, value_1C, value_20;
    P06Vec3 value_24;
    float value_30[4], value_40[4], value_50[4];
} P02Motion2711DC;

typedef struct P02Render2711DC {
    u8 unknown_00[0xA];
    u16 flags_0A;
    u32 unknown_0C, value_10;
    u8 unknown_14[8];
    float value_1C[16];
} P02Render2711DC;

typedef struct P02State2711DC {
    P06Vec3 value_00, value_0C;
    u8 unknown_18[3], value_1B;
    u32 value_1C;
    s32 value_20, value_24;
    P02Render2711DC *value_28, *value_2C;
    s16 value_30;
    u16 value_32;
    P02Motion2711DC *value_34;
} P02State2711DC;

extern volatile void *g_func_0025C8A4_saved_arg;
extern s32 D_80220F68;
/* Neutral address views, without a claim of distinct objects or extents. */
extern u8 p02_data_80220A10[];
extern u8 p02_data_80220A14[];
extern u8 p02_data_80220A16[];
extern u8 p02_data_80220A1C[];
extern u8 p02_data_80220A22[];
extern u8 p02_data_80220A28[];
extern u8 p02_data_80220A2E[];
extern u8 p02_data_80220A3A[];
extern u8 p02_data_80220A40[];
extern u8 p02_data_80220A46[];
extern u8 p02_data_80220A4C[];
extern s32 p02_word_80220A58[];
extern s32 p02_word_80220A70[];
extern P02Pair270488 p02_pair_802209E0[];
extern u8 *p01_context_80220F68;
extern u8 D_800EB290[];
extern u8 D_800EB240[];
extern u8 *p01_pointer_80220F6C;
extern void *p01_pointer_80220F70;
extern u8 p02_data_80220980[];
extern float D_80220EE0[16];
extern P06Vec3 p02_data_80220A90;

extern void func_0025FD90(s16, s16 *, s16 *);
extern void func_00023780(void *destination, u32 bytes);
extern void battle_call_callback_f4(s16, s32);
extern void *func_000016C4(void *);
extern void *func_00001330(u32);

/* Only this consumer needs the volatile pointer load after object stores.
 * Qualifying the actual pointer lvalue preserves that reload without adding
 * volatile reads to the initializer callbacks sharing this payload. */
#define E09_OBJECT_SLOT(state) (*(E09Object700B0 *volatile *)&(state)->value_40)

s32 func_002700B0(u32 commandWord, void *payload)
{
    E09State700B0 *state = payload;
    u16 command = commandWord;
    E09Object700B0 *object;
    E09Object700B0 *created;
    E09Vector700B0 *vector;
    s16 values[4];
    switch (command) {
    case 0x101:
        func_002623C4(E09_OBJECT_SLOT(state));
        func_00262B68();
        break;
    case 0x100:
        state->value_44 = (u32)g_func_0025C8A4_saved_arg;
        created = func_0026C010(0x54);
        E09_OBJECT_SLOT(state) = created;
        created->value_10 = state->value_44;
        E09_OBJECT_SLOT(state)->value_0A |= 0x2000;
        state->value_4C = 64;
        state->value_4E = 255;
        state->value_50 = 128;
        state->value_52 = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        state->value_4A = 12;
        state->value_48 = 0;
        state->value_54 = 255;
        state->value_56 = 255;
        state->value_58 = 255;
        state->value_5A = 255;
        state->value_5C = 0;
        func_00262830(0x1001);
        /* fall through */
    case 0x1001:
        object = E09_OBJECT_SLOT(state);
        func_0025FD90(state->value_48, &state->value_4A, values);
        object->value_60 = values[0];
        object->value_62 = values[1];
        object->value_64 = values[2];
        vector = &object->value_1C;
        if (state->value_5C == 0) {
            func_0025F058(state, vector);
            state->value_5C++;
        } else if (state->value_5C == 1) {
            E09_OBJECT_SLOT(state)->value_08 &= 0xFFFE;
            state->value_5C++;
        }
        vector->value_40 = values[3] / 255.0f;
        state->value_48++;
        if (state->value_48 > state->value_4A) func_00262830(0x101);
        break;
    }
    return 0;
}

#undef E09_OBJECT_SLOT

void func_00270274(s32 a)
{
    D_80220F68 = a;
    func_00262AB0(func_002700B0);
}

void func_002702A0(void *stateView)
{
    /* This helper uses the documented offset view of its caller's payload. */
    P02State2702A0 *state = stateView;
    s32 first, code;
    u32 i;

    first = func_0024BCE8(state->value_1B);
    if (first == func_0024BCE8(state->value_1F)) {
        state->value_74 = p02_data_80220A14;
        return;
    }
    code = func_0024C3EC(state->value_1F);
    /* Keep constant-address exits after both scans to preserve the retail
     * layout with the pinned compiler. */
    for (i = 0; i < 6; i++) {
        if (p02_word_80220A58[i] == code) {
            if (first) {
                if (!(state->value_20 & 1)) {
                    state->value_74 = p02_data_80220A10;
                    return;
                }
                goto select_A16;
            }
            if (!(state->value_20 & 1)) {
                state->value_74 = p02_data_80220A10 + 0x24;
                return;
            }
            goto select_A3A;
        }
    }
    for (i = 0; i < 6; i++) {
        if (p02_word_80220A70[i] == code) {
            if (first) {
                if (!(state->value_20 & 1)) {
                    state->value_74 = p02_data_80220A2E;
                    return;
                }
                goto select_A28;
            }
            if (!(state->value_20 & 1)) {
                state->value_74 = p02_data_80220A2E + 0x24;
                return;
            }
            goto select_A4C;
        }
    }
    if (first) {
        if (state->value_20 & 1) {
            state->value_74 = p02_data_80220A1C;
            return;
        }
        state->value_74 = p02_data_80220A22;
        return;
    }
    if (state->value_20 & 1) {
        state->value_74 = p02_data_80220A40;
        return;
    }
    goto select_A46;
select_A16:
    state->value_74 = p02_data_80220A16;
    return;
select_A3A:
    state->value_74 = p02_data_80220A3A;
    return;
select_A28:
    state->value_74 = p02_data_80220A28;
    return;
select_A4C:
    state->value_74 = p02_data_80220A4C;
    return;
select_A46:
    state->value_74 = p02_data_80220A46;
}

void func_00270488(void *stateView)
{
    /* This helper uses the documented offset view of its caller's payload. */
    P02State270488 *state = stateView;
    P06Vec3 position;
    P02Motion *motion;
    P06Vec3 *delta;
    s16 selected;

    state->value_4C.value_00.x = state->value_0C.x;
    state->value_4C.value_00.y = state->value_0C.y;
    state->value_4C.value_00.z = state->value_0C.z;
    selected = state->value_74[state->value_70];
    motion = &state->value_4C;
    if (selected != -1) {
        position.x = p02_pair_802209E0[selected].value_00;
        position.y = 0.0f;
        position.z = p02_pair_802209E0[selected].value_02;
    } else {
        func_0026C834((u32)state->value_1C, &position);
    }
    motion->value_0C.x = position.x - state->value_0C.x;
    motion->value_0C.y = position.y - state->value_0C.y;
    motion->value_0C.z = position.z - state->value_0C.z;
    delta = &motion->value_0C;
    motion->value_1C = func_0025EF78(delta);
    func_0025EE90(delta, 1.0f / motion->value_1C, delta);
    motion->value_18 = 0.0f;
    motion->value_20 = motion->value_1C * 0.07692308f;
    if (selected == -1)
        motion->value_1C -= 40.0f;
}

static __inline__ void p02_phase_1005(P02State2705EC *state)
{
    P06Vec3 target;
    P02Render2705EC *object;
    void *pointer;
    s32 value;

    func_002623C4(state->value_28);
    pointer = battle_roster_lookup_actor(state->value_1C);
    func_0026C7C4(pointer, &target);
    object = func_00269798(0x52);
    object->flags_0A |= 0x8000;
    func_0026C684(pointer, object->value_1C);
    pointer = object->value_1C;
    func_0025F150(pointer, &target);
    object = func_0026a45c(0x53);
    object->flags_0A |= 0x8000;
    func_0026C3F8(object->value_1C);
    pointer = object->value_1C;
    func_0025F150(pointer, &target);
    battle_call_callback_f4((s16)state->value_1C, 10);
    value = 0xEC;
    switch (state->value_24) {
    case 30: value = 0xEE; break;
    case 31: value = 0xF0; break;
    }
    func_0024E9BC((s32)D_800EB240, state->value_1B, value);
    func_00262830(0x1006);
}

/* Use the payload address directly to retain KMC register allocation. */
#define state ((P02State2705EC *)payload)

s32 func_002705EC(u32 command, void *payload)
{
    u16 message = (u16)command;
    s32 result = 0;
    s32 phase;
    s32 value;
    float zero;
    P06Vec3 position, difference;
    P06Vec3 *direction;
    P02Motion *motion;
    void *matrix;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        func_00023780(state, 0x78);
        state->value_28 = func_0026BF74(0x54);
        state->value_28->flags_0A |= 0x4000;
        state->value_28->value_10 = 13;
        func_00262830(0x1002);
        break;
    case 0x1002:
        if (func_0024BCE8(state->value_1B)) {
            state->value_0C.x = 266.0f;
            state->value_00.x = -1.0f;
        } else {
            state->value_0C.x = -266.0f;
            state->value_00.x = 1.0f;
        }
        state->value_0C.z = 0.0f;
        state->value_0C.y = 25.0f;
        zero = state->value_0C.z;
        state->value_70 = 0;
        state->value_00.z = zero;
        state->value_00.y = zero;
        func_002702A0(state);
        func_00270488(state);
        /* Reuse the loaded-object pointer for its interior address: this
         * preserves the retail allocation with the pinned compiler. */
        matrix = state->value_28;
        matrix = ((P02Render2705EC *)matrix)->value_1C;
        func_0026C230(state, matrix);
        func_0025F150(matrix, &state->value_0C);
        value = 0xEB;
        switch (state->value_24) {
        case 30: value = 0xED; break;
        case 31: value = 0xEF; break;
        }
        func_0024E9BC((s32)D_800EB290, state->value_1B, value);
        func_00262830(0x1003);
        break;
    case 0x1003:
        phase = 0;
        motion = &state->value_4C;
        if (motion->value_1C <= (motion->value_18 += motion->value_20)) {
            motion->value_18 = motion->value_1C;
            if (state->value_74[state->value_70] == -1) {
                phase = 2;
            } else {
                if (++state->value_70 >= 2)
                    state->value_2E = 1;
                phase = 1;
            }
        }
        direction = &motion->value_0C;
        func_0025EE90(direction, motion->value_18, &position);
        position.x += motion->value_00.x;
        position.y += motion->value_00.y;
        position.z += motion->value_00.z;
        state->value_00.x = position.x - state->value_0C.x;
        state->value_00.y = position.y - state->value_0C.y;
        state->value_00.z = position.z - state->value_0C.z;
        matrix = state->value_28;
        state->value_0C.x = position.x;
        state->value_0C.y = position.y;
        state->value_0C.z = position.z;
        matrix = ((P02Render2705EC *)matrix)->value_1C;
        func_0026C230(state, matrix);
        func_0025F150(matrix, &state->value_0C);
        if (++state->value_2C >= 4) {
            matrix = state->value_28;
            p01_context_80220F68 = (u8 *)((P02Render2705EC *)matrix)->value_10;
            matrix = ((P02Render2705EC *)matrix)->value_1C;
            func_0025F058(matrix, (u8 *)func_00262AB0((void *)func_002700B0) + 0x24);
            state->value_2C = 0;
        }
        if (phase == 1) {
            func_00270488(state);
            state->value_32 = 0;
            state->value_30 = 4;
            func_0025EE90(&state->value_00, 10.0f, &state->value_34);
            func_0025EE90(direction, 10.0f, &state->value_40);
            func_00262830(0x1004);
        } else if (phase == 2) {
            func_00262830(0x1005);
        }
        break;
    case 0x1004:
        if (++state->value_32 >= state->value_30) {
            state->value_32 = state->value_30;
            func_00262830(0x1003);
        }
        difference.x = state->value_40.x - state->value_34.x;
        difference.y = state->value_40.y - state->value_34.y;
        difference.z = state->value_40.z - state->value_34.z;
        func_0025EE90(&difference, (float)state->value_32 / state->value_30, &difference);
        state->value_00.x = state->value_34.x + difference.x;
        state->value_00.y = state->value_34.y + difference.y;
        state->value_00.z = state->value_34.z + difference.z;
        matrix = state->value_28;
        matrix = ((P02Render2705EC *)matrix)->value_1C;
        func_0026C230(state, matrix);
        func_0025F150(matrix, &state->value_0C);
        if (++state->value_2C >= 4) {
            matrix = state->value_28;
            p01_context_80220F68 = (u8 *)((P02Render2705EC *)matrix)->value_10;
            matrix = ((P02Render2705EC *)matrix)->value_1C;
            func_0025F058(matrix, (u8 *)func_00262AB0((void *)func_002700B0) + 0x24);
            state->value_2C = 0;
        }
        break;
    case 0x1005:
        p02_phase_1005(state);
        break;
    case 0x1006:
        /* This explicit no-op case preserves the retail dispatch shape. */
        break;
    case 0x1000:
        if (state->value_2E)
            result = 1;
        break;
    case 0x1001:
        if (*(u16 *)((u8 *)state - 0x1C) == 0x1006)
            result = 1;
        break;
    }
    return result;
}
#undef state

s32 func_00270BF4(u16 message, P02RootState *state)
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
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->value_04);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
    case 0x1002:
        /* Keep the real parameter address live across the direction query,
         * as in the related D354 controller's pinned-compiler source pair. */
        parameters = (P02Parameters *)&p01_context_80220F68;
        direction = func_0024BCE8(state->value_04[0]);
        p01_context_80220F68 = (u8 *)direction;
        if (direction)
            *(float *)&p01_pointer_80220F6C = 228.0f;
        else
            *(float *)&p01_pointer_80220F6C = -228.0f;
        parameters->value_08 = 50.0f;
        parameters->value_0C = 0;
        parameters->value_10 = 4;
        temporary = func_00262AB0((void *)func_0026FBF0);
        func_0026285C(temporary, 0x1007);
        state->value_18 = temporary;
        p01_context_80220F68 = (u8 *)battle_actor_is_side_zero(battle_roster_lookup_actor(state->value_04[0]));
        p01_pointer_80220F6C = (u8 *)20;
        state->value_20 = func_00262AB0((void *)func_0026F1E0);
        state->value_0C = state->value_10 = state->value_14 = 0;
        value = 0x42;
        switch (state->value_00) {
        case 30: value = 0x43; break;
        case 31: value = 0x44; break;
        }
        func_0024E9BC((s32)D_800EB240, state->value_04[0], value);
        func_00262830(0x1003);
        /* The original continues into this update during initialization. */
    case 0x1003:
        ++state->value_0C;
        if (func_0026285C(state->value_18, 0x1005))
            func_00262830(0x1004);
        break;
    case 0x1004: {
        u8 byte = state->value_04[0];
        ((u8 *)&p01_context_80220F68)[2] = byte;
        p01_pointer_80220F6C = state->value_08;
        p01_pointer_80220F70 = (void *)func_00270FF0;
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

void func_00270F10(u16 message, P02StateF7F0 *state)
{
    if (message == 0) {
        u32 i;
        void *value;
        P02EntryF7F0 *object;

        value = func_00261560(3);
        for (i = 0; i < state->value_50->value_04; ++i) {
            if (state->value_58[i]) {
                state->value_58[i]->value_00 = (s32 (*)(P02EntryF7F0 *))func_00264b1c;
                object = state->value_58[i];
                object->value_34 = value;
                object->value_30 = p02_data_80220980;
                object->value_38 = object->value_3A = 0;
                object->value_3C = object->value_3E = 15;
                object->value_40 = object->value_42 = 0;
                object->value_44 = object->value_46 = 15;
            }
        }
    } else {
        /* The complete physical state prefix is shared with F7F0. */
        func_0026F7F0(message, state);
    }
}

/* This creator consumes all four arguments supplied by F578. Its accepted
 * physical body includes both sides of the original 0x271000 file split. */
void *func_00270FF0(s16 value, u32 first, u32 second, s32 ordinal)
{
    P02Created *created = func_00262AB0((void *)func_002705EC);

    created->value_3C = first;
    created->value_40 = second;
    created->value_44 = ordinal;
    created->value_48 = value;
    func_0024BCE8((u8)first);
    return created;
}

void func_00271070(s32 a)
{
    D_80220F68 = a;
    func_00262AB0(func_00271D18);
}

void func_0027109C(void *stateView)
{
    /* This helper uses the documented offset view of its caller's payload. */
    P02State27109C *state = stateView;
    float matrix[16];
    P06Vec3 position;
    P02Render27109C *object;
    float *destination;
    s32 value;

    func_0026C834(state->value_1C, &position);
    battle_roster_lookup_actor(state->value_1C);
    func_0025F058(D_80220EE0, matrix);
    object = func_00269798(0x5A);
    destination = object->value_1C;
    object->value_0C = -1000;
    object->flags_0A |= 0x9000;
    func_0025F058(matrix, destination);
    func_0025F150(destination, &position);
    object = func_00269798(0x5B);
    destination = object->value_1C;
    object->flags_0A |= 0x8000;
    func_0025F058(matrix, destination);
    func_0025F150(destination, &position);
    object = func_0026abc8(0x5C);
    object->flags_0A |= 0x8000;
    object->value_1C[0] = position.x;
    object->value_1C[1] = position.y;
    object->value_1C[2] = position.z;
    battle_call_callback_f4((s16)state->value_1C, 10);
    value = 0xF9;
    switch (state->value_24) {
    case 37: value = 0xFC; break;
    case 38: value = 0xFF; break;
    }
    func_0024E9BC((s32)D_800EB240, state->value_1B, value);
}

/* Use the payload address directly to retain KMC register allocation. */
#define state ((P02State2711DC *)payload)

s32 func_002711DC(u32 command, void *payload)
{
    u16 message = (u16)command;
    s32 result = 0;
    P06Vec3 target, destination, position, lateral;
    void *matrix;
    s32 value;

    switch (message) {
    case 0x101:
        func_000016C4(state->value_34);
        func_00262B68();
        break;
    case 0x100:
        func_00023780(state, 0x38);
        state->value_34 = func_00001330(0x60);
        state->value_28 = func_0026BF74(0x5D);
        state->value_2C = func_0026abc8(0x59);
        func_0026241C(state->value_2C, 17, 0x38);
        func_00262830(0x1002);
        break;
    case 0x1002: {
        P02Motion2711DC *motion;
        P06Vec3 *delta;
        float zero;
        if (func_0024BCE8(state->value_1B)) {
            state->value_0C.x = 209.0f;
            state->value_00.x = -1.0f;
            target.x = 38.0f;
        } else {
            state->value_0C.x = -209.0f;
            state->value_00.x = 1.0f;
            target.x = -38.0f;
        }
        state->value_0C.z = 0.0f;
        state->value_0C.y = 40.0f;
        /* Keep this loaded value live through initialization; replacing later
         * uses with literals removes the retail saved-FP lifetime. */
        zero = state->value_0C.z;
        state->value_00.y = state->value_00.z = zero;
        target.y = 50.0f;
        target.z = zero;
        motion = state->value_34;
        motion->value_00.x = state->value_0C.x;
        motion->value_00.y = state->value_0C.y;
        motion->value_00.z = state->value_0C.z;
        motion->value_0C.x = target.x - state->value_0C.x;
        motion->value_0C.y = target.y - state->value_0C.y;
        motion->value_0C.z = target.z - state->value_0C.z;
        delta = &motion->value_0C;
        motion->value_1C = func_0025EF78(delta);
        func_0025EE90(delta, 1.0f / motion->value_1C, delta);
        motion->value_18 = zero;
        motion->value_20 = 20.0f;
        motion->value_30[0] = zero;
        motion->value_30[1] = motion->value_1C / 4.0f;
        motion->value_30[2] = motion->value_1C / 2.0f;
        motion->value_30[3] = motion->value_1C;
        motion->value_40[0] = zero;
        motion->value_40[1] = 19.0f;
        motion->value_40[2] = 45.600002f; /* Retail bits: 0x42366667. */
        motion->value_40[3] = 30.4f;
        func_0026C9CC(4, motion->value_30, motion->value_40, motion->value_50);
        matrix = state->value_28;
        matrix = ((P02Render2711DC *)matrix)->value_1C;
        func_0026C230(state, matrix);
        func_0025F150(matrix, &state->value_0C);
        {
            P02Render2711DC *other = state->value_2C;
            if (other) {
                other->value_1C[0] = state->value_0C.x;
                other->value_1C[1] = state->value_0C.y;
                other->value_1C[2] = state->value_0C.z;
            }
        }
        value = 0xF8;
        switch (state->value_24) {
        case 37: value = 0xFB; break;
        case 38: value = 0xFE; break;
        }
        func_0024E9BC((s32)D_800EB290, state->value_1B, value);
        func_00262830(0x1003);
        break;
    }
    case 0x1003: {
        P02Motion2711DC *motion = state->value_34;
        float amount;
        P02Render2711DC *render;
        motion->value_18 += motion->value_20;
        if (motion->value_1C <= motion->value_18) {
            motion->value_18 = motion->value_1C;
            func_00262830(0x1004);
        }
        if (12.0f <= motion->value_20)
            motion->value_20 -= 2.0f;
        amount = func_0026CBDC(motion->value_18, 4, motion->value_30,
                             motion->value_40, motion->value_50);
        func_0025EE90(&motion->value_0C, motion->value_18, &target);
        target.x += motion->value_00.x;
        target.y += motion->value_00.y + amount;
        target.z += motion->value_00.z;
        state->value_0C.x = target.x;
        state->value_0C.y = target.y;
        state->value_0C.z = target.z;
        render = state->value_28;
        func_0026C230(state, render->value_1C);
        func_0025F150(render->value_1C, &state->value_0C);
        {
            P02Render2711DC *other = state->value_2C;
            if (other) {
                other->value_1C[0] = state->value_0C.x;
                other->value_1C[1] = state->value_0C.y;
                other->value_1C[2] = state->value_0C.z;
            }
        }
        break;
    }
    case 0x1004: {
        P02Motion2711DC *motion = state->value_34;
        P06Vec3 *delta, *normal;
        func_0026C834(state->value_1C, &destination);
        motion->value_00.x = state->value_0C.x;
        motion->value_00.y = state->value_0C.y;
        motion->value_00.z = state->value_0C.z;
        motion->value_0C.x = destination.x - state->value_0C.x;
        motion->value_0C.y = destination.y - state->value_0C.y;
        motion->value_0C.z = destination.z - state->value_0C.z;
        delta = &motion->value_0C;
        normal = &motion->value_24;
        func_0025EEF8(&p02_data_80220A90, delta, normal);
        func_0025EFC8(normal);
        motion->value_1C = func_0025EF78(delta);
        func_0025EE90(delta, 1.0f / motion->value_1C, delta);
        motion->value_1C -= 30.0f;
        motion->value_18 = 0.0f;
        motion->value_20 = (motion->value_1C * 4.0f) / 180.0f;
        motion->value_30[0] = 0.0f;
        motion->value_30[3] = motion->value_1C;
        /* Independent literal stores avoid a floating zero temporary with
         * the pinned compiler, unlike a chained floating assignment. */
        motion->value_40[0] = 0.0f;
        motion->value_40[3] = 0.0f;
        if (state->value_20 & 1) {
            motion->value_30[1] = motion->value_1C / 4.0f;
            motion->value_30[2] = motion->value_1C / 2.0f;
            motion->value_40[1] = -20.0f;
            motion->value_40[2] = 10.0f;
        } else {
            motion->value_30[1] = motion->value_1C / 3.0f;
            motion->value_30[2] = (motion->value_1C * 2.0f) / 3.0f;
            motion->value_40[1] = 15.0f;
            motion->value_40[2] = -15.0f;
        }
        func_0026C9CC(4, motion->value_30, motion->value_40, motion->value_50);
        func_00262830(0x1005);
        /* The setup continues into its first update in the original body. */
    }
    case 0x1005: {
        P02Motion2711DC *motion = state->value_34;
        float amount;
        P02Render2711DC *render;
        motion->value_18 += motion->value_20;
        if (motion->value_1C <= motion->value_18) {
            motion->value_18 = motion->value_1C;
            func_00262830(0x1006);
        }
        amount = func_0026CBDC(motion->value_18, 4, motion->value_30,
                             motion->value_40, motion->value_50);
        func_0025EE90(&motion->value_0C, motion->value_18, &position);
        func_0025EE90(&motion->value_24, amount, &lateral);
        position.x += motion->value_00.x + lateral.x;
        position.y += motion->value_00.y + lateral.y;
        position.z += motion->value_00.z + lateral.z;
        state->value_0C.x = position.x;
        state->value_0C.y = position.y;
        state->value_0C.z = position.z;
        render = state->value_28;
        func_0026C230(state, render->value_1C);
        func_0025F150(render->value_1C, &state->value_0C);
        {
            P02Render2711DC *other = state->value_2C;
            if (other) {
                other->value_1C[0] = state->value_0C.x;
                other->value_1C[1] = state->value_0C.y;
                other->value_1C[2] = state->value_0C.z;
            }
        }
        if (++state->value_30 >= 6) {
            state->value_30 = 0;
            p01_context_80220F68 = (u8 *)state->value_28->value_10;
            matrix = func_00262AB0((void *)func_00271D18);
            func_0025F058(state->value_28->value_1C, (u8 *)matrix + 0x24);
        }
        if (motion->value_1C / 2.0f <= motion->value_18)
            state->value_32 = 1;
        break;
    }
    case 0x1006:
        func_002623C4(state->value_28);
        if (state->value_2C)
            func_002623C4(state->value_2C);
        func_0027109C((P02State27109C *)state);
        func_00262830(0x1007);
        break;
    case 0x1000:
        if (state->value_32)
            result = 1;
        break;
    case 0x1001:
        if (*(u16 *)((u8 *)state - 0x1C) == 0x1007)
            result = 1;
        break;
    case 0x1007:
        break;
    }
    return result;
}
#undef state

s32 func_00271A10(u16 message, P02RootState *state)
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
        /* Keep these word copies sequential; direct field assignments let
         * the pinned compiler hoist the second global load. */
        *(u8 **)((u8 *)state + 4) = p01_context_80220F68;
        *(u8 **)((u8 *)state + 8) = p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->value_04);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1001:
    case 0x1002:
        /* Keep the real parameter address live across the direction query,
         * as in the related D354 controller's pinned-compiler source pair. */
        parameters = (P02Parameters *)&p01_context_80220F68;
        direction = func_0024BCE8(state->value_04[0]);
        p01_context_80220F68 = (u8 *)direction;
        if (direction)
            *(float *)&p01_pointer_80220F6C = 228.0f;
        else
            *(float *)&p01_pointer_80220F6C = -228.0f;
        parameters->value_08 = 50.0f;
        parameters->value_0C = 0;
        parameters->value_10 = 5;
        temporary = func_00262AB0((void *)func_0026FBF0);
        func_0026285C(temporary, 0x1007);
        state->value_18 = temporary;
        state->value_20 = func_0026F548(
            battle_actor_is_side_zero(battle_roster_lookup_actor(state->value_04[0])), 20);
        state->value_0C = state->value_10 = state->value_14 = 0;
        value = 0xF7;
        switch (state->value_00) {
        case 37: value = 0xFA; break;
        case 38: value = 0xFD; break;
        }
        func_0024E9BC((s32)D_800EB240, state->value_04[0], value);
        func_00262830(0x1003);
        break;
    case 0x1003:
        ++state->value_0C;
        if (func_0026285C(state->value_18, 0x1005))
            func_00262830(0x1004);
        break;
    case 0x1004: {
        u8 byte = state->value_04[0];
        ((u8 *)&p01_context_80220F68)[2] = byte;
        p01_pointer_80220F6C = state->value_08;
        p01_pointer_80220F70 = (void *)func_00271DBC;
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

s32 func_00271D18(u32 command, void *payload)
{
    E09State700B0 *state = payload;
    /* Retail narrows the command before comparing and forwarding it. */
    u16 message = command;
    s32 result = 0;

    if (message == 0x100) {
        state->value_44 = (u32)p01_context_80220F68;
        state->value_40 = func_0026C010(0x5D);
        state->value_40->value_10 = state->value_44;
        state->value_40->value_0A |= 0x2000;
        state->value_4C = 0x40;
        state->value_4E = 0x80;
        state->value_50 = 0xFF;
        state->value_52 = 0;
        func_00262830(0x1000);
    } else {
        /* Forward the registered payload itself; this preserves its retail lifetime. */
        result = func_002700B0(message, payload);
    }
    return result;
}

void *func_00271DBC(s16 value, u32 first, u32 second, s32 ordinal)
{
    P02Created *created = func_00262AB0((void *)func_002711DC);

    created->value_3C = first;
    created->value_40 = second;
    created->value_44 = ordinal;
    created->value_48 = value;
    return created;
}
