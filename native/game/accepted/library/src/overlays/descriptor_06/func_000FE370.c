#include "game/ovl06_texture.h"
#include "common/types.h"
#include "game/combat_draw_commands.h"

typedef float f32;
typedef struct {
    void *p0;
    void *p1;
    u8 (*mtx)[0x40];
} FbSetFA5;
extern FbSetFA5 *g_active_frame_buffers;
extern u16 gCardMatrixCount;
extern u8 *D_801B3E20;

void guMtxF2L(f32 matrix[4][4], void *packed);
void guTranslateF(f32 matrix[4][4], f32 x, f32 y, f32 z);

typedef struct {
    u16 state;
    u8 unk02[2];
    f32 x;
    f32 y;
    u8 unk0C;
    u8 alpha;
    u8 unk0E[8];
    s16 timer;
    u16 frame;
} SparkFA5;
typedef struct {
    s16 image, duration, x, offset;
} SparkFrame;
extern SparkFrame D_801B4994[];

void func_000FE370(SparkFA5 *sprite)
{
    f32 matrix[4][4];
    void *image;

    if (!sprite->state)
        return;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x4041C8);
    COMBAT_DRAW_PAIR(0xFCFF97FF, 0xFF2CFE7F);
    COMBAT_DRAW_PAIR(0xFA000000, sprite->alpha);
    if (--sprite->timer == 0) {
        if (++sprite->frame >= 7)
            sprite->frame = 0;
        sprite->timer = D_801B4994[(s16)sprite->frame].duration;
    }
    guTranslateF(matrix, sprite->x + D_801B4994[(s16)sprite->frame].offset, sprite->y, 0.0f);
    guMtxF2L(matrix, g_active_frame_buffers->mtx[gCardMatrixCount]);
    COMBAT_DRAW_PAIR(0xDA380000, (u32)g_active_frame_buffers->mtx[gCardMatrixCount]);
    gCardMatrixCount++;
    switch (D_801B4994[(s16)sprite->frame].image) {
    case 0: image = ((void **)D_801B3E20)[0x74]; break;
    case 1: image = ((void **)D_801B3E20)[0x75]; break;
    case 2: image = ((void **)D_801B3E20)[0x76]; break;
    case 3: image = ((void **)D_801B3E20)[0x77]; break;
    case 4: image = ((void **)D_801B3E20)[0x78]; break;
    default: for (;;) {}
    }
    func_000fcd70(image, D_801B4994[(s16)sprite->frame].x, 0);
    COMBAT_DRAW_PAIR(0xD8380002, 0x40);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
