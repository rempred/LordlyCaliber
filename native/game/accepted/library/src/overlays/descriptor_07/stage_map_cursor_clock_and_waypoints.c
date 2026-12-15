/*
 * Stage map cursor, clock and waypoint drawing. D_801F0DE8 selects the
 * cursor animation, while D_801F0DE0 selects the route view. The clock
 * reads two hour and minute pairs from gStageMapClock and a separate
 * day counter from D_801F106C. Drawing leaves these time values intact.
 *
 * For clock speed see func_00105A6C. For a longer route, check PointUnit,
 * the three preview cells, marker ordinals and the point limit in
 * stage_map_commands_and_routes.c together.
 */

#include "common/types.h"
#include "game/stage_map_camera_pointer.h"
#include "game/combat_draw_commands.h"
#include "game/map_unit.h"
#include "game/stage_map_clock.h"
#include "game/stage_map_command_data.h"
#include "game/stage_map_draw.h"
#include "game/texture_load_calls.h"

typedef struct {
    u32 count;
    s32 frames[0];
} FrameList;

typedef struct { s32 value; } ScreenCoordinate;

typedef struct { u8 value; } ClockByte;

/* MapUnit route view with count at +0x20, first point at +0x24 and XYZ at +0x28. */
typedef struct {
    unsigned char pad[0x20];
    unsigned char point_count;
    unsigned char pad21[3];
    int first_point;
    float points[3][3];
} PointUnit;

extern s32 D_801F0BAC;

extern u32 D_801E9010;

extern s32 D_801E9014[];
extern s32 D_801E9028[];
extern s32 D_801E9038[];
extern s32 D_801E9054[];
extern s32 D_801E9068[];
extern s32 D_801E9078[];
extern s32 D_801E908C[];
extern s32 D_801E90A0[];
extern s32 D_801E90B8[];
extern s32 D_801E90D0[];

/* A nonnull transition entry points to a count followed by frame IDs. */
static FrameList *D_801E90E4[] = {
    0, (FrameList *)D_801E9014, 0, (FrameList *)D_801E9038, (FrameList *)D_801E9028,
    (FrameList *)D_801E9054, 0, 0, (FrameList *)D_801E90B8, (FrameList *)D_801E9068,
    (FrameList *)D_801E9054, 0, 0, (FrameList *)D_801E90B8, 0,
    (FrameList *)D_801E90A0, (FrameList *)D_801E90D0, (FrameList *)D_801E90D0, 0, 0,
    (FrameList *)D_801E9078, (FrameList *)D_801E908C, 0,
};
static u32 s_padding_801E9140[2] = { 0 };
static u32 D_801E9148 = 4;
static s32 D_801E914C[4] = { 32, 33, 34, 31 };
static s32 D_801E915C[6] = { 5, 0, 15, 31, 48, 64 };
static s32 D_801E9174 = 0;
static s32 D_801E9178 = 0;
static s32 D_801E917C = 0;
static s32 D_801E9180 = 1;
static s32 D_801E9184 = 0;
static u8 D_801E9188 = 128;
static u8 D_801E9189 = 128;
static s8 D_801E918A = 15;

/* Each hour selects a pair of clock images. */
static u8 s_clock_images[24][2] = {
    { 5, 6 },
    { 5, 6 },
    { 5, 6 },
    { 6, 7 },
    { 6, 7 },
    { 6, 7 },
    { 7, 8 },
    { 7, 8 },
    { 7, 8 },
    { 8, 1 },
    { 8, 1 },
    { 8, 1 },
    { 1, 2 },
    { 1, 2 },
    { 1, 2 },
    { 2, 3 },
    { 2, 3 },
    { 2, 3 },
    { 3, 4 },
    { 3, 4 },
    { 3, 4 },
    { 4, 5 },
    { 4, 5 },
    { 4, 5 },
};
static u32 s_padding_801E91BC = 0;

extern struct {
    ScreenCoordinate x, y;
} gStageMapClockOrigin;
extern struct {
    ClockByte hour, minute, other_hour, other_minute;
} gStageMapClock;
extern u8 D_801F106C;
extern int D_801F3658;
extern int D_801F0DE0;
extern int D_801F36C4[];
extern unsigned char D_801F3600;
extern float D_801F3664[];

extern void func_0004cb6c(s32 x0, s32 y0, s32 x1, s32 y1, s32 s0, s32 t0, s32 tile);
extern s32 func_00131984(void);
extern void func_000f6b10(void *, float *, float *, float *);
extern int func_0000953C(float, float, float);

/* === Cursor animation === */

#define SYNC() COMBAT_DRAW_PAIR(0xE7000000, 0)
#define SELECT_MARKER_TILE(n) func_000E4BE0(0x0218E9B4, 0, (n))
#define DRAW(s, t) func_0004cb6c(left, top, right, bottom, (s), (t), 0)
#define SET_RECT(l, t, r, b) \
    { \
        left = (l); \
        top = (t); \
        right = (r); \
        bottom = (b); \
    }
/* Bit 0x80 selects the rising half of the pulse. The low bits hold the offset. */
#define PULSE(counter, limit) \
    { \
        if ((counter) & 0x80) { \
            (counter) = ((counter) & 0x7f) + 1; \
            if ((counter) < (limit)) \
                (counter) |= 0x80; \
        } else { \
            (counter) = (counter) - 1; \
            if ((counter) == 0) \
                (counter) = (counter) | 0x80; \
        } \
    }
/* Cap expansion at eight and cycle the fade over 18 steps per direction. */
#define DRAW_FADE_FRAME() \
    { \
        if (*depth > 8) \
            *depth = 8; \
        COMBAT_DRAW_PAIR(0xFB000000, ((((18 - D_801E9189) & 127) * 255) / 18) & 255); \
        if (D_801E9189 & 128) { \
            D_801E9189 = (D_801E9189 & 127) + 1; \
            if (D_801E9189 < 18) \
                D_801E9189 |= 128; \
            frame = 0; \
        } else { \
            D_801E9189 = D_801E9189 - 1; \
            if (D_801E9189 == 0) \
                D_801E9189 = D_801E9189 | 128; \
            frame = (D_801E9189 & 127) / 2; \
        } \
        func_000E4DC8(0x0218E9B4, 0, 0x1a); \
    }

/*
 * Draw the cursor at screen (x, y) and advance its animation counters.
 * Hidden state -1 resets expansion and transition progress before returning.
 */
void func_00110160(float x, float y)
{
    s32 frame = 0;
    u8 draw_second_layer = 0;
    float left, top, right, bottom;
    left = top = 0.0f;
    right = bottom = 0.0f;
    SYNC();
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xFCFF9BFF, 0xFF34FE7F);
    COMBAT_DRAW_PAIR(0xFB000000, 255);

    if (D_801F0DE8[0] == -1) {
        D_801F0BAC = 0;
        D_801E917C = 0;
        D_801E9180 = 1;
        D_801E9184 = 0;
        return;
    }
    if (D_801E9178 != D_801F0DE8[0]) {
        D_801E9174 = D_801E9178;
        D_801E9178 = D_801F0DE8[0];
        D_801E917C = 1;
        D_801E9010 = 0;
        D_801E9180 = 1;
        /* Entering state 1 skips the transition sequence. */
        if (D_801F0DE8[0] == 1)
            D_801E917C = 0;
    }
    if (D_801E917C == 1) {
        /* Index by previous state times five plus current state. */
        FrameList *sequence = D_801E90E4[D_801E9174 * 5 + D_801E9178];
        if (sequence) {
            frame = sequence->frames[(s32)D_801E9010];
            if (--D_801E9180 <= 0) {
                D_801E9180 = 1;
                if (++D_801E9010 >= *(u32 *)sequence) {
                    D_801E9010 = 0;
                    D_801E917C = 0;
                }
            }
        } else
            D_801E917C = 0;
    } else if (--D_801E9180 <= 0) {
        D_801E9180 = 1;
        if ((s32)++D_801E9010 >= 4)
            D_801E9010 = 0;
    }

    switch (D_801E9178) {
    case -1:
        return;
    case 0:
        if (D_801E917C == 0) {
            s32 *depth = &D_801F0BAC;
            /* Depths 1 to 3 select tiles. Larger depths draw four fading pieces. */
            if (*depth) {
                if (*depth < 4) {
                    SELECT_MARKER_TILE(D_801E9028[D_801F0BAC]);
                    SET_RECT(x, y, x + 15, y + 15);
                    D_801E9189 = 18;
                } else {
                    DRAW_FADE_FRAME();
                    {
                        float inset = frame;
                        s32 *expansion = &D_801F0BAC;
                        SET_RECT(x - inset, y - 2 * (*expansion) + inset, x + 15 - inset,
                                 y + 15 - 2 * (*expansion) + inset);
                        DRAW(16, 0);
                        SET_RECT(x - inset, y - inset, x + 15 - inset, y + 15 - inset);
                        DRAW(16, 16);
                        SET_RECT(x - 2 * (*expansion) + inset, y - inset,
                                 x + 15 - 2 * (*expansion) + inset, y + 15 - inset);
                        DRAW(0, 16);
                        SET_RECT(x - 2 * (*expansion) + inset, y - 2 * (*expansion) + inset,
                                 x + 15 - 2 * (*expansion) + inset,
                                 y + 15 - 2 * (*expansion) + inset - 1);
                    }
                }
            } else {
                SELECT_MARKER_TILE(0x27);
                SET_RECT(x, y, x + 15, y + 15);
                draw_second_layer = 1;
            }
        } else {
            SELECT_MARKER_TILE(frame);
            if (D_801E9174 == 4) {
                SET_RECT(x, y, x + 15, y + 15);
            } else if (D_801E9174 == 1) {
                SET_RECT(x, y - 16 + 4 * (s32)D_801E9010, x + 15, y + 15 - 16 + 4 * (s32)D_801E9010);
            } else if (D_801E9174 == 3) {
                SET_RECT(x - 8, y - 16 + 9, x + 31 - 8, y + 23 - 16 + 9);
            } else if (D_801E9174 == 2) {
                SET_RECT(x, y - 16 + 4 * (s32)D_801E9010, x + 15, y + 15 - 16 + 4 * (s32)D_801E9010);
            }
        }
        DRAW(0, 0);
        /* Scroll the second layer only for the unexpanded state zero marker. */
        if (draw_second_layer) {
            SYNC();
            SYNC();
            COMBAT_DRAW_PAIR(0xE3000A01, 0x100000);
            SYNC();
            COMBAT_DRAW_PAIR(0xE200001C, 0x0C1841C8);
            COMBAT_DRAW_PAIR(0xFCFF9BFF, 0xFFFD7E38);
            COMBAT_DRAW_PAIR(0xFB000000, 255);
            SELECT_MARKER_TILE(0x2a);
            stage_map_load_texture(0x0218E9B4, 0, 0x2b);
            COMBAT_DRAW_PAIR(0xF2000000 | ((D_801E918A & 0xfff) << 12) | (D_801E918A & 0xfff),
                             0x01000000 | (((D_801E918A + 16) & 0xfff) << 12) |
                                 ((D_801E918A + 16) & 0xfff));
            SYNC();
            DRAW(0, 0);
            D_801E918A--;
            /* The scroll wraps in one byte. Keeping the range check here preserves
             * KMC's register choices across the two display-list setups. */
            {
                u32 phase = (u8)D_801E918A;
                if (phase >> 8)
                    D_801E918A = 0;
            }
            SYNC();
            SYNC();
            COMBAT_DRAW_PAIR(0xE3000A01, 0);
            SYNC();
            COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
            COMBAT_DRAW_PAIR(0xFCFF9BFF, 0xFF34FE7F);
        }
        SYNC();
        break;
    case 1:
    case 2:
        if (D_801E9180 == 1)
            D_801E9184++;
        if (D_801E917C == 0) {
            s32 *depth = &D_801F0BAC;
            if (*depth) {
                if (*depth < 4) {
                    SELECT_MARKER_TILE(D_801E9068[D_801F0BAC]);
                    SET_RECT(x - 2 * (*depth), y - 2 * (*depth) - 16 + 2 * (*depth),
                             x + 15 - 2 * (*depth), y + 15 - 2 * (*depth) - 16 + 2 * (*depth));
                    D_801E9189 = 18;
                } else {
                    DRAW_FADE_FRAME();
                    {
                        s32 *expansion = &D_801F0BAC;
                        SET_RECT(x - 8 + *expansion - frame,
                                 y - 8 - *expansion - 16 + 2 * (*expansion) + frame,
                                 x + 15 - 8 + *expansion - frame,
                                 y + 15 - 8 - *expansion - 16 + 2 * (*expansion) + frame);
                        DRAW(16, 0);
                        SET_RECT(x - 8 + *expansion - frame,
                                 y - 8 + *expansion - 16 + 2 * (*expansion) - frame,
                                 x + 15 - 8 + *expansion - frame,
                                 y + 15 - 8 + *expansion - 16 + 2 * (*expansion) - frame);
                        DRAW(16, 16);
                        SET_RECT(x - 8 - *expansion + frame,
                                 y - 8 + *expansion - 16 + 2 * (*expansion) - frame,
                                 x + 15 - 8 - *expansion + frame,
                                 y + 15 - 8 + *expansion - 16 + 2 * (*expansion) - frame);
                        DRAW(0, 16);
                        SET_RECT(x - 8 - *expansion + frame,
                                 y - 8 - *expansion - 16 + 2 * (*expansion) + frame,
                                 x + 15 - 8 - *expansion + frame,
                                 y + 15 - 8 - *expansion - 16 + 2 * (*expansion) + frame);
                    }
                }
                DRAW(0, 0);
            } else {
                /* The first word counts the texture offsets that follow it. */
                s32 *idle_frames = D_801E915C;
                if (D_801E9184 >= (u32)*idle_frames)
                    D_801E9184 = 0;
                frame = (D_801E915C + D_801E9184)[1];
                SELECT_MARKER_TILE(0x25);
                SET_RECT(x, y - 16, x + 15, y + 15 - 16);
                DRAW(0, frame);
            }
        } else {
            SELECT_MARKER_TILE(frame);
            if (D_801E9174 == 4) {
                SET_RECT(x, y - 16, x + 15, y + 15 - 16);
            } else if (D_801E9174 == 0) {
                SET_RECT(x, y - 4 * (s32)D_801E9010, x + 15, y + 15 - 4 * (s32)D_801E9010);
            } else if (D_801E9174 == 3) {
                SET_RECT(x - 8, y - 12 - 9, x + 31 - 8, y + 23 - 12 - 9);
            }
            DRAW(0, 0);
        }
        /* State 2 adds a small offset layer to the shared route marker. */
        if (D_801E9178 == 2 && D_801F0BAC == 0) {
            SELECT_MARKER_TILE(0x26);
            func_0004cb6c(left + 2, top + 2, right + 2, bottom + 2, 0, 0, 0);
        }
        break;
    case 3:
        if (D_801E917C == 0) {
            SELECT_MARKER_TILE(0x1b);
            /* Mask away direction and center the six step pulse about zero. */
            PULSE(D_801E9188, 6);
            SET_RECT(x - 18 + 10, y - 23 + (D_801E9188 & 127) - 3, x + 31 - 18 + 10,
                     y + 23 - 23 + (D_801E9188 & 127) - 3);
        } else {
            SELECT_MARKER_TILE(frame);
            if (D_801E9174 == 1) {
                SET_RECT(x - 18 + 10, y - 23, x + 31 - 18 + 10, y + 23 - 23);
            } else if (D_801E9174 == 2) {
                SET_RECT(x - 18 + 10, y - 23, x + 31 - 18 + 10, y + 23 - 23);
            } else if (D_801E9174 == 0) {
                SET_RECT(x - 18 + 10, y - 23, x + 31 - 18 + 10, y + 23 - 23);
            }
        }
        DRAW(0, 0);
        break;
    case 4:
        /* Center the 16 pixel marker on the supplied point. */
        SELECT_MARKER_TILE(0x24);
        func_0004cb6c(x - 8, y - 8, x + 15 - 8, y + 15 - 8, 0, 0, 0);
        break;
    default:
        return;
    }
    COMBAT_DRAW_PAIR(0xFB000000, 255);
}

/* === Clock panel and digits === */

/* Passing a coordinate or clock byte by value preserves KMC's load at each draw. */
static __inline__ s32 position_value(ScreenCoordinate coordinate)
{
    return coordinate.value;
}

/* Read one of the four HUD bytes for a digit lookup. */
static __inline__ u8 clock_value(ClockByte field)
{
    return field.value;
}

/* Read the same byte again for the ones digit after emitting the tens digit. */
#define COUNTER_VALUE (((ClockByte *)&D_801F106C)->value)
#define CLOCK_RESOURCE 0x0218E9B4U
/* Pack screen positions in 12 bits at four units per pixel. */
#define QUARTER_PIXEL(n) (((u32)(n) * 4) & 0xFFF)
#define DRAW_RECT(x0, y0, x1, y1, texture_x) { \
    u32 right = (x1), bottom = (y1), left = (x0), top = (y0); \
    SYNC(); \
    COMBAT_DRAW_PAIR(0xE4000000 | (QUARTER_PIXEL(right) << 12) | QUARTER_PIXEL(bottom), \
                     (QUARTER_PIXEL(left) << 12) | QUARTER_PIXEL(top)); \
    COMBAT_DRAW_PAIR(0xE1000000, (u32)(texture_x) << 21); \
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400); \
    SYNC(); \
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

/*
 * Draw the day count, current time, optional second time and hour images
 * relative to gStageMapClockOrigin. The four HUD bytes form two pairs.
 * The simulation's Clock420 has a 16 bit hour, minutes and seconds.
 *
 * func_00105A6C normally makes 20 calendar_step_stage_clock calls per
 * speed step with a threshold of one tick per second. When func_00131984
 * is true it makes two calls per step with a threshold of four. The step
 * count is D_800E9C13 + 1. A nonzero D_801F105A halves the call count.
 * Hour changes tick the battle option timers. A day change increments
 * the stage counter up to 99.
 */
void stage_map_draw_clock_hud(void)
{
    s32 x, y, draw_value;
    /* Eight bytes of the retail frame have no observed accesses. */
    volatile u32 unused_frame[2];
    s32 offset_x = 0, offset_y = -2;

    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    COMBAT_DRAW_PAIR(0xFB000000, 255);
    SYNC();
    /* Stack two 64 by 32 images and add the optional backing at Y offset 53. */
    func_000E4FE4(CLOCK_RESOURCE, 2, 0, 0, 32);
    SYNC();
    DRAW_IMAGE(0, 0, 64, 32);
    SYNC();
    func_000E4FE4(CLOCK_RESOURCE, 2, 0, 1, 32);
    SYNC();
    DRAW_IMAGE(0, 32, 64, 32);
    SYNC();
    if (func_00131984()) {
        func_000E4FE4(CLOCK_RESOURCE, 2, 0, 2, 32);
        SYNC();
        DRAW_IMAGE(0, 53, 64, 32);
        SYNC();
    }

    func_000E4BE0(CLOCK_RESOURCE, 2, 9);
    SYNC();
    /*
     * The day texture places zero in column 9. Rotate each digit
     * independently without changing the stored count.
     */
    DRAW_DIGIT(8, 46, 7, 9, ((TENS(COUNTER_VALUE) + 9) % 10) * 7);
    DRAW_DIGIT(15, 46, 7, 9, ((ONES(COUNTER_VALUE) + 9) % 10) * 7);
    SYNC();

    func_000E4BE0(CLOCK_RESOURCE, 2, 10);
    SYNC();
    /* Clock glyphs start six pixels apart in the texture. */
    DRAW_DIGIT(28, 46, 6, 8, TENS(clock_value(gStageMapClock.hour)) * 6);
    DRAW_DIGIT(33, 46, 6, 8, ONES(clock_value(gStageMapClock.hour)) * 6);
    DRAW_DIGIT(40, 46, 6, 8, TENS(clock_value(gStageMapClock.minute)) * 6);
    DRAW_DIGIT(45, 46, 6, 8, ONES(clock_value(gStageMapClock.minute)) * 6);
    /*
     * An hour of 0xFF selects column 10 for all four extra digits.
     * The mission time test in func_00139D74 compares hours and minutes
     * separately from this display. Reaching the limit fails that test.
     */
    if (func_00131984()) {
        DRAW_OTHER_DIGIT(28, TENS(gStageMapClock.other_hour.value));
        DRAW_OTHER_DIGIT(33, ONES(gStageMapClock.other_hour.value));
        DRAW_OTHER_DIGIT(40, TENS(gStageMapClock.other_minute.value));
        DRAW_OTHER_DIGIT(45, ONES(gStageMapClock.other_minute.value));
    }

    SYNC();
    /* Each of 24 hours supplies the two image IDs for the same rectangle. */
    func_000E4BE0(CLOCK_RESOURCE, 2, s_clock_images[gStageMapClock.hour.value][0]);
    SYNC();
    DRAW_IMAGE(24, 10, 16, 16);
    SYNC();

    /* Alpha advances across the three-hour interval between the two images. */
    /* Elapsed minutes run from 0 to 179, so integer alpha tops out at 253. */
    draw_value = (gStageMapClock.minute.value +
                  (u8)(gStageMapClock.hour.value % 3U) * 60) * 255 / 180;
    func_000E4BE0(CLOCK_RESOURCE, 2, s_clock_images[gStageMapClock.hour.value][1]);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xFCFF9BFF, 0xFF34FE7F);
    COMBAT_DRAW_PAIR(0xFB000000, (u8)draw_value);
    SYNC();
    DRAW_IMAGE(24, 10, 16, 16);
    SYNC();
}

/* === Waypoint markers === */

/* Draw one animated marker and pick the ordinal overlay at row 0, 7 or 15. */
#define DRAW_MARKER(ordinal) { \
    frame = D_801E9010; \
    bounded = frame < D_801E9148 ? D_801E9010 : 0; \
    tile = D_801E914C[bounded]; \
    func_000E4BE0(0x0218E9B4, 0, tile); \
    if (25.0f <= height) { \
        COMBAT_DRAW_PAIR(0xEE000000, 0x00110000); \
    } else { \
        COMBAT_DRAW_PAIR(0xEE000000, (unsigned)func_0000953C(point[0], point[1], point[2] + 0.5f) << 16); \
    } \
    func_0004cb6c(x, y - 16.0f, x + 15.0f, y + 15.0f - 16.0f, 0, 0, 0); \
    if ((ordinal) == 0) tile = 0; \
    else if ((ordinal) == 1) tile = 7; \
    else if ((ordinal) == 2) tile = 15; \
    func_000E4BE0(0x0218E9B4, 0, 35); \
    func_0004cb6c(x + 8.0f, y - 16.0f, x + 7.0f + 8.0f, y + 7.0f - 16.0f, 0, tile, 0); \
}

/*
 * Project the selected unit's route using D_8018F58C. unused_selector
 * is ignored. At height 25 or above the marker uses a fixed depth word.
 * Below 25 it samples the point with Z increased by 0.5.
 */
void func_00112650(int unused_selector, float height)
{
    int tile;
    unsigned frame, bounded;
    float point[3], x, y;
    int index, ordinal;
    PointUnit *unit;

    COMBAT_DRAW_PAIR(0xD9FFFFFF, 5);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504A50);
    COMBAT_DRAW_PAIR(0xE2001D00, 4);
    unit = (PointUnit *)g_map_unit_ptrs[D_801F3658];
    if (D_801F0DE0 != 42) {
        /* Preview slots keep their original ordinals even across a gap. */
        for (index = 0; index < 3; index++) {
            if (D_801F36C4[index] == -1)
                continue;
            /*
             * During a pending camera move only the last point can follow
             * the saved world cursor in D_801F3664.
             */
            if (D_801F3600 && unit->point_count == index + 1) {
                point[0] = D_801F3664[0];
                point[1] = D_801F3664[1];
                point[2] = D_801F3664[2];
            } else {
                point[0] = unit->points[index][0];
                point[1] = unit->points[index][1];
                point[2] = unit->points[index][2];
            }
            func_000f6b10(D_8018F58C, point, &x, &y);
            DRAW_MARKER(index);
        }
    } else {
        /*
         * Remaining route view (0x2A) uses a one based first point.
         * Renumber the visible suffix from zero for the marker texture.
         */
        ordinal = 0;
        for (index = unit->first_point - 1; index < unit->point_count; index++) {
            point[0] = unit->points[index][0];
            point[1] = unit->points[index][1];
            point[2] = unit->points[index][2];
            func_000f6b10(D_8018F58C, point, &x, &y);
            DRAW_MARKER(ordinal);
            ordinal++;
        }
    }
}
