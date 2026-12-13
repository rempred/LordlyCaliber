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

typedef struct { Frame *frames; s32 count; } Sequence;

extern u16 gCardMatrixCount;
extern u8 *D_801B3E20;
extern Sequence D_801B4914[];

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
        if (++sprite->frame >= D_801B4914[sprite->sequence].count) {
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
