#include "common/types.h"
#include "game/combat_draw_commands.h"
#include "game/texture_load_calls.h"
#include "game/stage_map_draw.h"

typedef struct {
    u32 count;
    s32 frames[0];
} FrameList;
extern s32 D_801F0DE8[], D_801F0BAC, D_801E9174, D_801E9178, D_801E917C;
extern s32 D_801E9180, D_801E9184;
extern u32 D_801E9010;
extern u8 D_801E9189, D_801E9188;
extern s8 D_801E918A;
extern FrameList *D_801E90E4[];
extern s32 D_801E915C[];
extern s32 D_801E9028[], D_801E9068[];
extern void func_0004cb6c(s32 x0, s32 y0, s32 x1, s32 y1, s32 s0, s32 t0, s32 tile);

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
        if (D_801F0DE8[0] == 1)
            D_801E917C = 0;
    }
    if (D_801E917C == 1) {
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
        if (draw_second_layer) {
            SYNC();
            SYNC();
            COMBAT_DRAW_PAIR(0xE3000A01, 0x100000);
            SYNC();
            COMBAT_DRAW_PAIR(0xE200001C, 0x0C1841C8);
            COMBAT_DRAW_PAIR(0xFCFF9BFF, 0xFFFD7E38);
            COMBAT_DRAW_PAIR(0xFB000000, 255);
            SELECT_MARKER_TILE(0x2a);
            func_00133EA0(0x0218E9B4, 0, 0x2b);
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
        if (D_801E9178 == 2 && D_801F0BAC == 0) {
            SELECT_MARKER_TILE(0x26);
            func_0004cb6c(left + 2, top + 2, right + 2, bottom + 2, 0, 0, 0);
        }
        break;
    case 3:
        if (D_801E917C == 0) {
            SELECT_MARKER_TILE(0x1b);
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
        SELECT_MARKER_TILE(0x24);
        func_0004cb6c(x - 8, y - 8, x + 15 - 8, y + 15 - 8, 0, 0, 0);
        break;
    default:
        return;
    }
    COMBAT_DRAW_PAIR(0xFB000000, 255);
}
