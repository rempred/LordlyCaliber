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

extern DispatchImages *g_cutscene_dispatch_state;
extern DispatchMatrix *D_801969B0;
extern void *D_80197178;
extern u8 D_8022A9F0[];
#include "game/boot_memory_copy.h"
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
                  image->size, &g_display_list_cursor, &D_801969B0, &D_80197178);
}

s32 func_002B2868(u8 *image)
{
    s32 index;
    if (!g_cutscene_dispatch_state) return 0;
    PIPE_SYNC();
    if (g_cutscene_dispatch_state->next > 0 && !g_cutscene_dispatch_state->reversed) {
        PIPE_SYNC();
        COMBINE_HISTORY();
        PIPE_SYNC();
        for (index = 0; index < g_cutscene_dispatch_state->next; index++) {

            if (index >= g_cutscene_dispatch_state->next - 3 && g_cutscene_dispatch_state->history[index % 3]) {
                PIPE_SYNC();
                WHITE(g_cutscene_dispatch_state->opacity[index % 3]);
                PIPE_SYNC();
                memcpy_aligned(D_801969B0, g_cutscene_dispatch_state->history[index % 3], 64);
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

    if (g_cutscene_dispatch_state->duration > 0) {
        s32 opacity;
        if (g_cutscene_dispatch_state->reversed) opacity = (255 - g_cutscene_dispatch_state->alpha) * (g_cutscene_dispatch_state->duration - g_cutscene_dispatch_state->elapsed) / g_cutscene_dispatch_state->duration + g_cutscene_dispatch_state->alpha;
        else opacity = (255 - g_cutscene_dispatch_state->alpha) * g_cutscene_dispatch_state->elapsed / g_cutscene_dispatch_state->duration + g_cutscene_dispatch_state->alpha;
        PIPE_SYNC();
        WHITE(opacity);
        PIPE_SYNC();
    } else if (g_cutscene_dispatch_state->duration == -1 && g_cutscene_dispatch_state->reversed) {
        PIPE_SYNC();
        WHITE(g_cutscene_dispatch_state->alpha);
        PIPE_SYNC();
    }
    memcpy_aligned(D_801969B0, g_cutscene_dispatch_state, 64);
    PIPE_SYNC();
    LOAD_MATRIX();
    PIPE_SYNC();
    WHITE(1);
    PIPE_SYNC();
    COMBAT_DRAW_PAIR(0xFCFFE7FF, 0xFFCCF279);
    PIPE_SYNC();
    PIPE_SYNC();
    if (g_cutscene_dispatch_state->image == image) {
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

    if (g_cutscene_dispatch_state->next > 0 && g_cutscene_dispatch_state->reversed) {
        for (index = g_cutscene_dispatch_state->next; index >= 0; index--) {

            if (index == g_cutscene_dispatch_state->next - 4) break;
            if (g_cutscene_dispatch_state->history[index % 3]) {
                PIPE_SYNC();
                POP_MATRIX();
                PIPE_SYNC();
                WHITE(g_cutscene_dispatch_state->opacity[index % 3]);
                memcpy_aligned(D_801969B0, g_cutscene_dispatch_state->history[index % 3], 64);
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
    memcpy_aligned(D_801969B0, g_cutscene_dispatch_state, 64);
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
