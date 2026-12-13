/*
 * Stage map clash transition
 *
 * Ovl17F9C0Ctx holds the saved Camera, framebuffer address, timer and fade controls.
 * sceneState selects setup (0), fragment drawing (4) or cleanup (1). The map polls
 * stage_map_update_clash_transition until the camera has been restored.
 *
 * To change the duration, check both stage_map_advance_clash_transition and the inline
 * update func_802175B0_ovl_17F9C0. The timer ends the effect independently of alpha.
 * Keep each fragment's tile count aligned with its texture and display list entries.
 */

#include "common/matrix_float.h"
#include "game/boot_display_frame_buffers.h"
#include "game/camera_f63_view.h"
#include "game/ovl04_window_records.h"
#include "game/scenario_17f9c0.h"
#include "game/sound_channel_services.h"

/* === Fragment data and transition state === */

typedef struct {
    s16 x, y, start;
} TileVector;

typedef float f32;

typedef signed long long s64;

typedef union {
    s32 m[4][4];
    s64 force_structure_alignment;
} Mtx;

extern const double D_8021E100;
extern const double D_8021E108;
extern const double D_8021E110;
extern const double D_8021E118;
/* The first table supplies base XY. The second supplies XY motion and start time. */
extern TileVector D_8021AC58[];
extern TileVector D_8021AD50[];
extern CombatDrawCommand *gTitleCardDisplayListCursor;

extern u16 gCardMatrixCount;
extern u16 D_800C4C24;
extern u16 D_800E7A0E;
extern u8 D_8021ABC0[];
extern u8 D_8021ABE8[];

/* D_8021AE48 starts four bytes before the first owned row. */
static u8 tileIndexTail[136] = {
    10, 0, 1, 6, 0, 5, 6, 10, 11, 5, 10, 15,
    15, 20, 25, 20, 21, 25, 26, 25, 30, 35, 35, 36,
    26, 30, 31, 35, 36, 26, 31, 21, 26, 27, 31, 32,
    31, 32, 36, 37, 32, 37, 38, 28, 33, 34, 38, 39,
    29, 34, 39, 19, 24, 29, 34, 23, 28, 33, 27, 28,
    32, 33, 37, 38, 21, 22, 26, 27, 18, 22, 23, 11,
    15, 16, 21, 10, 16, 21, 11, 12, 16, 17, 21, 22,
    1, 2, 6, 7, 11, 12, 16, 1, 2, 6, 2, 3,
    7, 8, 12, 2, 3, 3, 8, 13, 7, 8, 12, 13,
    12, 12, 13, 17, 17, 18, 13, 18, 18, 19, 23, 24,
    19, 24, 29, 9, 14, 19, 8, 9, 13, 14, 18, 19,
    4, 9, 3, 4,
};
/* These 41 counts partition 140 entries in both D_8021AE48 and D_8021DE98. */
static u8 D_8021AED4[41] = {
    2, 3, 3, 5, 3, 3, 4, 3, 2, 5, 2, 1,
    4, 4, 3, 5, 3, 4, 3, 6, 4, 3, 5, 2,
    6, 7, 3, 5, 2, 3, 4, 1, 3, 2, 2, 4,
    3, 3, 6, 2, 2,
};
static Ovl17F9C0Ctx *sceneContext = 0;
static u8 sceneState = 0;
static u8 padAF08[8] = { 0 };

extern u8 D_8021AE48[];
extern CombatDrawCommand *D_8021DE98[];
extern SoundChannel D_800EB290;
extern SoundChannel g_func_0015DF10_default;
extern u8 D_801F365D;
extern u8 g_scenario_resource_containers[];
extern s32 D_801F3620;

void guScaleF(float matrix[4][4], float x, float y, float z);
void guMtxCatF(float first[4][4], float second[4][4], float output[4][4]);
void guTranslateF(float matrix[4][4], float x, float y, float z);
void func_000225d0(void *m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);
void func_000210c0(void *m, f32 xEye, f32 yEye, f32 zEye, f32 xAt, f32 yAt, f32 zAt, f32 xUp, f32 yUp, f32 zUp);
void guMtxF2L(f32 mf[4][4], Mtx *m);
void *resource_alloc(u32 bytes);
void *resource_free(void *pointer);
void *func_00001330(unsigned int size);
void *func_000016C4(void *p);
void D_801DFF50(void);
void D_801DFF80(void);
void D_8017BED4(void);

#define EMIT_PAIR(a, b) { \
    CombatDrawCommand *command = gTitleCardDisplayListCursor++; \
    command->first = (a); \
    command->second = (b); \
}

/* === Fade and fragment transforms === */

/*
 * Step the halfword at alphaPtr toward unk10 using unk14 as the divisor. Return 1 at
 * the target or on clamping, and 0 for a null pointer or an unfinished step. The
 * caller must supply a nonzero divisor.
 */
s32 stage_map_step_clash_transition_alpha(void)
{
    s16 *p = sceneContext->alphaPtr;
    s16 target = sceneContext->unk10;
    s32 frames = sceneContext->unk14;
    s16 d;
    s16 step;
    if (p == ((void *)0)) {
        return 0;
    }
    d = target - *p;
    if (d == 0) {
        return 1;
    }
    /*
     * Use the distance from 0 or 255 to the target for the whole ramp. Integer
     * division can produce a zero step for a large divisor.
     */
    if (d > 0) {
        step = target / frames;
    } else {
        step = -((255 - target) / frames);
    }
    *p += step;
    if (step < 0) {
        if (*p <= target) {
            *p = target;
            return 1;
        }
    } else if (*p >= target) {
        *p = target;
        return 1;
    }
    return 0;
}

/*
 * Write the transform for fragment index to matrix only in state 4. Before its start
 * time the fragment stays at its base position with a one pixel Y offset. Afterward
 * scale varies linearly and displacement grows with elapsed time squared.
 */
void stage_map_build_clash_fragment_matrix(float matrix[4][4], int index)
{
    float translation[4][4], rotation[4][4], scale[4][4];
    s16 tile = index;
    s16 elapsed, angle;
    int horizontal, vertical;
    float magnitude;
    float factor, distance;

    if (sceneState == 4) {
        elapsed = sceneContext->timer - D_8021AD50[tile].start;
        if (elapsed >= 0) {
            factor = D_8021E108 - elapsed * D_8021E100;
            guScaleF(scale, factor, factor, factor);
            angle = elapsed;
            /* Keep angle 90 intact. Only later values wrap modulo 90. */
            if (angle > 90) {
                angle %= 90;
            }
            vertical = D_8021AD50[tile].y;
            horizontal = D_8021AD50[tile].x;
            if (vertical < 0) {
                vertical = -vertical;
            }
            /*
             * Spin uses abs(dx) + abs(dy) + 4. The rotation axis is (dy, -dx, elapsed
             * * D_8021E110).
             */
            if (horizontal < 0) {
                magnitude = vertical - horizontal;
            } else {
                magnitude = vertical + horizontal;
            }
            func_00028900(rotation, angle * (magnitude + 4.0f), D_8021AD50[tile].y, -D_8021AD50[tile].x, elapsed * D_8021E110);
            guMtxCatF(scale, rotation, rotation);
            /*
             * Use the same quadratic distance factor for both axes and keep Z at -100.
             */
            distance = (float)elapsed * ((float)elapsed * D_8021E118);
            guTranslateF(translation, D_8021AC58[tile].x + D_8021AD50[tile].x * distance,
                         D_8021AC58[tile].y + D_8021AD50[tile].y * distance + 1.0f, -100.0f);
            guMtxCatF(rotation, translation, matrix);
        } else {
            guTranslateF(matrix, D_8021AC58[tile].x, D_8021AC58[tile].y + 1, -100.0f);
        }
    }
}

/* === Snapshot drawing === */

/* Center the camera on (160, 120) and emit the orthographic and view matrices. */
void stage_map_setup_clash_transition_camera(void)
{
    ((CamF63 *)D_8018F58C)->eye[0] = 160.0f;
    ((CamF63 *)D_8018F58C)->eye[1] = 120.0f;
    ((CamF63 *)D_8018F58C)->eye[2] = 60.0f;
    ((CamF63 *)D_8018F58C)->at[0] = 160.0f;
    ((CamF63 *)D_8018F58C)->at[1] = 120.0f;
    ((CamF63 *)D_8018F58C)->at[2] = 0.0f;
    ((CamF63 *)D_8018F58C)->up[0] = 0.0f;
    ((CamF63 *)D_8018F58C)->up[1] = 1.0f;
    ((CamF63 *)D_8018F58C)->up[2] = 0.0f;
    D_800E7A0E = gCardMatrixCount;
    func_000225d0(g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix, -160.0f, 160.0f, -120.0f, 120.0f, 1.0f, 2000.0f, 1.0f);
    EMIT_PAIR(0xDA380007, (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix - 0x80000000);
    D_800C4C24 = ++gCardMatrixCount;
    func_000210c0(g_active_frame_buffers->matrix_slots[D_800C4C24].matrix,
                  ((CamF63 *)D_8018F58C)->eye[0], ((CamF63 *)D_8018F58C)->eye[1], ((CamF63 *)D_8018F58C)->eye[2],
                  ((CamF63 *)D_8018F58C)->at[0], ((CamF63 *)D_8018F58C)->at[1], ((CamF63 *)D_8018F58C)->at[2],
                  ((CamF63 *)D_8018F58C)->up[0], ((CamF63 *)D_8018F58C)->up[1], ((CamF63 *)D_8018F58C)->up[2]);
    EMIT_PAIR(0xDA380005, (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount++].matrix - 0x80000000);
    EMIT_PAIR(0xDE000000, (u32)D_8021ABC0);
}

#define TILE_X(value) COMBAT_DRAW_FIELD((value) << 2, 12, 12)
#define TILE_Y(value) COMBAT_DRAW_FIELD((value) << 2, 0, 12)

/* Apply one matrix per fragment and draw its tiles from the shared snapshot. */
void stage_map_draw_clash_fragments(void)
{
    f32 matrix[4][4];
    s16 i;
    s16 j;
    s16 tile_index = 0;
    u8 tile;
    s32 column;
    s32 row;
    u16 uls;
    u16 ult;
    EMIT_PAIR(0xDE000000, (u32)D_8021ABE8);
    EMIT_PAIR(0xFB000000, 0xFFFFFF00 | (u8)sceneContext->alpha);
    for (i = 0; i < 41; i++) {
        stage_map_build_clash_fragment_matrix(matrix, i);
        guMtxF2L(matrix, (Mtx *)g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix);
        EMIT_PAIR(0xDA380003, (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount++].matrix - 0x80000000);
        /*
         * tile_index runs across all groups and pairs each tile with its display list.
         */
        for (j = 0; j < D_8021AED4[i]; j++) {
            EMIT_PAIR(0xE7000000, 0);
            tile = D_8021AE48[tile_index];
            /* Five columns of 64 pixels span the snapshot. Each load covers 32 rows. */
            column = tile % 5;
            row = tile / 5;
            uls = column * 64;
            ult = row * 32;
            EMIT_PAIR(0xFD10013F, (u32)sceneContext->arg);
            EMIT_PAIR(0xF5102000, 0x07094260);
            EMIT_PAIR(0xE6000000, 0);
            EMIT_PAIR(0xF4000000 | TILE_X(uls) | TILE_Y(ult),
                      0x07000000 | TILE_X(uls + 63) | TILE_Y(ult + 31));
            EMIT_PAIR(0xE7000000, 0);
            EMIT_PAIR(0xF5102000, 0x00094260);
            EMIT_PAIR(0xF2000000 | TILE_X(uls) | TILE_Y(ult),
                      TILE_X(uls + 63) | TILE_Y(ult + 31));
            EMIT_PAIR(0xF2000000, 0x000FC07C);
            EMIT_PAIR(0xDE000000, (u32)D_8021DE98[tile_index++]);
        }
    }
}

/* === Standalone transition operations === */

/*
 * Save the full 0x58 byte camera and use argument as the source image address. Start
 * the timer at zero and alpha at full opacity.
 */
void stage_map_init_clash_transition(s32 argument)
{
    sceneContext = resource_alloc(sizeof(*sceneContext));
    sceneContext->arg = argument;
    sceneContext->saved = resource_alloc(sizeof(Camera));
    *sceneContext->saved = *D_8018F58C;
    sceneContext->timer = 0;
    sceneContext->alpha = 255;
}

/*
 * Restore the saved camera and free the two allocations. The snapshot has its own
 * release path in the map update.
 */
void stage_map_free_clash_transition(void)
{
    *D_8018F58C = *sceneContext->saved;
    resource_free(sceneContext->saved);
    resource_free(sceneContext);
    sceneContext = 0;
    sceneState = 0;
}

/*
 * Play sound 0x288 on the first update. Dividing 255 by 38 gives a decrement of 6, so
 * alpha reaches zero on call 43. Calls 1 through 49 select state 4 and call 50 selects
 * cleanup.
 */
void stage_map_advance_clash_transition(void)
{
    Ovl17F9C0Ctx *state = sceneContext;
    if (state->timer == 0) {
        func_0003fb94(&D_800EB290, 0x288);
    }
    sceneContext->timer++;
    state->alphaPtr = &sceneContext->alpha;
    state->unk10 = 0;
    state->unk14 = 38;
    stage_map_step_clash_transition_alpha();
    if (sceneContext->timer >= 50) {
        sceneState = 1;
    } else {
        sceneState = 4;
    }
}

/* Set the transition camera before drawing the snapshot fragments. */
void stage_map_draw_clash_transition(void)
{
    stage_map_setup_clash_transition_camera();
    stage_map_draw_clash_fragments();
}

/* Return the transition state byte at 0x8021AF04. */
unsigned char stage_map_get_clash_transition_state(void)
{
    return *(unsigned char *)0x8021AF04;
}

/* === Polled map transition === */

/* Allocate the context for snapshot address arg and save the map camera. */
static inline void func_80217474_ovl_17F9C0(s32 arg)
{
    sceneContext = func_00001330(sizeof(Ovl17F9C0Ctx));
    sceneContext->arg = arg;
    sceneContext->saved = func_00001330(sizeof(Camera));
    *sceneContext->saved = *D_8018F58C;
    sceneContext->timer = 0;
    sceneContext->alpha = 0xFF;
}

/* Restore the camera before freeing its copy and resetting the state. */
static inline void func_8021751C_ovl_17F9C0(void)
{
    *D_8018F58C = *sceneContext->saved;
    func_000016C4(sceneContext->saved);
    func_000016C4(sceneContext);
    sceneContext = ((void *)0);
    sceneState = 0;
}

/*
 * Advance the polled transition with its own sound call, fade divisor and timer test.
 */
static inline void func_802175B0_ovl_17F9C0(void)
{
    Ovl17F9C0Ctx *ctx = sceneContext;
    if (ctx->timer == 0) {
        D_800EA604(&g_func_0015DF10_default, 0x288);
    }
    sceneContext->timer++;
    ctx->alphaPtr = &sceneContext->alpha;
    ctx->unk10 = 0;
    /* 0x26 is the same divisor of 38 used by the standalone update. */
    ctx->unk14 = 0x26;
    stage_map_step_clash_transition_alpha();
    if (sceneContext->timer < 50) {
        sceneState = 4;
    } else {
        sceneState = 1;
    }
}

/*
 * Lock the cursor and set bit 2 of the slot selected by resource 0x29. On entry
 * capture the framebuffer and immediately perform the first update. Return 0 while
 * drawing or 1 after restoring the camera and releasing the snapshot.
 */
s32 stage_map_update_clash_transition(void)
{
    s32 ret = 0;
    D_801F365D |= 1;
    g_state_slot_records[g_scenario_resource_containers[0x29]].unk8B |= 4;
    if (sceneState == 0) {
        D_801DFF50();
        D_8017BED4();
        func_80217474_ovl_17F9C0(D_801F3620);
    }
    func_802175B0_ovl_17F9C0();
    /* State 1 is consumed in this call. The next poll would start a new transition. */
    if (sceneState == 1) {
        func_8021751C_ovl_17F9C0();
        ret = 1;
        D_801DFF80();
    }
    return ret;
}
