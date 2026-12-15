/*
 * Create effect models with optional resource overrides
 * and custom callbacks. Dispatch setup, animation,
 * scene insertion and teardown through func_00269470.
 */
#include "game/effect_dispatch_e07.h"
#include "game/effect_model_e06_internal.h"

extern volatile u16 g_func_00269470_flags;
extern volatile Func00269470Callback g_func_00269470_callback;
extern u16 g_func_00269470_value_44;
extern u16 g_func_00269470_value_46;
extern void *g_func_00269470_value_48;
extern void * volatile g_func_00269470_value_4C;
extern void *g_func_00269470_value_3C;

static inline void e06_set_node_flags(E06Model *record, E06FlagsNode **nodes, u16 flags)
{
    u32 i;
    for (i = 0; i < record->count; i++) {
        if (nodes[i] != 0) {
            nodes[i]->flags18 = flags;
        }
    }
}

u32 func_00269470(u32 selector, Func00269470State *state)
{
    Func00269470Fields *fields = &state->fields;
    u32 result = 0;

    switch (selector & 0xFFFF) {
    case 1:
        if ((fields->flags_4A & 1) && fields->callback_70) {
            fields->callback_70(1, fields, 0);
        }
        func_00268798(&fields->work_4C);
        break;
    case 2:
        if (fields->flags_4A & 4) {
            func_00268AD8(&fields->work_4C, fields->value_64, fields->value_68,
                          fields->value_66, fields->value_6C);
        } else {
            func_00268800(&fields->work_4C);
        }
        break;
    case 6:
        result = fields->work_4C.model->unk00;
        break;
    case 0: {
        /* The node flag is a halfword; widening this local changes the
         * compiler's Boolean conversion and the following loop allocation. */
        u16 mask;
        u16 initial_flags;
        /* Only the setup path needs volatile field accesses. */
        volatile Func00269470Fields *setup = fields;
        /* Separate destinations keep KMC from grouping the parameter loads
         * ahead of the corresponding stores during initialization. */
        volatile Func00269470Callback *setup_callback = &fields->callback_70;
        volatile u16 *setup_value_64 = &fields->value_64;
        volatile u16 *setup_value_66 = &fields->value_66;

        setup->flags_4A = g_func_00269470_flags;
        *setup_callback = g_func_00269470_callback;
        *setup_value_64 = g_func_00269470_value_44;
        *setup_value_66 = g_func_00269470_value_46;
        setup->value_68 = (s32)g_func_00269470_value_48;
        initial_flags = setup->flags_4A;
        fields->value_6C = (s32)g_func_00269470_value_4C;
        if (initial_flags & 4) {
            u16 value_66 = fields->value_66;
            void *const *argument_slot = &g_func_00269470_value_3C;
            u16 value_64 = setup->value_64;
            func_00268890(&fields->work_4C, (s32)*argument_slot, value_64, fields->value_68,
                          value_66, fields->value_6C);
        } else {
            func_00268678(&fields->work_4C, (s32)g_func_00269470_value_3C);
        }

        mask = 0;
        if (fields->flags_4A & 0x10) {
            mask |= 1;
        }
        if (fields->flags_4A & 0x20) {
            mask |= 2;
        }
        e06_set_node_flags(fields->work_4C.model, (E06FlagsNode **)fields->work_4C.nodes, mask);
        guMtxIdentF(fields->matrix_00);
        fields->value_40.as_float = 1.0f;
        if ((fields->flags_4A & 1) && fields->callback_70) {
            fields->callback_70(0, fields, 0);
        }
        break;
    }
    case 5:
        func_00268358((s32)fields->work_4C.model->count, fields->work_4C.nodes);
        state->flags_08 &= ~4;
        break;
    case 3:
        func_00267FD0(state->value_10, (E06TransformInput *)fields->work_4C.model,
                      fields->work_4C.matrices);
        func_002682A4(fields->matrix_00, (E06HierarchyInput *)fields->work_4C.model,
                      fields->work_4C.matrices);
        func_00268400((s32)fields->work_4C.model->count, fields->work_4C.matrices,
                      (E06TripleNode **)fields->work_4C.nodes);
        if (state->flags_0A & 0x1000) {
            func_002677D0((s32)fields->work_4C.model->count,
                          (E06TripleNode **)fields->work_4C.nodes, state->value_0C);
        }
        break;
    case 4:
        if (fields->flags_4A & 2) {
            func_00268478((s32)fields->work_4C.model->count, fields->work_4C.matrices,
                          fields->value_40.as_float);
        }
        if (fields->work_4C.unk10) {
            if (fields->flags_4A & 4) {
                func_0026909C(state->value_10, fields->work_4C.model,
                              (E06Node **)fields->work_4C.nodes, fields->value_66, fields->value_6C);
            } else {
                func_00268F64(state->value_10, fields->work_4C.model, (E06Node **)fields->work_4C.nodes);
            }
        }
        if ((fields->flags_4A & 1) && fields->callback_70) {
            fields->callback_70(2, fields, (void *)state->value_10);
        }
        break;
    }
    return result;
}

void *func_00269798(s32 argument)
{
    bzero((void *)&g_func_00269470_flags, 0x18);
    g_func_00269470_value_3C = (void *)argument;
    return func_00262328((void *)func_00269470);
}

void *func_002697DC(s32 argument)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    g_func_00269470_value_3C = (void *)argument;
    *flags = 0x20;
    return func_00262328((void *)func_00269470);
}

void *func_00269834(s32 argument, void *callback)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    *flags = 1;
    g_func_00269470_value_3C = (void *)argument;
    g_func_00269470_callback = (Func00269470Callback)callback;
    return func_00262328((void *)func_00269470);
}

void *func_002698A0(s32 argument, void *callback)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    *flags = 0x21;
    g_func_00269470_value_3C = (void *)argument;
    g_func_00269470_callback = (Func00269470Callback)callback;
    return func_00262328((void *)func_00269470);
}

void *func_0026990C(s32 argument)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    *flags = 2;
    g_func_00269470_value_3C = (void *)argument;
    return func_00262328((void *)func_00269470);
}

void *func_00269964(s32 argument)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    *flags = 0x22;
    g_func_00269470_value_3C = (void *)argument;
    return func_00262328((void *)func_00269470);
}

static inline void set_model_values(u16 value_44, u32 value_48, u16 value_46, u32 value_4C)
{
    g_func_00269470_value_44 = value_44;
    g_func_00269470_value_48 = (void *)value_48;
    g_func_00269470_value_46 = value_46;
    g_func_00269470_value_4C = (void *)value_4C;
}

void *func_002699BC(s32 argument, u16 value_44, u32 value_48,
                   u16 value_46, u32 value_4C)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    *flags = 4;
    g_func_00269470_value_3C = (void *)argument;
    set_model_values(value_44, value_48, value_46, value_4C);
    return func_00262328((void *)func_00269470);
}

void *func_00269A64(s32 argument, u16 value_44, u32 value_48,
                   u16 value_46, u32 value_4C)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    *flags = 0x24;
    g_func_00269470_value_3C = (void *)argument;
    set_model_values(value_44, value_48, value_46, value_4C);
    return func_00262328((void *)func_00269470);
}

void *func_00269B0C(s32 argument, u16 value_44, u32 value_48,
                   u16 value_46, u32 value_4C, void *callback)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    *flags = 5;
    g_func_00269470_value_3C = (void *)argument;
    set_model_values(value_44, value_48, value_46, value_4C);
    g_func_00269470_callback = (Func00269470Callback)callback;
    return func_00262328((void *)func_00269470);
}

void *func_00269BC8(s32 argument, u16 value_44, u32 value_48,
                   u16 value_46, u32 value_4C, void *callback)
{
    g_func_00269470_value_3C = (void *)argument;
    g_func_00269470_flags = 0x25;
    set_model_values(value_44, value_48, value_46, value_4C);
    g_func_00269470_callback = (Func00269470Callback)callback;
    return func_00262328((void *)func_00269470);
}

void *func_00269C2C(s32 argument, u16 value_44, u32 value_48,
                   u16 value_46, u32 value_4C)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    *flags = 0x14;
    g_func_00269470_value_3C = (void *)argument;
    set_model_values(value_44, value_48, value_46, value_4C);
    return func_00262328((void *)func_00269470);
}

void *func_00269CD4(s32 argument, u16 value_44, u32 value_48,
                   u16 value_46, u32 value_4C)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    *flags = 0x34;
    g_func_00269470_value_3C = (void *)argument;
    set_model_values(value_44, value_48, value_46, value_4C);
    return func_00262328((void *)func_00269470);
}

void *func_00269D7C(s32 argument, u16 value_44, u32 value_48,
                   u16 value_46, u32 value_4C, void *callback)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    *flags = 0x15;
    g_func_00269470_value_3C = (void *)argument;
    set_model_values(value_44, value_48, value_46, value_4C);
    g_func_00269470_callback = (Func00269470Callback)callback;
    return func_00262328((void *)func_00269470);
}

void *func_00269E38(s32 argument, u16 value_44, u32 value_48,
                   u16 value_46, u32 value_4C, void *callback)
{
    volatile u16 *flags = &g_func_00269470_flags;

    bzero((void *)flags, 0x18);
    *flags = 0x35;
    g_func_00269470_value_3C = (void *)argument;
    set_model_values(value_44, value_48, value_46, value_4C);
    g_func_00269470_callback = (Func00269470Callback)callback;
    return func_00262328((void *)func_00269470);
}
