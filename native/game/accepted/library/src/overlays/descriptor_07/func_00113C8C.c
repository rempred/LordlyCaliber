/*
 * Build the stage map selection ring from 32 textured quads.
 * Place and fade it along the selected MapUnit's heading or repeat
 * the draw for each occupied LegionRecord slot.
 */
#include "common/types.h"
#include "common/syncprintf.h"
#include "common/matrix_float.h"
#include "game/army_records.h"
#include "game/character_display_records.h"
#include "game/combat_draw_commands.h"
#include "game/stage_map_ring.h"
#include "game/unit_record_lookup.h"

typedef struct RingVertex {
    u16 x, y, z, flag;
    s16 s, t;
    s8 nx, ny, nz;
    u8 alpha;
} RingVertex;

typedef struct MatrixBuffers {
    void *field_00[2];
    u8 (*matrices)[64];
} MatrixBuffers;

extern void *D_801F0CAC;
extern int D_801F3658;
extern float D_801F39A4, D_801F3A38, D_801EAC58, D_801EB2F0[];
extern u16 D_801EB928[];
extern u8 D_801EC130[];
extern CombatDrawCommand D_801EABF0[], D_801EAC40[];
extern u16 D_800C4BCA, D_800E79E0, D_800C4BE4;
extern MatrixBuffers *g_active_frame_buffers;
extern const char rodata_00142A50[];
/* Fade coefficients are stored twice in the overlay, once per draw path. */
extern const double D_801EE350, D_801EE358, D_801EE360, D_801EE368, D_801EE370;
extern const double D_801EE378, D_801EE380, D_801EE388, D_801EE390, D_801EE398;

float func_00020bf0(float angle);
float sinf(float angle);
void guTranslateF(float matrix[4][4], float x, float y, float z);
void guScaleF(float matrix[4][4], float x, float y, float z);
void guMtxCatF(float left[4][4], float right[4][4], float result[4][4]);
void guMtxF2L(float matrix[4][4], void *fixed);
int map_unit_index_below_limit_or_minus_one(int index);

/* KMC splits the unsigned conversion at 2^31. The signed low path also
 * gives negative coordinates a defined conversion before narrowing. */
#define STORE_COORD(dest, expr) { \
    float value = (expr); \
    u32 bits; \
    if (!(value >= 2147483648.0f)) { \
        bits = (s32)value; \
    } else { \
        bits = (s32)(value - 2147483648.0f); \
        bits |= 0x80000000u; \
    } \
    (dest) = bits; \
}

#define VERTICES ((RingVertex *)D_801F0CAC)
/* Capture the destination before calling either trigonometric routine. */
#define QUAD_BASE(i) ((RingVertex *)((i) * (4 * sizeof(RingVertex)) + (u32)D_801F0CAC))

#define RING_VERTEX(corner, angle, radius, normal, tex_s, tex_t, opacity) { \
    RingVertex *position_x, *position_z, *normal_x, *normal_z; \
    if (D_800E79E0 >= D_800C4BCA) { \
        func_00023940(rodata_00142A50, D_800E79E0); \
        for (;;) { } \
    } \
    position_x = QUAD_BASE(segment) + (corner); \
    STORE_COORD(position_x->x, func_00020bf0(angle) * 1000.0f * (radius)); \
    VERTICES[segment * 4 + (corner)].y = 0; \
    position_z = QUAD_BASE(segment) + (corner); \
    STORE_COORD(position_z->z, sinf(angle) * -1000.0f * (radius)); \
    VERTICES[segment * 4 + (corner)].flag = 0; \
    VERTICES[segment * 4 + (corner)].s = (tex_s); \
    VERTICES[segment * 4 + (corner)].t = (tex_t); \
    normal_x = QUAD_BASE(segment); \
    normal_x[(corner)].nx = (s32)(func_00020bf0(angle) * (normal)); \
    VERTICES[segment * 4 + (corner)].ny = 0; \
    normal_z = QUAD_BASE(segment); \
    normal_z[(corner)].nz = (s32)(sinf(angle) * (normal)); \
    VERTICES[segment * 4 + (corner)].alpha = (opacity); \
}

#define UNIT_X(unit) ((unit)->pos[0])
#define UNIT_Z(unit) ((unit)->pos[2])
#define UNIT_HEADING(unit) ((unit)->angle)

#define DRAW_RING(unit, bias, inner, range, one, max_alpha) { \
    float reach_x, reach_z; \
    int alpha; \
    func_00028900(rotation, D_801EAC58, 0.0f, 1.0f, 0.0f); \
    reach_x = D_801F3A38 * 1.5f; \
    center_x = UNIT_X(unit) + reach_x * func_00020bf0(UNIT_HEADING(unit) * 6.2831855f); \
    reach_z = D_801F3A38 * 1.5f; \
    target_z = UNIT_Z(unit) - reach_z * sinf(UNIT_HEADING(unit) * 6.2831855f); \
    center_x = UNIT_X(unit) + (center_x - UNIT_X(unit)) * (D_801F39A4 - 0.05f) / 1.45f; \
    center_z = UNIT_Z(unit) + (target_z - UNIT_Z(unit)) * (D_801F39A4 - 0.05f) / 1.45f; \
    guTranslateF(transform, center_x, 0.0f, center_z); \
    guMtxCatF(rotation, transform, transform); \
    scale = D_801F3A38 * D_801EB2F0[selected->unit_kind] / D_801F39A4 * (D_801F39A4 / 1.45f); \
    guScaleF(scaling, scale * 0.001f, 1.0f, scale * 0.001f); \
    guMtxCatF(scaling, transform, transform); \
    guMtxF2L(transform, g_active_frame_buffers->matrices[D_800C4BE4]); \
    COMBAT_DRAW_PAIR(0xDA380003, (u32)g_active_frame_buffers->matrices[D_800C4BE4++] - 0x80000000u); \
    alpha = ((one) - ((D_801F39A4 - (bias)) - (inner)) / (range)) * (max_alpha); \
    if (alpha < 0) { \
        alpha = 0; \
    } else if (alpha > 255) { \
        alpha = 255; \
    } \
    COMBAT_DRAW_PAIR(0xFB000000, alpha & 255); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    for (segment = 0; segment < 32; ++segment) { \
        COMBAT_DRAW_PAIR(0x01004008, (u32)QUAD_BASE(segment)); \
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EAC40); \
    } \
}

void func_00113C8C(void)
{
    float transform[4][4], rotation[4][4], scaling[4][4];
    MapUnit *selected = g_map_unit_ptrs[D_801F3658];
    int segment, slot;
    float center_x, center_z, target_z;
    float scale;

    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801EB928);
    COMBAT_DRAW_PAIR(0xF5100000, 0x07094250);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF100);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5101000, 0x00094250);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0007C07C);
    COMBAT_DRAW_PAIR(0xFD900000, (u32)D_801EC130);
    COMBAT_DRAW_PAIR(0xF5900100, 0x07094250);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x071FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5880900, 0x01094250);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0107C07C);

    /* Four vertices form one strip segment between the two radii. */
    for (segment = 0; segment < 32; ++segment) {
        float next_angle = (segment + 1) * 11.25f * 6.283185307179586 / 360.0;
        float angle = segment * 11.25f * 6.283185307179586 / 360.0;
        RING_VERTEX(0, next_angle, D_801F39A4, 255.0f, 0, 0, 0);
        RING_VERTEX(1, next_angle, D_801F39A4 - 0.05f, -255.0f, 0, 0x7C0, 128);
        RING_VERTEX(2, angle, D_801F39A4 - 0.05f, -255.0f, 0x7C0, 0x7C0, 128);
        RING_VERTEX(3, angle, D_801F39A4, 255.0f, 0x7C0, 0, 0);
    }

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EABF0);
    if (!(selected->flags & 0x40)) {
        DRAW_RING(selected, D_801EE350, D_801EE358, D_801EE360, D_801EE368, D_801EE370);
    } else {
        LegionRecord *group = &g_legion_records[func_0012E968(selected)];
        for (slot = 0; slot < 5; ++slot) {
            /* KMC retains the row pointer as the left address operand. */
            u8 member_index = *(u8 *)((u32)group + slot + 2);
            if (member_index != 255) {
                MapUnit *member = g_map_unit_ptrs[map_unit_index_below_limit_or_minus_one(member_index)];
                DRAW_RING(member, D_801EE378, D_801EE380, D_801EE388, D_801EE390, D_801EE398);
            }
        }
    }
}
