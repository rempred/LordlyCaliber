/*
 * Draw a positioned SpriteFA5 with its current alpha in the prologue.
 * Initialize animated effects and set their fade timing for the script.
 */
#include "game/boot_display_frame_buffers.h"
#include "game/ovl06_scene_calls.h"
#include "game/ovl06_ribbon.h"
#include "game/ovl06_texture.h"
#include "game/rdp_setup_displaylist.h"

typedef float f32;

typedef struct {
    u16 state;
    u8 unk_02[2];
    f32 x, y;
    s16 field_0C, field_0E, field_10, field_12, field_14;
    s16 field_16, field_18, field_1A;
} EffectFA5;

typedef struct {
    u16 state;
    u8 unk02[2];
    f32 x;
    f32 y;
    void *model;
    s16 alpha;
} SpriteFA5;

extern Gfx *gTitleCardDisplayListCursor;
extern u16 gCardMatrixCount;

void guMtxF2L(f32 matrix[4][4], void *m);
void guTranslateF(f32 matrix[4][4], f32 x, f32 y, f32 z);
s32 rand(void);

void func_000FDD24(SpriteFA5 *sprite) {
    f32 matrix[4][4];
    if (sprite->state != 0) {
        {
            Gfx *command = gTitleCardDisplayListCursor++;
            command->w0 = 0xE7000000;
            command->w1 = 0;
        }
        {
            Gfx *command = gTitleCardDisplayListCursor++;
            command->w0 = 0xE200001C;
            command->w1 = 0x4041C8;
        }
        {
            Gfx *command = gTitleCardDisplayListCursor++;
            command->w0 = 0xFCFF97FF;
            command->w1 = 0xFF2CFE7F;
        }
        {
            Gfx *command = gTitleCardDisplayListCursor++;
            command->w0 = 0xFA000000;
            command->w1 = (u8)sprite->alpha;
        }
        guTranslateF(matrix, sprite->x, sprite->y, 0.0f);
        guMtxF2L(matrix, g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix);
        gTitleCardDisplayListCursor->w0 = 0xDA380000;
        gTitleCardDisplayListCursor->w1 = (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix;
        gCardMatrixCount++;
        gTitleCardDisplayListCursor++;
        func_000fcd70(sprite->model, 0, 0);
        {
            Gfx *command = gTitleCardDisplayListCursor++;
            command->w0 = 0xD8380002;
            command->w1 = 0x40;
        }
    }
}

void func_000FDE88(u8 *record, float x, float y)
{
    s32 pad[4]; /* KMC reserves these four words below the saved registers. */
    EffectFA5 *effect = (EffectFA5 *)record;

    effect->field_14 = 0xFF;
    effect->field_12 = 0xFF;
    effect->field_0C = 0xFF;
    effect->state = 1;
    effect->x = x;
    effect->y = y;
    effect->field_10 = 0;
    effect->field_0E = 0;
    effect->field_18 = 10;
    rand();
    rand();
    effect->field_16 = rand() & 0xF;
    effect->field_1A = 0;
}

void func_000FDEF8(void *record, signed short value_10, signed short value_12, signed short value_14)
{
    EffectFA5 *effect = record;

    effect->field_0E = 0;
    effect->field_10 = value_10;
    effect->field_12 = value_12;
    effect->field_14 = value_14;
}

const double D_801B4C58 = 1.0;

const double D_801B4C60 = 180.0;

const double D_801B4C68 = 3.141592653589793;

const double D_801B4C70 = 1.5707963267948966;

const RibbonTipSizes D_801B4C78 = { { 7, 9, 11, 13, 15 } };

const double D_801B4C88 = 1.5707963267948966;

const double D_801B4C90 = 2.5;

static const u32 s_pad4C98[2] = { 0 };
