/*
 * Advance and draw animated prologue sprites using D_801B4914.
 * Provide the spark frame table and initialize spark positions and fades.
 */
#include "common/types.h"
#include "game/boot_display_frame_buffers.h"
#include "game/combat_draw_commands.h"
#include "game/ovl06_scene_calls.h"
#include "game/ovl06_texture.h"

typedef float f32;

typedef struct {
    u16 state;
    u8 reserved02[2];
    f32 x, y;
    s16 alpha;
    s16 elapsed, duration, start, end;
    s16 sequence, timer, frame;
} AnimatedSprite;

typedef struct { s16 image, duration; } Frame;

typedef struct { const Frame *frames; s32 count; } Sequence;

extern u16 gCardMatrixCount;
extern u8 *const D_801B3E20;
const CombatDrawCommand D_801B4828[13] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9D0F9FA, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xE3001001, 0x00000000 },
    { 0xE3000F00, 0x00000000 },
    { 0xE2001E01, 0x00000001 },
    { 0xE3001A01, 0x00000030 },
    { 0xE3001201, 0x00003000 },
    { 0xD7000002, 0x80008000 },
    { 0xDF000000, 0x00000000 },
};

const u8 D_801B4890[4] = { 0, 1, 2, 2 };

const s32 D_801B4894[4] = { 4, 8, 16, 32 };

const s32 D_801B48A4[4] = { 4, 8, 16, 32 };

static const Frame s_frames4[4] = {
    { 0, 12 }, { 3, 3 }, { 2, 2 }, { 1, 2 },
};

static const Frame s_frames8[8] = {
    { 0, 6 }, { 3, 3 }, { 2, 3 }, { 1, 3 },
    { 0, 6 }, { 3, 2 }, { 2, 2 }, { 1, 2 },
};

static const Frame s_frames12[12] = {
    { 0, 1 }, { 3, 3 }, { 2, 2 }, { 1, 2 },
    { 0, 1 }, { 3, 3 }, { 2, 2 }, { 1, 2 },
    { 0, 1 }, { 3, 3 }, { 2, 2 }, { 1, 2 },
};

static const Sequence D_801B4914[16] = {
    { s_frames4, 4 }, { s_frames8, 8 }, { s_frames12, 12 }, { s_frames8, 8 },
    { s_frames4, 4 }, { s_frames12, 12 }, { s_frames12, 12 }, { s_frames8, 8 },
    { s_frames4, 4 }, { s_frames12, 12 }, { s_frames4, 4 }, { s_frames8, 8 },
    { s_frames4, 4 }, { s_frames12, 12 }, { s_frames8, 8 }, { s_frames4, 4 },
};

typedef struct {
    s16 image, duration, x, offset;
} SparkFrame;

const SparkFrame D_801B4994[7] = {
    { 0, 4, 0, 5 },
    { 4, 4, 1, 0 },
    { 1, 4, 0, 0 },
    { 2, 4, 1, 0 },
    { 3, 4, 0, 0 },
    { 4, 4, 0, 0 },
    { 1, 4, 1, 0 },
};

static const u32 s_pad49CC[1] = { 0 };

const CombatDrawCommand D_801B49D0[5] = {
    { 0xE7000000, 0x00000000 },
    { 0xE200001C, 0x005041C8 },
    { 0xFCFFC7FF, 0xFF8DFEFF },
    { 0xD9FFFFFF, 0x00200404 },
    { 0xDF000000, 0x00000000 },
};

static const u32 s_pad49F8[2] = { 0 };

void guMtxF2L(f32 matrix[4][4], void *packed);
void guTranslateF(f32 matrix[4][4], f32 x, f32 y, f32 z);
s32 rand(void);

void func_000FDFA0(void *record)
{
    AnimatedSprite *sprite = record;
    f32 matrix[4][4];
    void *image;
    u32 state_bits;

    state_bits = sprite->state;
    if (!state_bits)
        return;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x4041C8);
    COMBAT_DRAW_PAIR(0xFCFF97FF, 0xFF2CFE7F);
    COMBAT_DRAW_PAIR(0xFA000000, (u8)sprite->alpha);
    guTranslateF(matrix, sprite->x, sprite->y, 0.0f);
    guMtxF2L(matrix, g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix);
    COMBAT_DRAW_PAIR(0xDA380000, (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix);
    gCardMatrixCount++;
    image = 0;
    if (--sprite->timer == 0) {
        if (++sprite->frame >= ((Sequence *)D_801B4914)[sprite->sequence].count) {
            u32 high = rand();
            u32 middle = rand();
            u32 low = rand();
            state_bits = ((high << 18) & 0x0C000000u) | (middle << 15) | low;
            sprite->sequence = (state_bits >> 23) & 15;
            sprite->frame = 0;
        }
        sprite->timer = D_801B4914[sprite->sequence].frames[sprite->frame].duration;
    }
    switch (D_801B4914[sprite->sequence].frames[sprite->frame].image) {
    case 0: image = ((void **)D_801B3E20)[0x70]; break;
    case 1: image = ((void **)D_801B3E20)[0x71]; break;
    case 2: image = ((void **)D_801B3E20)[0x72]; break;
    case 3: image = ((void **)D_801B3E20)[0x73]; break;
    }
    func_000fcd70(image, 0, 0);
    COMBAT_DRAW_PAIR(0xD8380002, 0x40);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_000FE290(void *record, float x, float y)
{
    AnimatedSprite *sprite = record;

    sprite->sequence = 4;
    sprite->end = 0xFF;
    sprite->start = 0xFF;
    sprite->alpha = 0xFF;
    sprite->timer = 0;
    sprite->duration = 0;
    sprite->elapsed = 0;
    sprite->x = x;
    sprite->y = y;
    sprite->state = 1;
}

void func_000FE2C8(void *record, s16 duration, s16 start, s16 end)
{
    AnimatedSprite *sprite = record;

    sprite->elapsed = 0;
    sprite->duration = duration;
    sprite->start = start;
    sprite->end = end;
}

static u32 s_pad4C54[1] = { 0 };
