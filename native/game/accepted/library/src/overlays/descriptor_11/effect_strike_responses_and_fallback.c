/*
 * Play the element and side variants of strike responses. The fallback
 * task for effect 0x87 uses the original effect code to look up the attack
 * and dispatch contacts together or at intervals.
 */
#include "common/types.h"
#include "game/effect_presentation_p06_internal.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_math_e04.h"
#include "game/effect_presentation_p04.h"
#include "game/effect_runtime_e03.h"

typedef struct P04TwoByteState {
    u8 value_00;
    u8 value_01;
} P04TwoByteState;

typedef struct P04PresentationSpec {
    u16 value_00;
    u8 value_02;
    u8 unknown_03;
    u16 value_04;
} P04PresentationSpec;

typedef struct ListState {
    u8 *volatile source;
    u8 *list;
    s16 selector;
    s16 index;
} ListState;

typedef struct {
    u8 pad_00[2];
    u8 field_02;
    u8 pad_03[13];
} ActionRecord;

s16 D_8020A1AC[] = {
    1, 0, -1, 0, 0, 0, 0, 0,
    0, 0,
};
/* func_0025C6A4 rewrites the first halfword before sending the record. */
u16 e09_u16_8020A1C0 = 0;
static u16 s_attributes_8020A1C2 = 0x1000;
static u16 s_flags_8020A1C4 = 0x8000;
s16 D_8020A1C8[] = {
    1, 4, 3, 2, -1, -4, -3, -2,
    0, 0, 0, 0,
};
static P04PresentationSpec D_8020A1E0 = { 0xF4, 0, 0, 0x8000 };
static P04PresentationSpec D_8020A1E8 = { 0xF5, 0, 0, 0x8000 };
static P04PresentationSpec D_8020A1F0 = { 0xF6, 0, 0, 0x8000 };
static u16 s_pad_8020A1F6 = 0;
static u8 s_pad_8020A1F8[8] = { 0 };

typedef struct P01Vec3 { float x, y, z; } P01Vec3;
typedef struct P04Vec3 { float x, y, z; } P04Vec3;

const double D_8020A200 = 180.0;
const double D_8020A208 = 3.141592653589793;
const double D_8020A210 = 180.0;
const double D_8020A218 = 3.141592653589793;
const double D_8020A220 = 180.0;
const double D_8020A228 = 3.141592653589793;
const P04Vec3 D_8020A230 = { 1.0f, 0.0f, 0.0f };
const double p01_double_8020A240 = 0.1;
static const u8 s_pad_8020A248[8] = { 0 };
const P01Vec3 p01_vector_8020A250 = { 0.0f, 1.0f, 0.0f };
const P01Vec3 p01_vector_8020A25C = { 0.0f, 1.0f, 0.0f };
static const u8 s_pad_8020A268[8] = { 0 };
const double D_8020A270 = 0.15;
const double D_8020A278 = 180.0;
const double D_8020A280 = 3.141592653589793;
const P06Vec3 p06_data_8020A288 = { 0.0f, 1.0f, 0.0f };
const double p06_double_8020A298 = 0.25;
const double D_8020A2A0 = 180.0;
const double D_8020A2A8 = 3.141592653589793;
const double D_8020A2B0 = 180.0;
const double D_8020A2B8 = 3.141592653589793;
const double D_8020A2C0 = 1.0;
static const u8 s_pad_8020A2C8[8] = { 0 };

extern u8 *p01_context_80220F68;
extern u8 *p01_pointer_80220F6C;
extern u8 *D_80220F68;
extern u8 *volatile p01_list_input_80220F6C;
extern s16 p01_selector_80220F70;
extern ActionRecord g_battle_action_table[];

u8 battle_effect_id_to_attack_id(u32 value);
void battle_call_callback_f4(s16 value, s32 argument);

s32 func_0025DD90(u16 message, P04TwoByteState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->value_00 = *p01_context_80220F68;
        state->value_01 = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000: {
        u32 value = func_0025F73C(func_0025F74C(state->value_00));

        /* The existing interface carries the returned word as an address view. */
        func_0024DF7C(state->value_01, &D_8020A1E0, (void *)value);
        func_00262C64(0xF, 0x1001);
        break;
    }
    case 0x1001:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025DE78(u16 message, u8 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *state = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(*state, &D_8020A1E8);
        func_00262C64(0x12, 0x1001);
        break;
    case 0x1001:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0025DF2C(u16 message, u8 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *state = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(*state, &D_8020A1F0);
        func_00262C64(0x12, 0x1001);
        break;
    case 0x1001:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

int func_0025DFE0(u32 message, void *payload)
{
    ListState *state = payload;

    switch ((u16)message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->source = D_80220F68;
        /* Preserve the read after the preceding state pointer store. */
        state->list = p01_list_input_80220F6C;
        state->selector = p01_selector_80220F70;
        state->index = 0;
        if ((s16)func_0024BCA0(state->list[0])) {
            state->index++;
        }
        func_00262830(0x1000);
        break;
    case 0x1000: {
        u8 index = battle_effect_id_to_attack_id((u8)state->selector);
        func_00262C64(15, g_battle_action_table[index].field_02 == 5 ? 0x1002 : 0x1001);
        break;
    }
    case 0x1001: {
        s16 next;
        s16 index;

        switch (state->selector) {
        case 0x61:
        case 0x66:
            next = 0x1003;
            break;
        case 0x79: {
            u8 value = state->list[state->index];
            if (value == 0xFF) {
                battle_call_callback_f4(value, -1);
            }
        }
        /* Fall through to the terminal message. */
        default:
            next = 0x1005;
            break;
        }
        for (index = state->index; state->list[index] != 0xFF; index++) {
            battle_call_callback_f4(state->list[index], 0);
        }
        func_00262C64(5, next);
        break;
    }
    case 0x1002: {
        u8 value = state->list[state->index];
        s16 next = 0x1002;
        if (value != 0xFF) {
            battle_call_callback_f4(value, 0);
        }
        if (state->list[++state->index] == 0xFF) {
            next = state->selector == 0x6B ? 0x1003 : 0x1005;
        }
        func_00262C64(5, next);
        break;
    }
    case 0x1003:
        battle_call_callback_f4(state->source[0], 0);
        func_00262C64(5, 0x1005);
        break;
    case 0x1005:
        func_002628E4(0x101);
        break;
    }
    return 0;
}
