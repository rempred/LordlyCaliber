/*
 * Start casting effects from the actors' attack elements.
 * Queue actor fades and delayed contacts, and use func_0025CBA8
 * and func_0025CD38 to move and restore paired children.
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
#include "game/sound_channel.h"

typedef struct E09TaskC6A4 E09TaskC6A4;

struct E09TaskC6A4 {
    u32 value_00;
    s32 (*value_04)(s32, E09TaskC6A4 *);
};

typedef struct E09StateC6A4 {
    u8 *value_00;
} E09StateC6A4;

typedef struct E09ObjectC8D0 {
    u8 unknown_00[0xAB];
    u8 value_AB;
    u8 value_AC;
} E09ObjectC8D0;

typedef struct E09StateC8D0 {
    /* Access views preserve measured stores/reloads, not runtime mutability. */
    E09ObjectC8D0 *volatile value_00;
    volatile u8 value_04;
    u8 value_05, value_06, unknown_07;
    s16 value_08;
} E09StateC8D0;

/* These are address views, not independent allocation extents. */
extern volatile void *g_func_0025C8A4_saved_arg;
extern u16 e09_u16_8020A1C0;

s16 e09_s16_8020A2D2;

extern SoundChannel D_800EB290;
extern volatile u8 e09_byte_80220F68;
extern volatile u8 e09_byte_80220F69;
extern volatile u8 e09_byte_80220F6A;
extern volatile u8 g_func_0025CAF0_value_68;
extern volatile u8 g_func_0025CAF0_value_70;
extern volatile u8 g_func_0025CAF0_value_71;
extern volatile u32 g_func_0025CB60_pointer;

extern void *battle_roster_lookup_actor(u32);
/* Accessed numeric prefixes. These views do not define allocation extents. */
extern s32 battle_actor_secondary_class_is_10_25_or_123(void *);

s32 func_0025C590(s32 value)
{
    u16 rangeValue = value;
    if ((u16)value < 8) return 0x100;
    if ((u16)(rangeValue - 8) < 8) return 0x101;
    if ((u16)(rangeValue - 0x10) < 8) return 0x102;
    if ((u16)(rangeValue - 0x18) < 8) return 0x103;
    if ((u16)(rangeValue - 0x20) < 7) return 0x104;
    if ((u16)(rangeValue - 0x27) < 8) return 0x105;
    if ((u16)(rangeValue - 0x2F) < 4) return 0x106;
    if ((u16)(rangeValue - 0x33) < 7) return 0x107;
    if ((u16)(rangeValue - 0x3A) < 7) return 0x108;
    if ((u16)(rangeValue - 0x41) < 7) return 0x109;
    if ((u16)(rangeValue - 0x48) < 7) return 0x10A;
    if ((u16)(rangeValue - 0x4F) < 7) return 0x10B;
    return (u16)(rangeValue - 0x56) < 7 ? 0x10C : -1;
}

s32 func_0025C6A4(u16 command, E09StateC6A4 *state)
{
    s32 result = 0;
    u16 *field;
    E09TaskC6A4 *task;
    s16 index;
    s16 value;
    s32 send_arg;
    s32 constant_8;

    switch (command) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->value_00 = (void *)g_func_0025C8A4_saved_arg;
        func_00262830(0x1000);
        break;
    case 0x1000:
        task = 0;
        for (index = 0; state->value_00[index] != 0xFF; index++) {
            value = func_0025F74C(state->value_00[index]);
            /* Keep the tag separate so KMC hoists it before the field address. */
            constant_8 = 8;
            field = &e09_u16_8020A1C0;
            if (value == constant_8) {
                send_arg = 20;
                goto send;
            }
            if (value > 0) {
                *field = value + 3;
            } else {
                *field = 4;
            }
            task = func_0024DA10(state->value_00[index], field);
            if (*field == 10) break;
        }
        func_0024E9BC((s32)&D_800EB290, state->value_00[0],
                     func_0025C590(e09_s16_8020A2D2));
        send_arg = (s16)task->value_04(6, task);
send:
        func_00262C64(send_arg, 0x1001);
        return result;
    case 0x1001:
        func_00262C80();
        func_00262830(0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return result;
}

void func_0025C8A4(void *arg)
{
    g_func_0025C8A4_saved_arg = arg;
    func_00262AB0((void *)func_0025C6A4);
}

s32 func_0025C8D0(u16 command, E09StateC8D0 *state)
{
    s16 index;
    s32 first, last;
    s32 value;
    E09ObjectC8D0 *object;
    switch (command) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->value_00 = battle_roster_lookup_actor(e09_byte_80220F68);
        state->value_04 = e09_byte_80220F69;
        state->value_05 = e09_byte_80220F6A;
        /* KMC must retain these two initialization stores in this order. */
        ((volatile E09StateC8D0 *)state)->value_06 = 2;
        ((volatile E09StateC8D0 *)state)->value_08 = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        index = state->value_08;
        if (index < state->value_04) {
            first = 255;
            last = 0;
            if (state->value_06 & 1) {
                first = 0;
                last = 255;
            }
            index++;
            value = first + (last - first) * index / state->value_04;
            state->value_08 = index;
            if ((value & 255) != 0) {
                if ((value & 255) >= 255) value = 255;
            }
            object = state->value_00;
            object->value_AC = value;
            object->value_AB = value;
        } else if (state->value_06 & 1) {
            func_00262C64(1, 0x1001);
        } else {
            state->value_08 = 0;
            state->value_06 = 1;
            func_00262C64(state->value_05, 0x1000);
        }
        break;
    case 0x1001:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

void func_0025CA7C(u8 value, u8 *input)
{
    if ((s16)func_0024BCA0(value & 255) == 0) {
        e09_byte_80220F68 = value;
        e09_byte_80220F69 = input[0];
        e09_byte_80220F6A = input[1] - input[0];
        func_00262AB0((void *)func_0025C8D0);
    }
}

/* Retail materializes the accepted DB50 callback entry, 0x80208F90. */
void func_0025CAF0(u32 value_arg, u32 value_70, u32 value_71)
{
    /* The byte local retains KMC save order with the existing word interface. */
    u8 value = value_arg;
    if ((s16)func_0024BCA0(value & 255) == 0) {
        g_func_0025CAF0_value_68 = value;
        g_func_0025CAF0_value_71 = value_71;
        g_func_0025CAF0_value_70 = value_70;
        func_00262AB0((void *)func_0025DB50);
    }
}

void func_0025CB60(u32 source, u8 byte70, u8 byte71)
{
    if (*(u8 *)source != 255) {
        g_func_0025CB60_pointer = source;
        g_func_0025CAF0_value_71 = byte71;
        g_func_0025CAF0_value_70 = byte70;
        func_00262AB0((void *)func_0025DC4C);
    }
}

/* Preserve the observed table reloads across writes through child pointers. */
void func_0025CBA8(P05PairActor *actor, P05IntegerTriplet *values)
{
    u16 i;

    /* The loop bound uses the unsigned halfword and indexing uses its signed view. */
    for (i = 0; i < 3; i++) {
        if (actor->primary[(s16)i] != 0) {
            actor->primary[(s16)i]->value_1C =
                actor->secondary[(s16)i]->value_1C = values->value_00;
            actor->primary[(s16)i]->value_1E =
                actor->secondary[(s16)i]->value_1E = values->value_04;
            actor->primary[(s16)i]->value_20 =
                actor->secondary[(s16)i]->value_20 = values->value_08;
        }
    }

    if (battle_actor_secondary_class_is_one(actor) != 0) {
        for (i = 0; i < 3; i++) {
            if (actor->primary[(s16)i] != 0) {
                const volatile s32 *offsets = D_801CEDFC + (s16)i * 2;

                actor->primary[(s16)i]->value_1C += offsets[0];
                actor->primary[(s16)i]->value_20 += offsets[1];
                actor->secondary[(s16)i]->value_1C += offsets[0];
                actor->secondary[(s16)i]->value_20 += offsets[1];
            }
        }
    } else if (battle_actor_secondary_class_is_10_25_or_123(actor) != 0) {
        s32 first = -8;
        s32 second = 8;

        if (actor->value_5C < 0) {
            first = 8;
            second = -8;
        }
        if (actor->primary[1] != 0) {
            actor->primary[1]->value_1C += first;
            actor->primary[1]->value_20 += second;
            actor->secondary[1]->value_1C += first;
            actor->secondary[1]->value_20 += second;
        }
    }
}

/* Numeric views of the same child pairs used by CBA8. */
void func_0025CD38(P05PairActor *actor)
{
    u16 i;

    /* Keep the unsigned loop bound and signed indexed address view. */
    for (i = 0; i < 3; i++) {
        if (actor->primary[(s16)i] != 0) {
            actor->primary[(s16)i]->value_1C = actor->primary[(s16)i]->value_28;
            actor->primary[(s16)i]->value_1E = actor->primary[(s16)i]->value_2A;
            actor->primary[(s16)i]->value_20 = actor->primary[(s16)i]->value_2C;
            actor->secondary[(s16)i]->value_1C = actor->secondary[(s16)i]->value_28;
            actor->secondary[(s16)i]->value_1E = actor->secondary[(s16)i]->value_2A;
            actor->secondary[(s16)i]->value_20 = actor->secondary[(s16)i]->value_2C;
        }
    }
}
