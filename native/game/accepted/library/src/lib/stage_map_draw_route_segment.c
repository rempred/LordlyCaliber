/*
 * Rasterize one projected route segment from D_8021ED60.
 * Step along the longer axis and shade the line with the repeating color
 * and alpha pattern from the scenario overlay.
 */
#include "common/types.h"
#include "game/combat_draw_commands.h"
#include "game/scenario_loader_165fc0.h"

typedef struct {
    s32 phase;
    s32 x0, y0, x1, y1;
} ScenarioLine;

extern ScenarioLine D_8021ED60[];
extern u8 D_80213648[];
extern u8 D_8021ED9C[], D_8021EDA0[], D_8021EDA4[];

#define LINE_CHANNEL(channel, phase)                                                               \
    (D_8021ED9C[(channel)] - (D_8021ED9C[(channel)] - D_8021EDA0[(channel)]) * (phase) / 79)

#define LINE_COLOR(phase, alpha)                                                                   \
    {                                                                                              \
        COMBAT_DRAW_PAIR(0xFA000000, COMBAT_DRAW_FIELD(LINE_CHANNEL(0, (phase)), 24, 8) |          \
                                         COMBAT_DRAW_FIELD(LINE_CHANNEL(1, (phase)), 16, 8) |      \
                                         ((LINE_CHANNEL(2, (phase)) & 255) << 8) |                 \
                                         ((alpha) & 255));                                         \
    }

#define LINE_RECT_PIXELS(x0, y0, x1, y1)                                                           \
    {                                                                                              \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                           \
        COMBAT_DRAW_PAIR(0xE4000000u | COMBAT_DRAW_FIELD((u32)(x1) * 4, 12, 12) |                  \
                             COMBAT_DRAW_FIELD((u32)(y1) * 4, 0, 12),                              \
                         COMBAT_DRAW_FIELD((u32)(x0) * 4, 12, 12) |                                \
                             COMBAT_DRAW_FIELD((u32)(y0) * 4, 0, 12));                             \
        COMBAT_DRAW_PAIR(0xE1000000, 0);                                                           \
        COMBAT_DRAW_PAIR(0xF1000000, 0);                                                           \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                           \
    }

void func_00167DE0(u8 index)
{
    s32 x, y, phase, error, dx, dy, step, end_x, end_y;
    s8 width;
    float slope;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);

    phase = D_8021ED60[index].phase;
    x = D_8021ED60[index].x0;
    y = D_8021ED60[index].y0;
    end_x = D_8021ED60[index].x1;
    dx = end_x - x;
    end_y = D_8021ED60[index].y1;
    if (dx <= 0)
        dx = x - end_x;
    dy = end_y - y;
    if (dy <= 0)
        dy = y - end_y;

    /* Advance along the longer axis. The secondary rectangles depend on the slope. */
    if (dy < dx) {
        slope = dy ? (float)dx / (float)dy : 0.0f;
        if (slope > 15.0)
            width = 3;
        else if (slope > 7.0)
            width = 2;
        else if (slope > 2.6)
            width = 1;
        else if (slope < 1.3 && slope > 1.01)
            width = -1;
        else
            width = 0;
        step = y < end_y ? 1 : -1;
        error = dx >> 1;
        LINE_RECT_PIXELS(x, y, x + 2, y + 2);
        if (end_x < x) {
            for (x--; x >= end_x; x--) {
                if ((error -= dy) < 0) {
                    error += dx;
                    y += step;
                    if (width > 0) {
                        LINE_COLOR(phase, (u32)(0.7 * D_8021EDA4[phase]));
                        if (step > 0) {
                            LINE_RECT_PIXELS(x + 1 - width, y - 1, x + 1, y);
                            LINE_RECT_PIXELS(x + 2, y + 1, x + 2 + width, y + 2);
                        } else {
                            LINE_RECT_PIXELS(x + 2, y, x + 2 + width, y + 1);
                            LINE_RECT_PIXELS(x + 1 - width, y + 2, x + 1, y + 3);
                        }
                    }
                } else if (width < 0) {
                    LINE_COLOR(phase, (u32)(0.7 * D_8021EDA4[phase]));
                    LINE_RECT_PIXELS(x + 1, y - 1, x + 2, y);
                    LINE_RECT_PIXELS(x + 1, y + 2, x + 2, y + 3);
                }
                if (--phase < 0)
                    phase = 79;
                LINE_COLOR(phase, D_8021EDA4[phase]);
                LINE_RECT_PIXELS(x, y, x + 2, y + 2);
            }
        } else {
            for (x++; x <= end_x; x++) {
                if ((error -= dy) < 0) {
                    error += dx;
                    y += step;
                    if (width > 0) {
                        LINE_COLOR(phase, (u32)(0.7 * D_8021EDA4[phase]));
                        if (step < 0) {
                            LINE_RECT_PIXELS(x - width, y, x, y + 1);
                            LINE_RECT_PIXELS(x + 1, y + 2, x + 1 + width, y + 3);
                        } else {
                            LINE_RECT_PIXELS(x - width, y + 1, x, y + 2);
                            LINE_RECT_PIXELS(x + 1, y - 1, x + 1 + width, y);
                        }
                    }
                } else if (width < 0) {
                    LINE_COLOR(phase, (u32)(0.7 * D_8021EDA4[phase]));
                    LINE_RECT_PIXELS(x, y - 1, x + 1, y);
                    LINE_RECT_PIXELS(x, y + 2, x + 1, y + 3);
                }
                if (--phase < 0)
                    phase = 79;
                LINE_COLOR(phase, D_8021EDA4[phase]);
                LINE_RECT_PIXELS(x, y, x + 2, y + 2);
            }
        }
    } else {
        slope = dx ? (float)dy / (float)dx : 0.0f;
        if (slope > 15.0)
            width = 3;
        else if (slope > 8.0)
            width = 2;
        else if (slope > 3.5)
            width = 1;
        else if (slope < 1.4 && slope > 1.01)
            width = -1;
        else
            width = 0;
        step = x < end_x ? 1 : -1;
        error = dy >> 1;
        LINE_RECT_PIXELS(x, y, x + 2, y + 2);
        if (end_y < y) {
            for (y--; y >= end_y; y--) {
                if ((error -= dx) < 0) {
                    error += dy;
                    x += step;
                    if (width > 0) {
                        LINE_COLOR(phase, (u32)(0.7 * D_8021EDA4[phase]));
                        if (step > 0) {
                            LINE_RECT_PIXELS(x - 1, y + 1 - width, x, y + 1);
                            LINE_RECT_PIXELS(x + 1, y + 2, x + 2, y + 2 + width);
                        } else {
                            LINE_RECT_PIXELS(x, y + 2, x + 1, y + 2 + width);
                            LINE_RECT_PIXELS(x + 2, y + 1 - width, x + 3, y + 1);
                        }
                    }
                } else if (width < 0) {
                    LINE_COLOR(phase, (u32)(0.7 * D_8021EDA4[phase]));
                    LINE_RECT_PIXELS(x - 1, y + 1, x, y + 2);
                    LINE_RECT_PIXELS(x + 2, y + 1, x + 3, y + 2);
                }
                if (--phase < 0)
                    phase = 79;
                LINE_COLOR(phase, D_8021EDA4[phase]);
                LINE_RECT_PIXELS(x, y, x + 2, y + 2);
            }
        } else {
            for (y++; y <= end_y; y++) {
                if ((error -= dx) < 0) {
                    error += dy;
                    x += step;
                    if (width > 0) {
                        LINE_COLOR(phase, (u32)(0.7 * D_8021EDA4[phase]));
                        if (step < 0) {
                            LINE_RECT_PIXELS(x, y - width, x + 1, y);
                            LINE_RECT_PIXELS(x + 2, y + 1, x + 3, y + 1 + width);
                        } else {
                            LINE_RECT_PIXELS(x - 1, y + 1, x, y + 1 + width);
                            LINE_RECT_PIXELS(x + 1, y - width, x + 2, y);
                        }
                    }
                } else if (width < 0) {
                    LINE_COLOR(phase, (u32)(0.7 * D_8021EDA4[phase]));
                    LINE_RECT_PIXELS(x - 1, y, x, y + 1);
                    LINE_RECT_PIXELS(x + 2, y, x + 3, y + 1);
                }
                if (--phase < 0)
                    phase = 79;
                LINE_COLOR(phase, D_8021EDA4[phase]);
                LINE_RECT_PIXELS(x, y, x + 2, y + 2);
            }
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
}
