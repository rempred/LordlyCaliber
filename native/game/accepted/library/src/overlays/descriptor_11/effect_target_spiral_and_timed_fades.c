/*
 * Move Earthquake targets inward around a formation center, then restore
 * their child positions. Shared tasks time scene color changes, fades at
 * world positions and single target contacts.
 */
#include "common/types.h"
#include "game/battle_record_flag.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_callbacks_p02.h"
#include "game/effect_commands_e09.h"
#include "game/effect_math_e04.h"
#include "game/effect_presentation_p04.h"
#include "game/effect_presentation_p05.h"
#include "game/effect_runtime_e03.h"

typedef struct P05EntryCDB4 {
    struct P05PairActor *actor;
    s16 value_04;
    u8 unknown_06[2];
    float value_08;
} P05EntryCDB4;

/* The five entries establish the counter offsets. The list bound remains unknown. */
typedef struct P05StateCDB4 {
    u8 *values;
    P05Vec3 value_04;
    P05EntryCDB4 entries[5];
    s16 value_4C;
    s16 value_4E;
    s16 value_50;
} P05StateCDB4;

/* Command paths reuse this address for three distinct numeric views. */
typedef union P05WorkspaceCDB4 {
    P05Vec3 vector;
    u8 bytes[12];
    P05IntegerTriplet integers;
} P05WorkspaceCDB4;

typedef struct E09StateD3CC {
    u8 value_00, value_01, value_02, value_03, value_04, value_05;
    s16 value_06;
} E09StateD3CC;

typedef struct E09StateD6C8 {
    u16 value_00, value_02, value_04, value_06, value_08;
    s16 value_0A, value_0C, value_0E, value_10;
    u8 unknown_12[2];
    s16 *value_14;
    s16 *volatile value_18;
    s16 value_1C;
} E09StateD6C8;

typedef struct E09StateD8D4 {
    float value_00, value_04, value_08;
    s16 value_0C;
    s16 value_0E, value_10;
    u8 value_12;
} E09StateD8D4;

extern u8 *p01_pointer_80220F6C;
extern u8 p01_byte_80220F68;
extern u8 p01_byte_80220F69;
/* Original data_0025ed6c/float_0025edc0 retain these tables and doubles. */
extern s16 D_8020A1C8[];
extern const double D_8020A2B0, D_8020A2B8, D_8020A2C0;
/* The preceding three bytes use the p01 and p05 byte views at 0x80220F68 through 0x80220F6A. */
extern u8 e09_byte_80220F6B;
extern s16 *volatile e09_pointer_80220F68;
extern s16 *e09_pointer_80220F6C;
extern volatile u16 e09_u16_80220F70, e09_u16_80220F72;
extern volatile u8 e09_byte_80220F74;
extern volatile u8 g_func_0025DAB0_value_0F68;
extern volatile u16 g_func_0025DAB0_value_0F70;
extern volatile u8 g_func_0025DAB0_value_0F74;
extern volatile u32 g_func_0025CB60_pointer;
extern volatile u8 g_func_0025CAF0_value_68;
extern volatile u8 g_func_0025CAF0_value_70;
extern volatile u8 g_func_0025CAF0_value_71;

extern void *battle_roster_lookup_actor(unsigned int);
extern float sinf(float);
extern float func_00020bf0(float);
extern void func_002600E8(u16, u16 *);
extern void func_00260094(s32, u16 *);
extern void battle_call_callback_f4(s16, s32);

static __inline__ s32 p05_angleCDB4(u8 base, s16 value)
{
    u16 j;

    for (j = 7; (s16)j >= 0; j--) {
        if (base + D_8020A1C8[(s16)j] == value) {
            return (s16)j * 45;
        }
    }
    return 0;
}

s32 func_0025CDB4(u16 message, P05StateCDB4 *state)
{
    P05WorkspaceCDB4 work;
    P05Vec3 base;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100: {
        u16 i;
        u8 value = 0x18;

        *(u8 **)state = p01_pointer_80220F6C;
        state->value_4C = state->value_50 = state->value_4E = 0;
        if (func_0024BCE8(state->values[0]) != 0) {
            value = 0x2A;
        }
        func_0024BF04(value, (struct P01Vec3 *)&state->value_04, 0);
        for (i = 0; state->values[(s16)i] != 0xFF; i++) {
            u8 current;

            state->entries[(s16)i].actor = battle_roster_lookup_actor(state->values[(s16)i]);
            state->entries[(s16)i].value_04 =
                p05_angleCDB4(value, func_0024C3EC(state->values[(s16)i]));
            current = state->values[(s16)i];
            func_0024BF04(value, (struct P01Vec3 *)&base, 0);
            func_0024BF04(current, (struct P01Vec3 *)&work.vector, 0);
            work.vector.x -= base.x;
            work.vector.z -= base.z;
            state->entries[(s16)i].value_08 =
                __builtin_sqrtf(work.vector.x * work.vector.x +
                                work.vector.z * work.vector.z);
        }
        func_00262830(0x1000);
        break;
    }
    case 0x1000:
        if (state->values[state->value_50] != 0xFF) {
            u8 current;

            work.bytes[0] = work.bytes[1] = (u8)state->value_4E + 0x26;
            current = state->values[state->value_50];
            if ((s16)func_0024BCA0(current) == 0) {
                u8 first = work.bytes[0];
                u8 second = work.bytes[1];

                p01_byte_80220F68 = current;
                p01_byte_80220F69 = first;
                p05_byte_80220F6A = second - first;
                func_00262AB0((void *)func_0025C8D0);
            }
            if (battle_actor_has_flag_1(state->entries[state->value_50].actor) == 0) {
                func_0026C8AC((void **)state->entries[state->value_50].actor, 0x11);
            }
            state->value_4E--;
        }
        state->value_50++;
        if (state->values[state->value_50] == 0xFF) {
            func_00262830(0x1001);
        }
        break;
    case 0x1001: {
        u16 i;

        if (state->value_4C >= state->value_4E + 0x25) {
            for (i = 0; state->values[(s16)i] != 0xFF; i++) {
                if (battle_actor_has_flag_1(state->entries[(s16)i].actor) == 0) {
                    func_0026C8AC((void **)state->entries[(s16)i].actor, 0x12);
                }
            }
            func_00262830(0x1002);
            break;
        }
        for (i = 0; state->values[(s16)i] != 0xFF; i++) {
            float x, z;

            x = state->entries[(s16)i].value_08 *
                sinf((float)((double)state->entries[(s16)i].value_04 /
                             D_8020A2B0 * D_8020A2B8));
            z = state->entries[(s16)i].value_08 *
                func_00020bf0((float)((double)state->entries[(s16)i].value_04 /
                                      D_8020A2B0 * D_8020A2B8));
            state->entries[(s16)i].value_08 -= D_8020A2C0;
            if (state->entries[(s16)i].value_08 < 0.0f) {
                state->entries[(s16)i].value_08 = 0.0f;
            }
            state->entries[(s16)i].value_04 += 15;
            if (state->entries[(s16)i].value_04 > 360) {
                state->entries[(s16)i].value_04 = 0;
            }
            work.integers.value_00 = state->value_04.x + x;
            work.integers.value_04 = state->value_04.y;
            work.integers.value_08 = state->value_04.z + z;
            func_0025CBA8(state->entries[(s16)i].actor, &work.integers);
        }
        state->value_4C++;
        break;
    }
    case 0x1002: {
        u16 i;

        for (i = 0; state->values[(s16)i] != 0xFF; i++) {
            func_0025CD38(state->entries[(s16)i].actor);
        }
        func_00262830(0x1003);
        break;
    }
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

void func_0025D394(u8 *values)
{
    if (values[0] != 0xFF) {
        p01_pointer_80220F6C = values;
        func_00262AB0((void *)func_0025CDB4);
    }
}

s32 func_0025D3CC(u16 command, E09StateD3CC *state)
{
    s16 next;
    u8 value;
    switch (command) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->value_00 = p01_byte_80220F68;
        state->value_02 = p01_byte_80220F69;
        state->value_03 = p05_byte_80220F6A;
        state->value_04 = e09_byte_80220F6B & 3;
        state->value_05 = e09_byte_80220F6B & 0xF0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        if (state->value_02) {
            func_00262C64(state->value_02, 0x1001);
            break;
        }
        func_00262830(0x1001);
        /* fall through */
    case 0x1001:
        state->value_06 = 0;
        value = 0;
        if (state->value_05 & 0x20) value = state->value_00;
        state->value_01 = value;
        /* fall through */
    case 0x1002:
        next = 0x1002;
        if (state->value_05 & 0x20) {
            if (state->value_06++ & 1) state->value_01--;
            func_0024E7AC(state->value_01, state->value_04);
            if (state->value_01 == 0) next = 0x1005;
        } else {
            if (state->value_05 & 0x80) {
                if (state->value_06 % state->value_03 == 0) state->value_01++;
            } else if (state->value_06 & 1) {
                state->value_01++;
            }
            func_0024E7AC(state->value_01, state->value_04);
            state->value_06++;
            if (state->value_01 == state->value_00) {
                next = 0x1005;
                if (state->value_05 & 0x40) next = 0x1003;
            }
        }
        func_00262830(next);
        break;
    case 0x1003:
        state->value_06 = 0;
        func_00262830(0x1004);
        /* fall through */
    case 0x1004:
        next = 0x1004;
        if (state->value_06++ < state->value_03) {
            func_0024E7AC(state->value_01, state->value_04);
        } else {
            state->value_05 = 0x20;
            next = 0x1001;
        }
        func_00262830(next);
        break;
    case 0x1005:
        func_0024E7AC(255, 255);
        func_002628E4(0x101);
        break;
    }
    return 0;
}

void func_0025D678(u8 *input)
{
    p01_byte_80220F68 = input[0];
    p01_byte_80220F69 = input[1];
    p05_byte_80220F6A = input[2];
    e09_byte_80220F6B = input[3];
    func_00262AB0((void *)func_0025D3CC);
}

s32 func_0025D6C8(u16 command, E09StateD6C8 *state)
{
    u16 record[5];
    s16 next;
    volatile E09StateD6C8 *initial;
    switch (command) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->value_18 = e09_pointer_80220F6C;
        state->value_14 = e09_pointer_80220F68;
        /* Separate ordered stores retain KMC initialization scheduling. */
        initial = state;
        initial->value_06 = 255;
        initial->value_04 = 255;
        initial->value_02 = 255;
        initial->value_08 = 200;
        initial->value_0E = 0;
        initial->value_0C = 0;
        initial->value_0A = 0;
        initial->value_10 = 0;
        initial->value_1C = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_00262C64(state->value_18[0], 0x1001);
        break;
    case 0x1001:
        record[0] = state->value_14[state->value_1C];
        record[1] = record[2] = record[3] = 255;
        record[4] = 200;
        func_002600E8(4, record);
        state->value_1C++;
        func_00262C64(state->value_18[state->value_1C], 0x1002);
        break;
    case 0x1002:
        state->value_00 = state->value_14[state->value_1C];
        func_00260094(4, (u16 *)state);
        next = state->value_18[state->value_1C + 2] == -1 ? 0x1003 : 0x1001;
        state->value_1C++;
        func_00262C64(state->value_18[state->value_1C], next);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

void func_0025D8A4(s16 *first, s16 *second)
{
    e09_pointer_80220F6C = first;
    e09_pointer_80220F68 = second;
    func_00262AB0((void *)func_0025D6C8);
}

s32 func_0025D8D4(u16 command, E09StateD8D4 *state)
{
    s16 index;
    volatile E09StateD8D4 *initial;
    s32 first, last;
    u8 value;
    s32 guard;
    switch (command) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        /* Ordered access views retain the three retail initialization pairs. */
        initial = state;
        initial->value_0C = e09_u16_80220F70;
        initial->value_0E = e09_u16_80220F72;
        state->value_12 = e09_byte_80220F74;
        if (state->value_12 & 0x10) {
            func_0024BF04(p01_byte_80220F68, (struct P01Vec3 *)state, 0x20);
        } else {
            func_0024C204((u8 *)e09_pointer_80220F6C, (struct P01Vec3 *)state, 0x20);
        }
        state->value_10 = 0;
        func_00262830(0x1001);
        break;
    case 0x1001:
        if (state->value_0E < 0) {
            func_00262830(0x1002);
            break;
        }
        func_00262C64(state->value_0E, 0x1002);
        /* fall through */
    case 0x1002:
        index = state->value_10;
        if (index < state->value_0C) {
            first = 255;
            last = 0;
            if (state->value_12 & 1) {
                first = 0;
                last = 255;
            }
            index++;
            /* Keep this store before the second duration read in KMC. */
            state->value_10 = index;
            value = first + (last - first) * index / state->value_0C;
            /* The word view reuses the byte projection for both tests. */
            guard = value;
            if (guard != 0) {
                if (guard >= 255) value = 255;
            }
            func_0026CCB4(state->value_00, state->value_04, state->value_08, (u8)value);
        } else {
            func_00262830(0x1003);
        }
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

void func_0025DAB0(u8 value, const Func0025DAB0Input *input)
{
    /* This access view retains both halfword load/store pairs in KMC. */
    volatile u16 *halfwords = (volatile u16 *)input;
    g_func_0025DAB0_value_0F68 = value;
    g_func_0025DAB0_value_0F70 = halfwords[0];
    e09_u16_80220F72 = halfwords[1];
    g_func_0025DAB0_value_0F74 = ((u8 *)halfwords)[4] | 0x10;
    func_00262AB0((void *)func_0025D8D4);
}

void func_0025DB00(void *value, const Func0025DAB0Input *input)
{
    /* This access view retains both halfword load/store pairs in KMC. */
    volatile u16 *halfwords = (volatile u16 *)input;
    g_func_0025CB60_pointer = (u32)value;
    g_func_0025DAB0_value_0F70 = halfwords[0];
    e09_u16_80220F72 = halfwords[1];
    g_func_0025DAB0_value_0F74 = ((u8 *)halfwords)[4] | 0x20;
    func_00262AB0((void *)func_0025D8D4);
}

s32 func_0025DB50(u16 command, u8 *state)
{
    switch (command) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state[0] = g_func_0025CAF0_value_68;
        state[9] = g_func_0025CAF0_value_71;
        state[8] = g_func_0025CAF0_value_70;
        func_00262830(0x1000);
        break;
    case 0x1000:
        if (state[8] == 0) {
            func_00262830(0x1001);
        } else {
            func_00262C64(state[8], 0x1001);
        }
        break;
    case 0x1001:
        battle_call_callback_f4(state[0], state[9]);
        func_00262830(0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}
