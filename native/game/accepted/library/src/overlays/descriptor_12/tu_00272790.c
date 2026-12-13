#include "game/effect_adapters_e08.h"
#include "game/effect_callbacks_p02.h"
#include "game/effect_commands_e09.h"
#include "game/effect_dispatch_e07.h"
#include "game/effect_geometry_e05.h"
#include "game/effect_handlers_p07.h"
#include "game/effect_math_e04.h"
#include "game/effect_presentation_p04.h"
#include "game/effect_presentation_p06_internal.h"

typedef struct E09State72790 {
    /* Retain the initial store before loading the second word parameter. */
    volatile u32 value_00;
    u32 value_04;
    void *value_08[6];
} E09State72790;

typedef struct EffectTaskContext {
    u8 unknown_00[0x14];
    void *value_14;
} EffectTaskContext;

typedef struct P07Render {
    u8 unknown_00[0xA];
    u16 flags_0A;
    s32 value_0C;
    u8 unknown_10[0xC];
    float value_1C[16];
} P07Render;

typedef struct P07State728C0 {
    u32 value_00, value_04;
    P07Render *value_08[3];
    P07Render *value_14, *value_18, *value_1C;
} P07State728C0;

typedef struct P07State72DFC {
    u32 value_00, value_04;
    P07Render *value_08[3];
    P07Render *value_14, *value_18, *value_1C;
} P07State72DFC;

typedef struct P07State72A2C {
    u32 value_00, value_04;
    P07Render *value_08, *value_0C, *value_10;
} P07State72A2C;

typedef struct P07Entry72B8C {
    void *value_00;
    u8 unknown_04[0x2C];
    /* Preserve the observed reload after each update; the original qualifier is unknown. */
    volatile u16 value_30, value_32;
    u16 value_34, value_36, value_38;
} P07Entry72B8C;

typedef struct P07State72B8C {
    u8 unknown_00[0x58];
    P07Entry72B8C **value_58;
} P07State72B8C;

typedef struct P07State72CB8 {
    u32 value_00, value_04;
    P07Render *value_08, *value_0C, *value_10, *value_14;
} P07State72CB8;

typedef struct P07State72F50 {
    u32 value_00, value_04;
    P07Render *value_08, *value_0C, *value_10, *value_14, *value_18;
} P07State72F50;

typedef struct P07Render73180 {
    u8 unknown_00[0xA];
    u16 flags_0A;
    u32 value_0C, value_10;
    u8 unknown_14[8];
    float value_1C[16];
} P07Render73180;

typedef struct P07Pair73180 { s32 value_00, value_04; } P07Pair73180;

typedef struct P07Initial73180 {
    u32 value_00, value_04;
    P06Vec3 value_08;
    P07Pair73180 *value_14;
    s32 value_18;
} P07Initial73180;

typedef struct P07State73180 {
    P07Initial73180 value_00;
    P07Render73180 *value_1C, *value_20;
    s32 value_24;
    float value_28, value_2C, value_30;
    P06Vec3 value_34, value_40;
} P07State73180;

typedef struct P07Row7351C {
    s16 value_00, value_02;
    float value_04, value_08, value_0C;
} P07Row7351C;

typedef struct P07State7351C {
    u8 *value_00, *value_04;
    u32 value_08, value_0C, value_10, value_14, value_18, value_1C;
    u32 value_20, value_24;
} P07State7351C;

typedef union P07Word { u32 word; u8 byte[4]; s16 halfword[2]; } P07Word;

/* The callbacks have distinct public tags and share the same message layout. */
#define P07_MESSAGE_FIELDS \
    u32 value_00, value_04, value_08; \
    void *value_0C; \
    u32 value_10, value_14, value_18, value_1C; \
    P07Word value_20, value_24

typedef struct P07State7370C { P07_MESSAGE_FIELDS; } P07State7370C;
typedef struct P07State73800 { P07_MESSAGE_FIELDS; } P07State73800;
typedef struct P07State738F0 { P07_MESSAGE_FIELDS; } P07State738F0;
typedef struct P07State739E0 { P07_MESSAGE_FIELDS; } P07State739E0;
typedef struct P07State73AD8 { P07_MESSAGE_FIELDS; } P07State73AD8;
typedef struct P07State73BD0 { P07_MESSAGE_FIELDS; } P07State73BD0;
typedef struct P07State73CC0 { P07_MESSAGE_FIELDS; } P07State73CC0;

#undef P07_MESSAGE_FIELDS

typedef struct P06State73DB0 {
    u8 *value_00, *value_04, *value_08;
} P06State73DB0;

typedef struct P07State73EDC {
    s32 *value_00;
    u32 value_04;
    P07Render *value_08, *value_0C, *value_10;
} P07State73EDC;

extern EffectTaskContext *e09_task_80220FE8;
extern volatile u32 g_func_0025CB60_pointer;
extern s16 *volatile e09_pointer_80220F68;
/* Numeric view of the three original words at ROM 0x275650. */
extern s32 p07_data_80220AA0[];
extern s32 p07_data_80220AAC[];
/* Numeric view of the three original words at ROM 0x275664. */
extern s32 p07_data_80220AB4[];
extern P07Initial73180 p07_initial_80220F68;
extern EffectTaskContext *p07_context_80220FE8;
/* Array-style numeric views preserve aliasing with the state during payload
 * setup. Scalar globals let GCC 2.7.2 move the index reads before these stores.
 * These views do not establish array extents or original declaration shapes. */
extern u8 *p07_pointer_80220F68[];
extern u8 *p07_pointer_80220F6C[];
extern u32 p07_word_80220F70[];
extern float p07_float_80220F70[];
extern float p07_float_80220F74[];
extern float p07_float_80220F78[];
extern u32 p07_word_80220F7C[];
extern u32 p07_word_80220F80[];
extern P07Row7351C p07_data_80220AC0[];
extern s32 p07_data_80220AF0[];
extern u8 p07_data_800EB290[];
extern u8 p07_data_800EB240[];
extern u32 p07_word_80220F68[];
extern u32 p07_word_80220F6C[];
extern s32 p07_data_80220AF8[];
extern s32 p07_data_80220B00[];
extern s32 p07_data_80220B08[];
extern u8 p07_data_80220B10[];
extern s32 p07_data_80220B1C[];
extern u8 p07_data_80220B24[];
extern s32 p07_data_80220B30[];
extern s32 p07_data_80220B38[];
extern u8 *p06_pointer_80220F68;
extern u8 *p06_pointer_80220F6C;
extern u8 *p06_pointer_80220F70;
extern u8 p06_byte_80220F68;
extern u8 p06_byte_80220F69;
extern u16 p06_half_80220F6A;
extern u8 D_800EB290[];
extern u8 D_800EB240[];

extern void bzero(void *memory, s32 bytes);
extern s32 func_002623E0(void *);
extern void battle_call_callback_f4(s16, s32);

s32 func_00272790(u16 command, E09State72790 *state)
{
    u32 i;
    s32 count;
    switch (command) {
    case 0x101:
        func_0026285C(e09_task_80220FE8->value_14, 0x1004);
        func_00262B68();
        break;
    case 0x100:
        bzero(state, 32);
        state->value_00 = g_func_0025CB60_pointer;
        state->value_04 = (u32)e09_pointer_80220F68;
        func_00262830(0x1000);
        break;
    case 0x100A:
        for (i = 0; i < 6; i++) {
            if (state->value_08[i] && func_002623E0(state->value_08[i])) {
                func_002623C4(state->value_08[i]);
                state->value_08[i] = 0;
            }
        }
        i = 0;
        count = 0;
        for (; i < 6; i++) count += state->value_08[i] != 0;
        if (count == 0) func_00262830(0x101);
        break;
    }
    return 0;
}

/* Keeping these complete calls inline preserves retail argument setup with
 * the pinned compiler. The following position copy stays in the caller so
 * its stack address does not gain a separate call-crossing lifetime. */
static __inline__ void *p07_matrix_55C(void *actor, P07Render *object)
{
    void *destination = object->value_1C;
    func_0026C55C(actor, destination);
    return destination;
}

static __inline__ void *p07_matrix_684(void *actor, P07Render *object)
{
    void *destination = object->value_1C;
    func_0026C684(actor, destination);
    return destination;
}

s32 func_002728C0(u16 message, P07State728C0 *state)
{
    s32 result = 0;
    P06Vec3 position;
    u32 i;
    void *actor;
    P07Render *object;
    void *destination;

    if (message == 0x1000) {
        actor = battle_roster_lookup_actor(state->value_04);
        i = 0;
        func_0026C7C4(actor, &position);
        do {
            state->value_08[i] = object = func_0026abc8(p07_data_80220AA0[i]);
            object->value_1C[0] = position.x;
            object->value_1C[1] = position.y;
            object->value_1C[2] = position.z;
        } while (++i < 3);
        state->value_14 = func_00269798(0x183);
        state->value_14->flags_0A |= 0x1000;
        state->value_14->value_0C = -1000;
        destination = state->value_14->value_1C;
        func_0026C684(actor, destination);
        func_0025F150(destination, &position);
        state->value_18 = func_00269798(0x184);
        destination = p07_matrix_684(actor, state->value_18);
        func_0025F150(destination, &position);
        state->value_1C = func_00269798(0x185);
        destination = p07_matrix_55C(actor, state->value_1C);
        func_0025F150(destination, &position);
        func_00262830(0x100A);
    } else {
        result = func_00272790(message, (struct E09State72790 *)state);
    }
    return result;
}

/* This complete phase retains the position address across its two calls. */
static __inline__ void p07_phase_1001(P07State72A2C *state, void *actor, P06Vec3 *position)
{
    void *destination;
    state->value_0C = func_00269798(0x19C);
    state->value_0C->flags_0A |= 0x1000;
    state->value_0C->value_0C = -1000;
    destination = state->value_0C->value_1C;
    func_0026C684(actor, destination);
    func_0025F150(destination, position);
    func_00262830(0x100A);
}

s32 func_00272A2C(u16 message, P07State72A2C *state)
{
    s32 result = 0;
    switch (message) {
    case 0x1000: {
        P06Vec3 position;
        void *actor;
        void *destination;
        P07Render *object;
        actor = battle_roster_lookup_actor(state->value_04);
        func_0026C7C4(actor, &position);
        state->value_08 = func_00269798(0x19A);
        destination = p07_matrix_55C(actor, state->value_08);
        func_0025F150(destination, &position);
        state->value_10 = object = func_0026abc8(0x19B);
        object->value_1C[0] = position.x;
        object->value_1C[1] = position.y;
        object->value_1C[2] = position.z;
        func_00262C64(10, 0x1001);
        break;
    }
    case 0x1001: {
        P06Vec3 position;
        void *actor = battle_roster_lookup_actor(state->value_04);
        func_0026C7C4(actor, &position);
        p07_phase_1001(state, actor, &position);
        break;
    }
    default:
        result = func_00272790(message, (struct E09State72790 *)state);
        break;
    }
    return result;
}

void func_00272B8C(u16 message, P07State72B8C *state)
{
    u32 i;
    /* Reuse the consumed dispatch word for the per-entry address below.
     * This keeps GCC 2.7.2's pointer in A0; a separate pointer local takes V1.
     * Only the low halfword participates in dispatch. */
    u32 value = message;
    switch ((u16)value) {
    case 0: {
        P07Entry72B8C *entry;
        u16 first, second;
        for (i = 0; i < 2; i++) {
            state->value_58[p07_data_80220AAC[i]]->value_00 = (void *)func_00263F40;
            entry = state->value_58[p07_data_80220AAC[i]];
            entry->value_30 = 0;
            first = entry->value_30;
            entry->value_32 = 0;
            second = entry->value_32;
            entry->value_38 = 0;
            entry->value_34 = first + 31;
            entry->value_36 = second + 31;
        }
        break;
    }
    case 2: {
        u16 first, second;
        for (i = 0; i < 2; i++) {
            value = (u32)state->value_58[p07_data_80220AAC[i]];
            first = ((P07Entry72B8C *)value)->value_30;
            second = ((P07Entry72B8C *)value)->value_32;
            first += 2;
            ((P07Entry72B8C *)value)->value_30 = first;
            first = ((P07Entry72B8C *)value)->value_30;
            second += 4;
            ((P07Entry72B8C *)value)->value_32 = second;
            second = ((P07Entry72B8C *)value)->value_32;
            first &= 31;
            ((P07Entry72B8C *)value)->value_30 = first;
            first = ((P07Entry72B8C *)value)->value_30;
            second &= 31;
            ((P07Entry72B8C *)value)->value_32 = second;
            ((P07Entry72B8C *)value)->value_34 = first + 31;
            ((P07Entry72B8C *)value)->value_36 = ((P07Entry72B8C *)value)->value_32 + 31;
        }
        break;
    }
    case 1:
        break;
    }
}

s32 func_00272CB8(u16 message, P07State72CB8 *state)
{
    s32 result = 0;
    P06Vec3 position;
    void *actor;
    void *destination;
    P07Render *object;
    if (message == 0x1000) {
        actor = battle_roster_lookup_actor(state->value_04);
        func_0026C7C4(actor, &position);
        state->value_08 = func_00269798(0x18A);
        destination = p07_matrix_55C(actor, state->value_08);
        func_0025F150(destination, &position);
        state->value_0C = func_00269798(0x18C);
        state->value_0C->flags_0A |= 0x1000;
        state->value_0C->value_0C = -1000;
        destination = state->value_0C->value_1C;
        func_0026C684(actor, destination);
        func_0025F150(destination, &position);
        state->value_10 = func_00269834(0x18D, (void *)func_00272B8C);
        destination = p07_matrix_684(actor, state->value_10);
        func_0025F150(destination, &position);
        state->value_14 = object = func_0026abc8(0x18B);
        object->value_1C[0] = position.x;
        object->value_1C[1] = position.y;
        object->value_1C[2] = position.z;
        func_00262830(0x100A);
    } else {
        result = func_00272790(message, (struct E09State72790 *)state);
    }
    return result;
}

s32 func_00272DFC(u16 message, P07State72DFC *state)
{
    s32 result = 0;
    P06Vec3 position;
    u32 i;
    void *actor;
    P07Render *object;
    void *destination;
    if (message == 0x1000) {
        actor = battle_roster_lookup_actor(state->value_04);
        i = 0;
        func_0026C7C4(actor, &position);
        do {
            state->value_08[i] = func_00269798(p07_data_80220AB4[i]);
            destination = p07_matrix_55C(actor, state->value_08[i]);
            func_0025F150(destination, &position);
        } while (++i < 3);
        state->value_14 = object = func_0026abc8(0x17A);
        object->value_1C[0] = position.x;
        object->value_1C[1] = position.y;
        object->value_1C[2] = position.z;
        state->value_18 = object = func_0026abc8(0x17B);
        object->value_1C[0] = position.x;
        object->value_1C[1] = position.y;
        object->value_1C[2] = position.z;
        state->value_1C = func_0026a45c(0x17C);
        destination = p07_matrix_55C(actor, state->value_1C);
        func_0025F150(destination, &position);
        func_00262830(0x100A);
    } else {
        result = func_00272790(message, (struct E09State72790 *)state);
    }
    return result;
}

/* These allocation phases begin after the position query, retaining that
 * address across the matrix and position calls with the pinned compiler. */
static __inline__ void p07_phase_1002(P07State72F50 *state, void *actor, P06Vec3 *position)
{
    void *destination;
    state->value_10 = func_00269798(0x1A2);
    state->value_10->flags_0A |= 0x1000;
    state->value_10->value_0C = -10000;
    destination = state->value_10->value_1C;
    func_0026C55C(actor, destination);
    func_0025F150(destination, position);
    func_00262C64(2, 0x1003);
}

static __inline__ void p07_phase_1004(P07State72F50 *state, void *actor, P06Vec3 *position)
{
    void *destination;
    state->value_18 = func_00269798(0x1A3);
    destination = p07_matrix_55C(actor, state->value_18);
    func_0025F150(destination, position);
    func_00262830(0x100A);
}

s32 func_00272F50(u16 message, P07State72F50 *state)
{
    s32 result = 0;
    switch (message) {
    case 0x1000: {
        P06Vec3 position;
        void *actor = battle_roster_lookup_actor(state->value_04);
        void *destination;
        func_0026C7C4(actor, &position);
        state->value_08 = func_00269798(0x19F);
        destination = p07_matrix_55C(actor, state->value_08);
        func_0025F150(destination, &position);
        func_00262830(0x1001);
        break;
    }
    case 0x1001: {
        P06Vec3 position;
        P07Render *object;
        func_0026C7C4(battle_roster_lookup_actor(state->value_04), &position);
        state->value_0C = object = func_0026abc8(0x1A0);
        object->value_1C[0] = position.x;
        object->value_1C[1] = position.y;
        object->value_1C[2] = position.z;
        func_00262C64(2, 0x1002);
        break;
    }
    case 0x1002: {
        P06Vec3 position;
        void *actor = battle_roster_lookup_actor(state->value_04);
        func_0026C7C4(actor, &position);
        p07_phase_1002(state, actor, &position);
        break;
    }
    case 0x1003: {
        P06Vec3 position;
        P07Render *object;
        func_0026C7C4(battle_roster_lookup_actor(state->value_04), &position);
        state->value_14 = object = func_0026abc8(0x1A1);
        object->value_1C[0] = position.x;
        object->value_1C[1] = position.y;
        object->value_1C[2] = position.z;
        func_00262C64(14, 0x1004);
        break;
    }
    case 0x1004: {
        P06Vec3 position;
        void *actor = battle_roster_lookup_actor(state->value_04);
        func_0026C7C4(actor, &position);
        p07_phase_1004(state, actor, &position);
        break;
    }
    default:
        result = func_00272790(message, (struct E09State72790 *)state);
        break;
    }
    return result;
}

s32 func_00273180(u16 message, P07State73180 *state)
{
    switch (message) {
    case 0x101:
        func_0026285C(p07_context_80220FE8->value_14, 0x1004);
        func_00262B68();
        break;
    case 0x100:
        state->value_00 = p07_initial_80220F68;
        state->value_24 = 0;
        func_00262830(0x1000);
        break;
    case 0x1000: {
        P06Vec3 first, second;
        P06Vec3 *direction;
        float value;
        func_0026C834(state->value_00.value_00, &first);
        func_0026C834(state->value_00.value_04, &second);
        state->value_34.x = second.x - first.x;
        state->value_34.y = second.y - first.y;
        state->value_34.z = second.z - first.z;
        direction = &state->value_34;
        value = func_0025EF78(direction);
        state->value_28 = value;
        func_0025EE90(direction, 1.0f / value, direction);
        state->value_40.x = first.x + state->value_00.value_08.x;
        state->value_40.y = first.y + state->value_00.value_08.y;
        state->value_40.z = first.z + state->value_00.value_08.z;
        state->value_2C = 0.0f;
        state->value_30 = 24.0f;
        state->value_1C = func_00269798(state->value_00.value_14->value_00);
        func_0026241C(state->value_1C, 5, 11);
        state->value_20 = func_00269798(0x101);
        func_0026241C(state->value_20, 5, 11);
        func_00262830(0x1001);
        /* fall through */
    }
    case 0x1001: {
        P06Vec3 position;
        P06Vec3 *direction;
        void *destination;
        P07Render73180 *object;
        state->value_2C += state->value_30;
        if (state->value_2C >= state->value_28) {
            state->value_2C = state->value_28;
            func_00262830(0x1002);
        } else if (state->value_2C >= state->value_28 - state->value_30) {
            func_0026285C(p07_context_80220FE8->value_14, 0x1003);
        }
        direction = &state->value_34;
        func_0025EE90(direction, state->value_2C, &position);
        position.x += state->value_40.x;
        position.y += state->value_40.y;
        position.z += state->value_40.z;
        destination = state->value_1C->value_1C;
        if (state->value_00.value_18 == 0) {
            func_0026C310(direction, destination);
        } else {
            func_0026C230(direction, destination);
        }
        func_0025F150(destination, &position);
        if (++state->value_24 >= 2) {
            object = func_00269798(state->value_00.value_14->value_04);
            object->flags_0A |= 0x8000;
            func_0025F058(destination, object->value_1C);
            state->value_24 = 0;
        }
        position.y = 0.0f;
        destination = state->value_20->value_1C;
        func_0026C230(&state->value_34, destination);
        func_0025F150(destination, &position);
        break;
    }
    case 0x1002:
        func_00262434(state->value_1C);
        state->value_1C->value_10 = 12;
        func_00262830(0x1003);
        /* fall through */
    case 0x1003:
        if (func_002623E0(state->value_1C)) {
            func_002623C4(state->value_1C);
            func_002623C4(state->value_20);
            func_00262830(0x101);
        }
        break;
    }
    return 0;
}

s32 func_0027351C(u16 message, P07State7351C *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->value_00 = p07_pointer_80220F68[0];
        state->value_04 = p07_pointer_80220F6C[0];
        state->value_08 = p07_word_80220F70[0];
        state->value_20 = *state->value_00;
        state->value_24 = *state->value_04;
        func_00262830(0x1000);
        break;
    case 0x1000:
        state->value_10 = 0;
        state->value_14 = 0;
        state->value_1C = 0;
        func_00262830(0x1001);
        /* fall through */
    case 0x1001:
        if (state->value_10 < 3) {
            p07_pointer_80220F68[0] = (u8 *)state->value_20;
            p07_pointer_80220F6C[0] = (u8 *)state->value_24;
            p07_float_80220F70[0] = p07_data_80220AC0[state->value_10].value_04;
            p07_float_80220F74[0] = p07_data_80220AC0[state->value_10].value_08;
            p07_float_80220F78[0] = p07_data_80220AC0[state->value_10].value_0C;
            p07_word_80220F7C[0] = state->value_0C;
            p07_word_80220F80[0] = state->value_18;
            func_00262AB0((void *)func_00273180);
            func_00262C64(p07_data_80220AC0[state->value_10].value_02, 0x1001);
            state->value_10++;
        } else {
            func_00262830(0x1002);
        }
        break;
    case 0x1002:
        if (state->value_1C == 4) {
            func_00262830(0x101);
        }
        break;
    case 0x1004:
        state->value_1C++;
        break;
    }
    return 0;
}

s32 func_0027370C(u16 message, P07State7370C *state)
{
    s32 result = 0;
    switch (message) {
    case 0x100:
        state->value_0C = p07_data_80220AF0;
        state->value_18 = 1;
        func_0027351C(0x100, (struct P07State7351C *)state);
        func_0024E9BC((s32)p07_data_800EB290, state->value_20.byte[3], 0x10D);
        break;
    case 0x1003:
        if (state->value_14 == 0) {
            u32 value;
            state->value_14 = 1;
            battle_call_callback_f4(state->value_24.halfword[1], 10);
            value = state->value_24.word;
            p07_word_80220F6C[0] = 0;
            p07_word_80220F68[0] = value;
            func_00262AB0((void *)func_00272DFC);
            func_0024E9BC((s32)p07_data_800EB240, state->value_20.byte[3], 0x10E);
        }
        break;
    default:
        result = func_0027351C(message, (struct P07State7351C *)state);
        break;
    }
    return result;
}

s32 func_00273800(u16 message, P07State73800 *state)
{
    s32 result = 0;
    switch (message) {
    case 0x100:
        state->value_0C = p07_data_80220AF8;
        state->value_18 = 0;
        func_0027351C(0x100, (struct P07State7351C *)state);
        func_0024E9BC((s32)p07_data_800EB290, state->value_20.byte[3], 0x10F);
        break;
    case 0x1003:
        if (state->value_14 == 0) {
            u32 value;
            state->value_14 = 1;
            battle_call_callback_f4(state->value_24.halfword[1], 10);
            value = state->value_24.word;
            p07_word_80220F6C[0] = 0;
            p07_word_80220F68[0] = value;
            func_00262AB0((void *)func_002728C0);
            func_0024E9BC((s32)p07_data_800EB240, state->value_20.byte[3], 0x110);
        }
        break;
    default:
        result = func_0027351C(message, (struct P07State7351C *)state);
        break;
    }
    return result;
}

s32 func_002738F0(u16 message, P07State738F0 *state)
{
    s32 result = 0;
    switch (message) {
    case 0x100:
        state->value_0C = p07_data_80220B00;
        state->value_18 = 0;
        func_0027351C(0x100, (struct P07State7351C *)state);
        func_0024E9BC((s32)p07_data_800EB290, state->value_20.byte[3], 0x111);
        break;
    case 0x1003:
        if (state->value_14 == 0) {
            u32 value;
            state->value_14 = 1;
            battle_call_callback_f4(state->value_24.halfword[1], 10);
            value = state->value_24.word;
            p07_word_80220F6C[0] = 0;
            p07_word_80220F68[0] = value;
            func_00262AB0((void *)func_00272CB8);
            func_0024E9BC((s32)p07_data_800EB240, state->value_20.byte[3], 0x112);
        }
        break;
    default:
        result = func_0027351C(message, (struct P07State7351C *)state);
        break;
    }
    return result;
}

s32 func_002739E0(u16 message, P07State739E0 *state)
{
    s32 result = 0;
    switch (message) {
    case 0x100:
        state->value_0C = p07_data_80220B08;
        state->value_18 = 0;
        func_0027351C(0x100, (struct P07State7351C *)state);
        func_0024E9BC((s32)p07_data_800EB290, state->value_20.byte[3], 0x113);
        break;
    case 0x1003:
        if (state->value_14 == 0) {
            u32 value;
            state->value_14 = 1;
            battle_call_callback_f4(state->value_24.halfword[1], 10);
            value = state->value_24.word;
            p07_word_80220F6C[0] = (u32)p07_data_80220B10;
            p07_word_80220F68[0] = value;
            func_00262AB0((void *)func_00273EDC);
            func_0024E9BC((s32)p07_data_800EB240, state->value_20.byte[3], 0x114);
        }
        break;
    default:
        result = func_0027351C(message, (struct P07State7351C *)state);
        break;
    }
    return result;
}

s32 func_00273AD8(u16 message, P07State73AD8 *state)
{
    s32 result = 0;
    switch (message) {
    case 0x100:
        state->value_0C = p07_data_80220B1C;
        state->value_18 = 0;
        func_0027351C(0x100, (struct P07State7351C *)state);
        func_0024E9BC((s32)p07_data_800EB290, state->value_20.byte[3], 0x115);
        break;
    case 0x1003:
        if (state->value_14 == 0) {
            u32 value;
            state->value_14 = 1;
            battle_call_callback_f4(state->value_24.halfword[1], 10);
            value = state->value_24.word;
            p07_word_80220F6C[0] = (u32)p07_data_80220B24;
            p07_word_80220F68[0] = value;
            func_00262AB0((void *)func_00273EDC);
            func_0024E9BC((s32)p07_data_800EB240, state->value_20.byte[3], 0x116);
        }
        break;
    default:
        result = func_0027351C(message, (struct P07State7351C *)state);
        break;
    }
    return result;
}

s32 func_00273BD0(u16 message, P07State73BD0 *state)
{
    s32 result = 0;
    switch (message) {
    case 0x100:
        state->value_0C = p07_data_80220B30;
        state->value_18 = 0;
        func_0027351C(0x100, (struct P07State7351C *)state);
        func_0024E9BC((s32)p07_data_800EB290, state->value_20.byte[3], 0x117);
        break;
    case 0x1003:
        if (state->value_14 == 0) {
            u32 value;
            state->value_14 = 1;
            battle_call_callback_f4(state->value_24.halfword[1], 10);
            value = state->value_24.word;
            p07_word_80220F6C[0] = 0;
            p07_word_80220F68[0] = value;
            func_00262AB0((void *)func_00272A2C);
            func_0024E9BC((s32)p07_data_800EB240, state->value_20.byte[3], 0x118);
        }
        break;
    default:
        result = func_0027351C(message, (struct P07State7351C *)state);
        break;
    }
    return result;
}

s32 func_00273CC0(u16 message, P07State73CC0 *state)
{
    s32 result = 0;
    switch (message) {
    case 0x100:
        state->value_0C = p07_data_80220B38;
        state->value_18 = 0;
        func_0027351C(0x100, (struct P07State7351C *)state);
        func_0024E9BC((s32)p07_data_800EB290, state->value_20.byte[3], 0x119);
        break;
    case 0x1003:
        if (state->value_14 == 0) {
            u32 value;
            state->value_14 = 1;
            battle_call_callback_f4(state->value_24.halfword[1], 10);
            value = state->value_24.word;
            p07_word_80220F6C[0] = 0;
            p07_word_80220F68[0] = value;
            func_00262AB0((void *)func_00272F50);
            func_0024E9BC((s32)p07_data_800EB240, state->value_20.byte[3], 0x11A);
        }
        break;
    default:
        result = func_0027351C(message, (struct P07State7351C *)state);
        break;
    }
    return result;
}

s32 func_00273DB0(u16 message, P06State73DB0 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Scalar pointer views retain the observed shared-context access order. */
        *(u8 **)state = p06_pointer_80220F68;
        *(u8 **)((u8 *)state + 4) = p06_pointer_80220F6C;
        state->value_08 = p06_pointer_80220F70;
        func_00262830(0x1000);
        break;
    case 0x1000:
        p06_byte_80220F68 = (*(u8 **)state)[0];
        p06_byte_80220F69 = (*(u8 **)((u8 *)state + 4))[0];
        p06_half_80220F6A = 1;
        func_00262AB0(func_00256410);
        func_0024E9BC((s32)D_800EB290, (*(u8 **)state)[0], 0x11B);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024E9BC((s32)D_800EB240, (*(u8 **)state)[0], 0x11C);
        func_00262C64(20, 0x101);
        break;
    }
    return 0;
}

s32 func_00273EDC(u16 message, P07State73EDC *state)
{
    s32 result = 0;
    P06Vec3 position;
    void *actor;
    void *destination;
    P07Render *object;
    if (message == 0x1000) {
        actor = battle_roster_lookup_actor(state->value_04);
        func_0026C7C4(actor, &position);
        state->value_08 = func_00269798(state->value_00[0]);
        destination = p07_matrix_55C(actor, state->value_08);
        func_0025F150(destination, &position);
        state->value_0C = func_00269798(state->value_00[1]);
        state->value_0C->flags_0A |= 0x1000;
        state->value_0C->value_0C = -1000;
        destination = state->value_0C->value_1C;
        func_0026C684(actor, destination);
        func_0025F150(destination, &position);
        state->value_10 = object = func_0026abc8(state->value_00[2]);
        object->value_1C[0] = position.x;
        object->value_1C[1] = position.y;
        object->value_1C[2] = position.z;
        func_00262830(0x100A);
    } else {
        result = func_00272790(message, (struct E09State72790 *)state);
    }
    return result;
}
