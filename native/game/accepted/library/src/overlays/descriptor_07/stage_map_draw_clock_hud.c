#include "common/types.h"
#include "game/combat_draw_commands.h"
#include "game/stage_map_clock.h"
#include "game/texture_load_calls.h"

typedef struct { s32 value; } ScreenCoordinate;
typedef struct { u8 value; } ClockByte;
typedef union { u8 value; } CounterByte;

extern struct {
    ScreenCoordinate x, y;
} gStageMapClockOrigin;
extern struct {
    ClockByte hour, minute, other_hour, other_minute;
} gStageMapClock;

extern u8 D_801F106C;
extern struct {
    u8 prefix[0x4C];
    u8 images[24][2];
    u8 tail[4];
} data_0013D880;
extern s32 func_801DD244(void);

/* Passing a coordinate or clock byte by value preserves KMC's load at each draw. */
static __inline__ s32 position_value(ScreenCoordinate coordinate)
{
    return coordinate.value;
}

static __inline__ u8 clock_value(ClockByte field)
{
    return field.value;
}

/* Read the same byte again for the ones digit after emitting the tens digit. */
#define COUNTER_VALUE (((CounterByte *)&D_801F106C)->value)
#define CLOCK_RESOURCE 0x0218E9B4U
#define SYNC_PIPE() COMBAT_DRAW_PAIR(0xE7000000, 0)
#define QUARTER_PIXEL(n) (((u32)(n) * 4) & 0xFFF)

#define DRAW_RECT(x0, y0, x1, y1, texture_x) { \
    u32 right = (x1), bottom = (y1), left = (x0), top = (y0); \
    SYNC_PIPE(); \
    COMBAT_DRAW_PAIR(0xE4000000 | (QUARTER_PIXEL(right) << 12) | QUARTER_PIXEL(bottom), \
                     (QUARTER_PIXEL(left) << 12) | QUARTER_PIXEL(top)); \
    COMBAT_DRAW_PAIR(0xE1000000, (u32)(texture_x) << 21); \
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400); \
    SYNC_PIPE(); \
}

#define DRAW_IMAGE(dx, dy, width, height) { \
    s32 left_pixel = position_value(gStageMapClockOrigin.x) + (dx); \
    s32 top_pixel = position_value(gStageMapClockOrigin.y) + (dy); \
    DRAW_RECT(left_pixel, top_pixel, left_pixel + (width), top_pixel + (height), 0); \
}

#define DIGIT_POSITION(dx, dy) { \
    x = (offset_x + gStageMapClockOrigin.x.value) + (dx); \
    y = (offset_y + position_value(gStageMapClockOrigin.y)) + (dy); \
}

#define DRAW_DIGIT(dx, dy, width, height, column) { \
    DIGIT_POSITION(dx, dy); \
    draw_value = (column); \
    DRAW_RECT(x, y, x + (width), y + (height), draw_value); \
}

#define TENS(value) ((u8)((value) / 10U))
#define ONES(value) ((u8)((value) % 10U))

/* The other time uses the eleventh glyph for each digit when its hour is 0xFF. */
#define DRAW_OTHER_DIGIT(dx, digit) { \
    DIGIT_POSITION(dx, 66); \
    if (gStageMapClock.other_hour.value == 0xFF) { \
        draw_value = 60; \
    } else { \
        draw_value = (digit) * 6; \
    } \
    DRAW_RECT(x, y, x + 6, y + 8, draw_value); \
}

void stage_map_draw_clock_hud(void)
{
    s32 x, y, draw_value;
    /* Eight bytes of the retail frame have no observed accesses. */
    volatile u32 unused_frame[2];
    s32 offset_x = 0, offset_y = -2;

    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    COMBAT_DRAW_PAIR(0xFB000000, 255);
    SYNC_PIPE();
    func_000E4FE4(CLOCK_RESOURCE, 2, 0, 0, 32);
    SYNC_PIPE();
    DRAW_IMAGE(0, 0, 64, 32);
    SYNC_PIPE();
    func_000E4FE4(CLOCK_RESOURCE, 2, 0, 1, 32);
    SYNC_PIPE();
    DRAW_IMAGE(0, 32, 64, 32);
    SYNC_PIPE();
    if (func_801DD244()) {
        func_000E4FE4(CLOCK_RESOURCE, 2, 0, 2, 32);
        SYNC_PIPE();
        DRAW_IMAGE(0, 53, 64, 32);
        SYNC_PIPE();
    }

    func_000E4BE0(CLOCK_RESOURCE, 2, 9);
    SYNC_PIPE();
    DRAW_DIGIT(8, 46, 7, 9, ((TENS(COUNTER_VALUE) + 9) % 10) * 7);
    DRAW_DIGIT(15, 46, 7, 9, ((ONES(COUNTER_VALUE) + 9) % 10) * 7);
    SYNC_PIPE();

    func_000E4BE0(CLOCK_RESOURCE, 2, 10);
    SYNC_PIPE();
    DRAW_DIGIT(28, 46, 6, 8, TENS(clock_value(gStageMapClock.hour)) * 6);
    DRAW_DIGIT(33, 46, 6, 8, ONES(clock_value(gStageMapClock.hour)) * 6);
    DRAW_DIGIT(40, 46, 6, 8, TENS(clock_value(gStageMapClock.minute)) * 6);
    DRAW_DIGIT(45, 46, 6, 8, ONES(clock_value(gStageMapClock.minute)) * 6);
    if (func_801DD244()) {
        DRAW_OTHER_DIGIT(28, TENS(gStageMapClock.other_hour.value));
        DRAW_OTHER_DIGIT(33, ONES(gStageMapClock.other_hour.value));
        DRAW_OTHER_DIGIT(40, TENS(gStageMapClock.other_minute.value));
        DRAW_OTHER_DIGIT(45, ONES(gStageMapClock.other_minute.value));
    }

    SYNC_PIPE();
    func_000E4BE0(CLOCK_RESOURCE, 2, data_0013D880.images[gStageMapClock.hour.value][0]);
    SYNC_PIPE();
    DRAW_IMAGE(24, 10, 16, 16);
    SYNC_PIPE();

    /* Alpha advances across the three-hour interval between the two images. */
    draw_value = (gStageMapClock.minute.value +
                  (u8)(gStageMapClock.hour.value % 3U) * 60) * 255 / 180;
    func_000E4BE0(CLOCK_RESOURCE, 2, data_0013D880.images[gStageMapClock.hour.value][1]);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xFCFF9BFF, 0xFF34FE7F);
    COMBAT_DRAW_PAIR(0xFB000000, (u8)draw_value);
    SYNC_PIPE();
    DRAW_IMAGE(24, 10, 16, 16);
    SYNC_PIPE();
}
