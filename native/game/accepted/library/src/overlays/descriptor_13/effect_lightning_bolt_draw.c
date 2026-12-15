/*
 * Build two textured strips for Lightning. func_00275850 emits four vertices
 * per segment, and the spell task controls the length and alpha of the bolt.
 */
#include "game/effect_presentation_p06_internal.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/effect_presentation_p06.h"
#include "game/resource_dispatcher_types.h"

typedef float f32;

typedef struct P06Coordinate75850 { s16 value_00, value_02, value_04; } P06Coordinate75850;

typedef struct P06Record75850 {
    u16 value_00, value_02, value_04;
    u16 value_06[37];
} P06Record75850;

typedef struct P06State75850 {
    u8 unknown_00[0xA];
    s16 value_0A;
    P06Record75850 *value_0C;
} P06State75850;

typedef struct P06State75AF8 {
    u32 value_00;
    void *value_04;
    u16 value_08;
    s16 value_0A;
    u8 unknown_0C[5];
    u8 value_11;
} P06State75AF8;

typedef struct P06IntegerVector75DC4 {
    s32 value_00;
    s32 value_04, value_08, value_0C;
} P06IntegerVector75DC4;

typedef struct P06State75E68 {
    u8 unknown_00[0x1C];
    void *value_1C;
    u16 value_20;
    s16 value_22;
    s32 value_24;
    s16 value_28;
} P06State75E68;

typedef struct P06State75EB0 {
    u8 unknown_00[0x1C];
    void *value_1C;
} P06State75EB0;

typedef struct P06Draw75EE0 { u8 unknown_00[8]; u16 value_08; } P06Draw75EE0;

typedef struct P06State75EE0 { u8 unknown_00[0x18]; P06Draw75EE0 draw; } P06State75EE0;

extern CombatDrawVertex *D_80197178;
extern CombatDrawCommand D_80225620[];
extern DispatchMatrix *D_801969B0;

void guTranslateF(f32 mf[4][4], f32 x, f32 y, f32 z);
void guMtxF2L(f32 mf[4][4], void *m);

/* Commit the next cursor after XYZ. Keep color stores through the global
 * cursor because their byte writes may alias it. A plain block preserves the
 * retail allocation. Do/while (0) wrappers change the old compiler loop weights. */
#define P06_VERTEX(at, step, vx, vy, vz, vs, vt) { \
    CombatDrawVertex *vertex = (at); \
    vertex->x = (vx); \
    vertex->y = (vy); \
    vertex->field_04 = (vz); \
    if (step) D_80197178 = vertex; \
    vertex->field_06 = 0; \
    vertex->u = (vs); \
    vertex->v = (vt); \
    D_80197178->field_0C[0] = 255; \
    D_80197178->field_0C[1] = 255; \
    D_80197178->field_0C[2] = 255; \
    D_80197178->field_0C[3] = 255; \
}

CombatDrawVertex *func_00275850(P06State75850 *state, s16 recordIndex)
{
    s32 selected = recordIndex;
    P06Record75850 *records = state->value_0C;
    s32 offset = selected * 80;
    s16 width = *(u16 *)(offset + (u32)records + 2);
    s16 index = 0;
    CombatDrawVertex *first = D_80197178;
    u16 half = width / 2;
    s16 *positions;

    offset += 6;
    positions = (s16 *)((u32)records + offset);

    while (index < state->value_0A * 3) {
        P06Coordinate75850 *previous;
        s32 startU, startV, endU, endV;
        s32 direction = positions[(s16)index + 3] > positions[(s16)index] ? -1 : 1;

        if (direction == 1) {
            startU = 0;
            startV = 0;
            endU = 15;
            endV = 23;
        } else {
            startU = 15;
            startV = 23;
            endU = 0;
            endV = 0;
        }
        index += 3;
        {
            CombatDrawVertex *output = D_80197178;
            P06Coordinate75850 *current = (P06Coordinate75850 *)((s16)index * 2 + (u32)positions);
            P06_VERTEX(output, 0, current->value_00, current->value_02 + 2,
                       current->value_04 - half, startU << 7, startV << 7);
            P06_VERTEX(D_80197178 + 1, 1, current->value_00, current->value_02 - 2,
                       current->value_04 + half, endU << 7,
                       (previous = (P06Coordinate75850 *)((s16)(index -= 3) * 2 + (u32)positions), startV << 7));
        }
        P06_VERTEX(D_80197178 + 1, 1, previous->value_00, previous->value_02 - 2,
                   previous->value_04 + half, endU << 7, endV << 7);
        P06_VERTEX(D_80197178 + 1, 1, previous->value_00, previous->value_02 + 2,
                   previous->value_04 - half, startU << 7, endV << 7);
        D_80197178++;
        index += 3;
    }
    return first;
}

#undef P06_VERTEX

#define P06_PAIR COMBAT_DRAW_PAIR

void func_00275AF8(P06State75AF8 *state, CombatDrawVertex *vertices)
{
    s16 index;

    if (state->value_04 != 0) {
        P06_PAIR(0xFD180000, (u32)state->value_04);
        P06_PAIR(0xF5180000, 0x07000000);
        P06_PAIR(0xE6000000, 0);
        P06_PAIR(0xF3000000, 0x0717F100);
        P06_PAIR(0xE7000000, 0);
        P06_PAIR(0xF5180800, 0);
        P06_PAIR(0xF2000000, 0x0003C05C);
        P06_PAIR(0xFA000000, 0xFFFFFF00 | state->value_11);
        P06_PAIR(0xE6000000, 0);
        for (index = 0; index < state->value_0A * 4; index += 4) {
            P06_PAIR(0x01004008, (u32)&vertices[index]);
            P06_PAIR(0x06000204, 0x00000406);
        }
    }
}

#undef P06_PAIR

void func_00275C98(u8 *o) {
    f32 m[4][4];
    CombatDrawCommand *g;
    guTranslateF(m, 0.0f, 0.0f, 0.0f);
    guMtxF2L(m, D_801969B0);
    g = g_display_list_cursor++;
    g->first = 0xDA380000;
    g->second = (u32)D_801969B0++;
    g = g_display_list_cursor++;
    g->first = 0xDE000000;
    g->second = (u32)D_80225620;
    func_00275AF8((struct P06State75AF8 *)o, func_00275850((struct P06State75850 *)o, 0));
    func_00275AF8((struct P06State75AF8 *)o, func_00275850((struct P06State75850 *)o, 1));
    g = g_display_list_cursor++;
    g->first = 0xD8380002;
    g->second = 0x40;
}

void func_00275D8C(void *state, int value)
{
    P06State75E68 *fields = state;

    if (fields->value_24 == 0) {
        fields->value_24 = value;
    }
}

void func_00275DA0(void *state, float value)
{
    P06State75E68 *fields = state;

    fields->value_28 = (s16)(s32)value;
}

void func_00275DBC(void *state, short value)
{
    P06State75E68 *fields = state;

    fields->value_22 = value;
}

void func_00275DC4(P06IntegerVector75DC4 *output, float *first, float *second)
{
    if (first[0] < second[0]) {
        second = first;
    }
    output->value_04 = second[0] * 30.0f + 9000.0f;
    output->value_08 = second[1] * 30.0f + 9000.0f;
    output->value_0C = second[2] * 30.0f + 9000.0f;
}

void func_00275E3C(void *state)
{
    P06State75E68 *fields = state;

    fields->value_20 |= 1;
}

void func_00275E4C(void *state)
{
    P06State75E68 *fields = state;

    fields->value_20 &= 0xFFFE;
}

int func_00275E5C(void *state)
{
    P06State75E68 *fields = state;

    return fields->value_20 & 1;
}

void func_00275E68(P06State75E68 *state)
{
    state->value_28 = 0;
    state->value_1C = 0;
    state->value_24 = 0;
    state->value_22 = 0;
    /* Preserve the observed halfword read and XOR reset. A plain zero store
     * drops the retail read. The same reset form occurs in func_0027F75C. */
    state->value_20 ^= state->value_20;
    state->value_1C = func_00261560(4);
}

void func_00275EB0(P06State75EB0 *state)
{
    if (state->value_1C != 0) {
        func_00260C24(state->value_1C);
    }
}

void func_00275ED8(void)
{
}

s32 func_00275EE0(P06State75EE0 *state)
{
    float matrix[4][4];
    /* A label-address exit keeps the two return paths in retail order in the
     * pinned compiler. Direct conditional returns move the inactive return
     * ahead of the drawing body. The indirect exit folds to the same branch. */
    void *inactiveExit = &&disabled;
    P06Draw75EE0 *draw = &state->draw;

    if (!(draw->value_08 & 1)) {
        goto *inactiveExit;
    }
    {
        /* Keep the actual zero argument words while preserving the float ABI. */
        union { s32 bits; float value; } zero;
        zero.bits = 0;
        guTranslateF(matrix, zero.value, zero.value, zero.value);
        guMtxF2L(matrix, D_801969B0);
        COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0++);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80225620);
        func_00275AF8((struct P06State75AF8 *)(draw), func_00275850((struct P06State75850 *)(draw), 0));
        func_00275AF8((struct P06State75AF8 *)(draw), func_00275850((struct P06State75850 *)(draw), 1));
        COMBAT_DRAW_PAIR(0xD8380002, 0x40);
        return 0;
    }
disabled:
    return 0;
}
