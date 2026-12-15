/*
 * Draw timed region markers above the units in D_801F1039.
 * Project each occupied slot's unit onto the screen and select the
 * inset frame from its remaining time in D_801F1042.
 */
#include "game/combat_draw_commands.h"
#include "game/stage_map_camera_pointer.h"
#include "game/map_unit.h"
extern signed char D_801F1039[];
extern unsigned short D_801F1042[];
extern unsigned short D_801E9650[];
extern unsigned char D_801E9850[];
void func_000f6b10(void *, float *, float *, float *);
void func_00113A90(int, int, int, int, int, int, int, int);

typedef struct {
    int left, top, right, bottom;
} ScreenRect;

static inline int clip_top(ScreenRect *rect)
{
    if (rect->right < 0 || rect->left >= 320 ||
        rect->bottom < 0 || rect->top >= 240 ||
        rect->top <= rect->top - rect->bottom) {
        return -1;
    }
    if (rect->top < 0) {
        int skip = -rect->top;
        rect->top = 0;
        return skip;
    }
    return 0;
}

void func_00114CE4(void)
{
    ScreenRect rect;
    float x, y;
    int slot, frame, skip;

    for (slot = 0; slot < 8; slot++) {
        int index = D_801F1039[slot];
        if (index == -1)
            continue;
        func_000f6b10(D_8018F58C, g_map_unit_ptrs[index]->pos, &x, &y);
        y -= 40.0f;
        frame = (unsigned short)(D_801F1042[slot] / 120u) + 1;
        if (frame < 0)
            frame = 0;
        else if (frame > 5)
            frame = 5;

        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
        COMBAT_DRAW_PAIR(0xFCFF9BFF, 0xFF34FE7F);
        COMBAT_DRAW_PAIR(0xFB000000, 0xFF);
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        x -= 6.0f;
        y -= 9.0f;
        rect.left = x;
        rect.top = y;
        rect.right = x + 16.0f;
        rect.bottom = y + 24.0f;
        skip = clip_top(&rect);
        if (skip != -1) {
            COMBAT_DRAW_PAIR(0xFD100000, (unsigned)D_801E9650);
            COMBAT_DRAW_PAIR(0xE8000000, 0);
            COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xFD500000, (unsigned)D_801E9850);
            COMBAT_DRAW_PAIR(0xF5500000, 0x07098200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x071FF400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5480400, 0x00098200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x0003C0FC);
            func_00113A90(rect.left, rect.top, rect.right, rect.bottom, 0, skip, 5, 5);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
        x += 4.0f;
        y += 4.0f;
        rect.left = x;
        rect.top = y;
        rect.right = x + 8.0f;
        rect.bottom = y + 8.0f;
        skip = clip_top(&rect);
        if (skip != -1) {
            func_00113A90(rect.left, rect.top, rect.right, rect.bottom,
                          (frame % 2) * 8, (frame / 2) * 8 + 24 + skip, 5, 5);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    }
}
