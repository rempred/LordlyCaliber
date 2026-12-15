/*
 * Animate a model while aligning its nodes to the camera.
 * Sample three scale channels per node, accumulate parent
 * scales and apply them to the camera basis in D_80220FF0.
 */
#include "game/effect_dispatch_e07.h"
#include "game/effect_math_e04.h"
#include "game/effect_model_e06.h"

typedef struct Func00269F00Input {
    u32 unknown_00;
    u32 count_04;
    struct Func00269F00Curve ***value_08;
    u8 unknown_0C[0x0C];
    float **value_18;
} Func00269F00Input;

typedef struct Func00269F00Output {
    float value_00[3];
    u8 unknown_0C[0x38];
} Func00269F00Output;

typedef struct Func0026A078Pair {
    u16 index_00;
    u16 level_02;
} Func0026A078Pair;

typedef struct Func0026A078Input {
    u32 unknown_00;
    u32 count_04;
    u8 unknown_08[8];
    Func0026A078Pair *value_10;
} Func0026A078Input;

typedef struct Func0026A078Row {
    float value_00[3];
    u32 unknown_0C;
} Func0026A078Row;

typedef struct Func0026A078Record {
    Func0026A078Row row_00[3];
    u8 unknown_30[0x14];
} Func0026A078Record;

typedef void (*Func00269470Callback)(u32 reason, void *fields, void *argument);

typedef struct Func0026A204Fields {
    u8 unknown_00[0x40];
    float value_40;
    u16 flags_44;
    u16 unknown_46;
    u32 value_48;
    u32 *record_4C;
    void *value_50;
    void *value_54;
    u16 value_58;
    u8 unknown_5A[0x12];
    Func00269470Callback callback_6C;
} Func0026A204Fields;

typedef struct Func0026A204State {
    u8 unknown_00[8];
    u16 flags_08;
    u16 flags_0A;
    void *value_0C;
    void *value_10;
    u8 unknown_14[8];
    Func0026A204Fields fields_1C;
} Func0026A204State;

extern float D_80220FF0[16];
extern volatile u16 g_func_00269470_flags;
extern void *volatile g_func_00269470_value_3C;
/* Paired with the case-0 halfword read to retain the observed load order. */
extern volatile Func00269470Callback g_func_00269470_callback;

extern void guMtxIdentF(float matrix[4][4]);

void func_00269F00(s32 argument, Func00269F00Input *input,
                   Func00269F00Output *output)
{
    float values[3];
    float sample = (float)argument / 30.0f;
    u32 item;
    u32 component;
    u32 source_component;

    for (item = 0; item < input->count_04; item++) {
        /* Separate source and destination induction retains the retail loops. */
        for (source_component = 0, component = 0; component < 3;
             component++, source_component++) {
            values[component] = input->value_18[item][source_component];
        }
        if (input->value_08[item] != 0) {
            for (component = 0, source_component = 0; component < 3;
                 component++, source_component++) {
                if (input->value_08[item][source_component] != 0) {
                    values[component] =
                        func_00267990(input->value_08[item][source_component], sample);
                }
            }
        }
        for (component = 0; component < 3; component++) {
            output[item].value_00[component] = values[component];
        }
    }
}

void func_0026a078(s32 argument, Func0026A078Input *input,
                   Func0026A078Record *output)
{
    float matrix[4][4];
    float initial_values[3];
    /* Current hypothesis for the table span before saved registers, not a
     * proven semantic maximum level. Its observed base is sp+0x60. */
    float *value_stack[32];
    float **stack_base;
    s32 stack_index;
    s32 current_level;
    u32 item;
    u32 component;
    u32 output_item;
    s32 row;
    s32 column;

    /* The callee's opaque views cover the same first three floats per record. */
    func_00269F00(argument, (Func00269F00Input *)input,
                 (Func00269F00Output *)output);
    initial_values[0] = initial_values[1] = initial_values[2] = 1.0f;
    value_stack[0] = initial_values;
    current_level = -1;
    stack_index = 0;
    stack_base = value_stack;

    for (item = 0; item < input->count_04; item++) {
        s32 level = input->value_10[item].level_02;
        float *selected = output[input->value_10[item].index_00].row_00[0].value_00;

        for (;;) {
            if (current_level < level) {
                current_level++;
                break;
            }
            stack_index--;
            if (level == current_level) {
                break;
            }
            current_level--;
        }
        for (component = 0; component < 3; component++) {
            selected[component] *= stack_base[stack_index][component];
        }
        stack_base[++stack_index] = selected;
    }

    for (output_item = 0; output_item < input->count_04; output_item++) {
        func_0025F080(&output[output_item], D_80220FF0, matrix);
        for (row = 0; row < 3; row++) {
            for (column = 0; column < 3; column++) {
                output[output_item].row_00[row].value_00[column] = matrix[row][column];
            }
        }
    }
}

u32 func_0026a204(u16 command, Func0026A204State *state)
{
    u32 result = 0;
    Func0026A204Fields *fields = &state->fields_1C;

    switch (command) {
    case 1:
        if ((fields->flags_44 & 1) && fields->callback_6C) {
            fields->callback_6C(1, fields, 0);
        }
        func_00268798((struct E06State *)&fields->value_48);
        break;
    case 2:
        /* Each mask-0x4 path below is a local self-loop in the reference body. */
        if (fields->flags_44 & 4) {
            for (;;) {
            }
        }
        func_00268800((struct E06State *)&fields->value_48);
        break;
    case 6:
        result = fields->record_4C[0];
        break;
    case 0: {
        u16 initial_flags;

        fields->flags_44 = g_func_00269470_flags;
        /* Preserve the observed halfword reload after its store. */
        initial_flags = *(volatile u16 *)&fields->flags_44;
        fields->callback_6C = g_func_00269470_callback;
        if (initial_flags & 4) {
            for (;;) {
            }
        }
        func_00268678((struct E06State *)&fields->value_48, (s32)g_func_00269470_value_3C);
        guMtxIdentF((float (*)[4])fields->unknown_00);
        fields->value_40 = 1.0f;
        if ((fields->flags_44 & 1) && fields->callback_6C) {
            fields->callback_6C(0, fields, 0);
        }
        break;
    }
    case 5:
        func_00268358((s32)fields->record_4C[1], (void **)fields->value_54);
        state->flags_08 &= ~4;
        break;
    case 3:
        func_00267FD0((s32)state->value_10, (struct E06TransformInput *)fields->record_4C, (struct E06TransformOutput *)fields->value_50);
        func_002682A4((float (*)[4])fields, (struct E06HierarchyInput *)fields->record_4C, (struct E06TransformOutput *)fields->value_50);
        func_00268400((s32)fields->record_4C[1], (struct E06TransformOutput *)fields->value_50, (struct E06TripleNode **)fields->value_54);
        if (state->flags_0A & 0x1000) {
            func_002677D0((s32)fields->record_4C[1], (struct E06TripleNode **)fields->value_54, (s32)state->value_0C);
        }
        func_0026a078((s32)state->value_10,
                     (Func0026A078Input *)fields->record_4C,
                     (Func0026A078Record *)fields->value_50);
        break;
    case 4:
        if (fields->flags_44 & 2) {
            func_00268478((s32)fields->record_4C[1], (struct E06TransformOutput *)fields->value_50, fields->value_40);
        }
        if (fields->value_58) {
            if (fields->flags_44 & 4) {
                for (;;) {
                }
            }
            func_00268F64((s32)state->value_10, (struct E06Model *)fields->record_4C, (struct E06Node **)fields->value_54);
        }
        if ((fields->flags_44 & 1) && fields->callback_6C) {
            fields->callback_6C(2, fields, state->value_10);
        }
        break;
    }
    return result;
}

void *func_0026a45c(s32 argument)
{
    g_func_00269470_value_3C = (void *)argument;
    g_func_00269470_flags = 0;
    g_func_00269470_callback = 0;
    return func_00262328((void *)func_0026a204);
}

void *func_0026a494(s32 argument, void *callback)
{
    g_func_00269470_value_3C = (void *)argument;
    g_func_00269470_flags = 1;
    g_func_00269470_callback = (Func00269470Callback)callback;
    return func_00262328((void *)func_0026a204);
}

void *func_0026a4d0(s32 argument)
{
    g_func_00269470_value_3C = (void *)argument;
    g_func_00269470_flags = 2;
    g_func_00269470_callback = 0;
    return func_00262328((void *)func_0026a204);
}
