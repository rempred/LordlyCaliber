#include "game/resource_dispatcher.h"
#include "common/types.h"

typedef struct {
    float slope;
    float intercept;
    u8 modes[2];
    u8 pad[2];
} LineParameters;

extern u8 *g_cutscene_scene_manager;
extern void *resource_alloc(u32 bytes);

void func_002AF470(s16 x1, s16 y1, s16 x2, s16 y2, s32 mode0, s32 mode1)
{
    LineParameters *line;
    float dx, dy;
    u16 first_mode = mode0;
    u16 second_mode = mode1;

    if (*(LineParameters **)(g_cutscene_scene_manager + 0x19B4) == 0) {
        *(LineParameters **)(g_cutscene_scene_manager + 0x19B4) = resource_alloc(sizeof(LineParameters));
    }
    line = *(LineParameters **)(g_cutscene_scene_manager + 0x19B4);
    line->modes[0] = first_mode;
    line->modes[1] = second_mode;
    dy = y2 - y1;
    dx = x2 - x1;
    if (dy == 0.0f) {
        line->slope = y1;
        line->intercept = 0.0f;
    } else if (dx == 0.0f) {
        line->slope = 0.0f;
        line->intercept = x1;
    } else {
        float slope = dy / dx;
        line->slope = slope;
        line->intercept = -(slope * x1) + y1;
    }
}
