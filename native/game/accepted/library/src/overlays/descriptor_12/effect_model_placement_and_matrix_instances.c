/*
 * Place animated models using camera axes, translation and scale.
 * The second dispatcher, func_0026add0, manages groups
 * with a separate root matrix and enable flags for each instance.
 */
#include "common/matrix_float.h"
#include "game/boot_euler_matrix.h"
#include "game/effect_dispatch_e07.h"
#include "game/effect_math_e04.h"
#include "game/effect_model_e06_internal.h"

typedef struct Func0026A510Record {
    u8 unknown_00[0x30];
    float value_30;
    float value_34;
    float value_38;
    u8 unknown_3C[8];
} Func0026A510Record;

typedef struct Func0026A510Output {
    u32 unknown_00;
    s32 value_04;
    s32 value_08;
    s32 value_0C;
    u8 unknown_10[8];
    u16 flags_18;
    u16 unknown_1A;
} Func0026A510Output;

typedef struct Func0026A630Record {
    float matrix_00[4][4];
    u32 unknown_40;
} Func0026A630Record;

typedef union Func0026A6E4Word {
    float as_float;
    u32 as_u32;
} Func0026A6E4Word;

typedef struct Func0026A6E4Fields {
    float value_00, value_04, value_08;
    float value_0C, value_10, value_14;
    Func0026A6E4Word value_18;
    u16 flags_1C;
    u16 unknown_1E;
    u32 work_20;
    u32 *record_24;
    void *records_28;
    Func0026A510Output **slots_2C;
    u16 value_30;
    u8 unknown_32[6];
    u16 value_38;
    u16 value_3A;
    void *value_3C;
    void *value_40;
    Func00269470Callback callback_44;
} Func0026A6E4Fields;

typedef struct Func0026A6E4State {
    u8 unknown_00[8];
    u16 flags_08, flags_0A;
    void *value_0C, *value_10;
    u8 unknown_14[8];
    Func0026A6E4Fields fields_1C;
} Func0026A6E4State;

typedef struct Func0026ADD0Record {
    u32 unknown_00;
    u32 *entry_04;
    void *records_08;
    void *slots_0C;
    u16 value_10;
    u8 unknown_12[6];
} Func0026ADD0Record;

typedef struct Func0026ADD0Fields {
    float (*matrices_00)[4][4];
    s32 count_04;
    u16 *flags_08;
    Func0026ADD0Record *records_0C;
} Func0026ADD0Fields;

typedef struct Func0026ADD0State {
    u8 unknown_00[8];
    u16 flags_08;
    u16 flags_0A;
    void *value_0C;
    void *value_10;
    u8 unknown_14[8];
    Func0026ADD0Fields fields_1C;
} Func0026ADD0State;

extern float D_80220EE0[16];
extern float D_80220FF0[16];
extern volatile u16 g_func_00269470_flags;
extern volatile Func00269470Callback g_func_00269470_callback;
extern u16 g_func_00269470_value_44;
extern u16 g_func_00269470_value_46;
extern void *g_func_00269470_value_48;
extern void * volatile g_func_00269470_value_4C;
extern void *g_func_00269470_value_3C;
extern volatile u32 g_func_0026B360_value_38;
extern volatile u32 g_func_0026B360_count;

extern void guScaleF(float matrix[4][4], float first, float second, float third);
extern void func_001F0F90(void *slot);

void func_0026a510(float first, float second, float third, s32 count,
                   Func0026A510Record *records, Func0026A510Output **slots)
{
    float matrix[4][4];
    s32 item;

    func_0025F058(D_80220EE0, matrix);
    matrix[3][0] = first;
    matrix[3][1] = second;
    matrix[3][2] = third;
    for (item = 0; item < count; item++) {
        if (slots[item]) {
            mtx_apply_vec3(matrix, records[item].value_30, records[item].value_34,
                          records[item].value_38, &first, &second, &third);
            slots[item]->value_04 = (s32)(first * 30.0f);
            slots[item]->value_08 = (s32)(second * 30.0f);
            slots[item]->value_0C = (s32)(third * 30.0f);
        }
    }
}

void func_0026a630(float first, float second, float third, s32 count,
                   Func0026A630Record *records, void **slots)
{
    float matrix[4][4];
    s32 item;

    func_0025F058(D_80220FF0, matrix);
    matrix[3][0] = first;
    matrix[3][1] = second;
    matrix[3][2] = third;
    for (item = 0; item < count; item++) {
        if (slots[item]) {
            guMtxCatF(records[item].matrix_00, matrix, records[item].matrix_00);
        }
    }
}

static __inline__ void a6e4_translate(float first, float second, float third, s32 count,
                   Func0026A510Record *records, Func0026A510Output **slots)
{
    float matrix[4][4];
    s32 item;

    func_0025F058(D_80220EE0, matrix);
    matrix[3][0] = first;
    matrix[3][1] = second;
    matrix[3][2] = third;
    for (item = 0; item < count; item++) {
        if (slots[item]) {
            mtx_apply_vec3(matrix, records[item].value_30, records[item].value_34,
                          records[item].value_38, &first, &second, &third);
            slots[item]->value_04 = (s32)(first * 30.0f);
            slots[item]->value_08 = (s32)(second * 30.0f);
            slots[item]->value_0C = (s32)(third * 30.0f);
        }
    }
}

static __inline__ void a6e4_combine(float first, float second, float third, s32 count,
                   Func0026A630Record *records, Func0026A510Output **slots)
{
    float matrix[4][4];
    s32 item;

    func_0025F058(D_80220FF0, matrix);
    matrix[3][0] = first;
    matrix[3][1] = second;
    matrix[3][2] = third;
    for (item = 0; item < count; item++) {
        if (slots[item]) {
            guMtxCatF(records[item].matrix_00, matrix, records[item].matrix_00);
        }
    }
}

u32 func_0026a6e4(u16 command, Func0026A6E4State *state)
{
    u32 result = 0;
    Func0026A6E4Fields *fields = &state->fields_1C;

    switch (command) {
    case 1:
        if ((fields->flags_1C & 1) && fields->callback_44) {
            fields->callback_44(1, fields, 0);
        }
        func_00268798((struct E06State *)(&fields->work_20));
        break;
    case 2:
        if (fields->flags_1C & 4) {
            func_00268AD8((struct E06State *)(&fields->work_20), (u16)(fields->value_38), (s32)(fields->value_3C),
                          (u16)(fields->value_3A), (s32)(fields->value_40));
        } else {
            func_00268800((struct E06State *)(&fields->work_20));
        }
        break;
    case 6:
        result = fields->record_24[0];
        break;
    case 0: {
        /* This value is stored as a halfword in each selected output header. */
        u16 flags;
        u32 item;
        u32 *record;
        Func0026A510Output **slots;
        volatile Func0026A6E4Fields *init_fields;
        /* Separate destinations keep KMC from grouping the parameter loads
         * ahead of the corresponding stores during initialization. */
        volatile Func00269470Callback *setup_callback = &fields->callback_44;
        volatile u16 *setup_value_38 = &fields->value_38;
        volatile u16 *setup_value_3A = &fields->value_3A;

        /* Confine the observed setup access order to these six assignments. */
        init_fields = fields;
        init_fields->flags_1C = g_func_00269470_flags;
        *setup_callback = g_func_00269470_callback;
        *setup_value_38 = g_func_00269470_value_44;
        *setup_value_3A = g_func_00269470_value_46;
        init_fields->value_3C = g_func_00269470_value_48;
        init_fields->value_40 = g_func_00269470_value_4C;
        if (fields->flags_1C & 4) {
            /* Retain the reference's two halfword reads around this global read. */
            u16 value_3A = fields->value_3A;
            void *const *argument_slot = &g_func_00269470_value_3C;
            u16 value_38 = init_fields->value_38;

            func_00268890((struct E06State *)(&fields->work_20), (s32)*argument_slot, (u16)(value_38), (s32)(fields->value_3C),
                          (u16)(value_3A), (s32)(fields->value_40));
        } else {
            func_00268678((struct E06State *)(&fields->work_20), (s32)(g_func_00269470_value_3C));
        }
        flags = 0;
        if (fields->flags_1C & 0x10) {
            flags |= 1;
        }
        if (fields->flags_1C & 0x20) {
            flags |= 2;
        }
        record = fields->record_24;
        slots = fields->slots_2C;
        for (item = 0; item < record[1]; item++, slots++) {
            if (*slots) {
                (*slots)->flags_18 = flags;
            }
        }
        fields->value_00 = fields->value_04 = fields->value_08 = 0.0f;
        fields->value_18.as_float = fields->value_0C = fields->value_10 =
            fields->value_14 = 1.0f;
        if ((fields->flags_1C & 1) && fields->callback_44) {
            fields->callback_44(0, fields, 0);
        }
        break;
    }
    case 5:
        func_00268358((s32)(fields->record_24[1]), (void **)(fields->slots_2C));
        state->flags_08 &= ~4;
        break;
    case 3: {
        float matrix[4][4];

        func_00267FD0((s32)(state->value_10), (struct E06TransformInput *)(fields->record_24), (struct E06TransformOutput *)(fields->records_28));
        guScaleF(matrix, fields->value_0C, fields->value_10, fields->value_14);
        func_002682A4((float (*)[4])(matrix), (struct E06HierarchyInput *)(fields->record_24), (struct E06TransformOutput *)(fields->records_28));
        a6e4_translate(fields->value_00, fields->value_04, fields->value_08,
                        fields->record_24[1], fields->records_28, fields->slots_2C);
        if (state->flags_0A & 0x1000) {
            func_002677D0((s32)(fields->record_24[1]), (struct E06TripleNode **)(fields->slots_2C), (s32)(state->value_0C));
        }
        a6e4_combine(fields->value_00, fields->value_04, fields->value_08,
                      fields->record_24[1], fields->records_28, fields->slots_2C);
        break;
    }
    case 4:
        if (fields->flags_1C & 2) {
            func_00268478((s32)(fields->record_24[1]), (struct E06TransformOutput *)(fields->records_28),
                          fields->value_18.as_float);
        }
        if (fields->value_30) {
            if (fields->flags_1C & 4) {
                func_0026909C((s32)(state->value_10), (struct E06Model *)(fields->record_24), (struct E06Node **)(fields->slots_2C),
                              (u16)(fields->value_3A), (s32)(fields->value_40));
            } else {
                func_00268F64((s32)(state->value_10), (struct E06Model *)(fields->record_24), (struct E06Node **)(fields->slots_2C));
            }
        }
        if ((fields->flags_1C & 1) && fields->callback_44) {
            fields->callback_44(2, fields, state->value_10);
        }
        break;
    }
    return result;
}

void *func_0026abc8(s32 argument)
{
    bzero((void *)&g_func_00269470_flags, 0x18);
    g_func_00269470_value_3C = (void *)argument;
    return func_00262328((void *)func_0026a6e4);
}

void *func_0026ac0c(s32 argument)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    *flags = 0x20;
    g_func_00269470_value_3C = (void *)argument;
    return func_00262328((void *)func_0026a6e4);
}

void *func_0026ac64(s32 argument, void *callback)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    *flags = 1;
    g_func_00269470_value_3C = (void *)argument;
    g_func_00269470_callback = (Func00269470Callback)callback;
    return func_00262328((void *)func_0026a6e4);
}

void *func_0026acd0(s32 argument)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    *flags = 2;
    g_func_00269470_value_3C = (void *)argument;
    return func_00262328((void *)func_0026a6e4);
}

void *func_0026ad28(s32 argument, u16 value_44, u32 value_48,
                   u16 value_46, u32 value_4C)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    *flags = 4;
    g_func_00269470_value_3C = (void *)argument;
    g_func_00269470_value_44 = value_44;
    g_func_00269470_value_48 = (void *)value_48;
    g_func_00269470_value_46 = value_46;
    g_func_00269470_value_4C = (void *)value_4C;
    return func_00262328((void *)func_0026a6e4);
}

u32 func_0026add0(u16 command, Func0026ADD0State *state)
{
    u32 result = 0;
    Func0026ADD0Fields *fields = &state->fields_1C;
    s32 item;

    switch (command) {
    case 1:
        for (item = 0; item < fields->count_04; item++) {
            func_00268798((struct E06State *)(&fields->records_0C[item]));
        }
        break;

    case 2:
        for (item = 0; item < fields->count_04; item++) {
            func_00268800((struct E06State *)(&fields->records_0C[item]));
        }
        resource_free(fields->matrices_00);
        resource_free(fields->flags_08);
        resource_free(fields->records_0C);
        break;

    case 6:
        result = fields->records_0C[0].entry_04[0];
        break;

    case 0:
        fields->count_04 = g_func_0026B360_count;
        fields->matrices_00 = resource_alloc(fields->count_04 * sizeof(*fields->matrices_00));
        fields->flags_08 = resource_alloc(fields->count_04 * sizeof(*fields->flags_08));
        fields->records_0C = resource_alloc(fields->count_04 * sizeof(*fields->records_0C));
        for (item = 0; item < fields->count_04; item++) {
            func_00268678((struct E06State *)(&fields->records_0C[item]), (s32)((void *)g_func_0026B360_value_38));
            fields->flags_08[item] = 1;
            guMtxIdentF(fields->matrices_00[item]);
        }
        break;

    case 5:
        for (item = 0; item < fields->count_04; item++) {
            u16 flags = fields->flags_08[item];

            if ((flags & 1) && !(flags & 0x8000)) {
                func_00268358((s32)(fields->records_0C[item].entry_04[1]),
                              (void **)(fields->records_0C[item].slots_0C));
                fields->flags_08[item] |= 0x8000;
            }
        }
        state->flags_08 &= ~4;
        break;

    case 3:
        for (item = 0; item < fields->count_04; item++) {
            if (fields->flags_08[item] & 1) {
                func_00267FD0((s32)(state->value_10), (struct E06TransformInput *)(fields->records_0C[item].entry_04),
                              (struct E06TransformOutput *)(fields->records_0C[item].records_08));
            }
        }
        for (item = 0; item < fields->count_04; item++) {
            if (fields->flags_08[item] & 1) {
                func_002682A4((float (*)[4])(fields->matrices_00[item]), (struct E06HierarchyInput *)(fields->records_0C[item].entry_04),
                              (struct E06TransformOutput *)(fields->records_0C[item].records_08));
            }
        }
        for (item = 0; item < fields->count_04; item++) {
            if (fields->flags_08[item] & 1) {
                func_00268400((s32)(fields->records_0C[item].entry_04[1]),
                              (struct E06TransformOutput *)(fields->records_0C[item].records_08),
                              (struct E06TripleNode **)(fields->records_0C[item].slots_0C));
            }
        }
        for (item = 0; item < fields->count_04; item++) {
            if ((fields->flags_08[item] & 1) && (state->flags_0A & 0x1000)) {
                func_002677D0((s32)(fields->records_0C[item].entry_04[1]),
                              (struct E06TripleNode **)(fields->records_0C[item].slots_0C), (s32)(state->value_0C));
            }
        }
        break;

    case 4:
        for (item = 0; item < fields->count_04; item++) {
            if ((fields->flags_08[item] & 1) && fields->records_0C[item].value_10) {
                func_00268F64((s32)(state->value_10), (struct E06Model *)(fields->records_0C[item].entry_04),
                              (struct E06Node **)(fields->records_0C[item].slots_0C));
            }
        }
        break;
    }
    return result;
}

void func_0026b1fc(Func0026ADD0Fields *fields, s32 item)
{
    if (!(fields->flags_08[item] & 1)) {
        Func0026ADD0Record *record = &fields->records_0C[item];

        func_00268358((s32)(record->entry_04[1]), (void **)(record->slots_0C));
        fields->flags_08[item] |= 1;
    }
}

void func_0026B270(Func0026ADD0Fields *fields, s32 item)
{
    if (fields->flags_08[item] & 1) {
        Func0026ADD0Record *record = &fields->records_0C[item];
        s32 count = (s32)record->entry_04[1];
        void **slots = record->slots_0C;
        s32 slot;

        for (slot = 0; slot < count; slot++) {
            if (slots[slot]) {
                func_001F0F90(slots[slot]);
            }
        }
        fields->flags_08[item] &= ~1;
    }
}

void *func_0026B32C(u32 value, u32 count)
{
    g_func_0026B360_value_38 = value;
    g_func_0026B360_count = count;
    return func_00262328((void *)func_0026add0);
}
