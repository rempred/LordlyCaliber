#include "game/resource_dispatcher_types.h"
#include "game/combat_draw_commands.h"

typedef struct {
    DispatchMatrix matrix;
    DispatchMatrix *history[3];
    u8 *image;
    u8 fields50[0x820 - 0x50], opacity[3], field823;
    s32 next, elapsed, duration;
    u8 fields830[11], reversed, mode, alpha;
} DispatchImages;

extern DispatchImages *D_8022A970;
extern DispatchMatrix *D_801969B0;
extern void *D_80197178;
extern u8 D_8022A9F0[];
extern void memcpy_aligned(void *dst, void *src, s32 bytes);
extern void func_001FA714(u8 *image, s16 x, s16 y, s16 size, void *commands, void *matrices, void *vertices);
extern void func_0029A930(s16 layer, u8 front);
extern void func_002B555C(void);
extern void guScale(void *matrix, float x, float y, float z);

#define PIPE_SYNC() COMBAT_DRAW_PAIR(0xE7000000, 0)
#define POP_MATRIX() COMBAT_DRAW_PAIR(0xD8380002, 64)
#define WHITE(alpha) COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | (alpha))
#define LOAD_MATRIX() COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0++)
#define COMBINE_HISTORY() COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF67B)
typedef struct { u8 fields[3], size; u16 width, height; } ImageHeader;
static __inline__ void draw_image(u8 *data)
{
    ImageHeader *image = (ImageHeader *)data;
    func_001FA714(data, -(s32)image->width / 2, -(s32)image->height / 2,
                  image->size, &D_800E9BA0, &D_801969B0, &D_80197178);
}

s32 func_002B2868(u8 *image)
{
    s32 index;
    if (!D_8022A970) return 0;
    PIPE_SYNC();
    if (D_8022A970->next > 0 && !D_8022A970->reversed) {
        PIPE_SYNC();
        COMBINE_HISTORY();
        PIPE_SYNC();
        for (index = 0; index < D_8022A970->next; index++) {

            if (index >= D_8022A970->next - 3 && D_8022A970->history[index % 3]) {
                PIPE_SYNC();
                WHITE(D_8022A970->opacity[index % 3]);
                PIPE_SYNC();
                memcpy_aligned(D_801969B0, D_8022A970->history[index % 3], 64);
                PIPE_SYNC();
                LOAD_MATRIX();
                PIPE_SYNC();
                draw_image(image);
                PIPE_SYNC();
                POP_MATRIX();
                PIPE_SYNC();
            }
        }
    }
    PIPE_SYNC();
    WHITE(255);
    PIPE_SYNC();

    if (D_8022A970->duration > 0) {
        s32 opacity;
        if (D_8022A970->reversed) opacity = (255 - D_8022A970->alpha) * (D_8022A970->duration - D_8022A970->elapsed) / D_8022A970->duration + D_8022A970->alpha;
        else opacity = (255 - D_8022A970->alpha) * D_8022A970->elapsed / D_8022A970->duration + D_8022A970->alpha;
        PIPE_SYNC();
        WHITE(opacity);
        PIPE_SYNC();
    } else if (D_8022A970->duration == -1 && D_8022A970->reversed) {
        PIPE_SYNC();
        WHITE(D_8022A970->alpha);
        PIPE_SYNC();
    }
    memcpy_aligned(D_801969B0, D_8022A970, 64);
    PIPE_SYNC();
    LOAD_MATRIX();
    PIPE_SYNC();
    WHITE(1);
    PIPE_SYNC();
    COMBAT_DRAW_PAIR(0xFCFFE7FF, 0xFFCCF279);
    PIPE_SYNC();
    PIPE_SYNC();
    if (D_8022A970->image == image) {
        PIPE_SYNC();
        guScale(D_801969B0, 2.0f, 2.0f, 2.0f);
        PIPE_SYNC();
        LOAD_MATRIX();
        PIPE_SYNC();
        draw_image(image);
        PIPE_SYNC();
        POP_MATRIX();
        PIPE_SYNC();
    } else {
        PIPE_SYNC();
        draw_image(image);
        PIPE_SYNC();
    }
    PIPE_SYNC();
    WHITE(255);
    PIPE_SYNC();
    COMBINE_HISTORY();

    if (D_8022A970->next > 0 && D_8022A970->reversed) {
        for (index = D_8022A970->next; index >= 0; index--) {

            if (index == D_8022A970->next - 4) break;
            if (D_8022A970->history[index % 3]) {
                PIPE_SYNC();
                POP_MATRIX();
                PIPE_SYNC();
                WHITE(D_8022A970->opacity[index % 3]);
                memcpy_aligned(D_801969B0, D_8022A970->history[index % 3], 64);
                PIPE_SYNC();
                LOAD_MATRIX();
                PIPE_SYNC();
                draw_image(image);
            }
        }
    }
    PIPE_SYNC();
    POP_MATRIX();
    PIPE_SYNC();
    func_0029A930(1, 1);
    PIPE_SYNC();
    memcpy_aligned(D_801969B0, D_8022A970, 64);
    PIPE_SYNC();
    LOAD_MATRIX();
    PIPE_SYNC();
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A9F0);
    PIPE_SYNC();
    func_002B555C();
    PIPE_SYNC();
    POP_MATRIX();
    return 0;
}
