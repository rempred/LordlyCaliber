#include "game/stage_map_display.h"
#include "common/types.h"
#include "game/combat_draw_commands.h"

typedef struct {
    void *textures[3];
    void *first, *second;
    u8 formation[2][15];
    u8 offsets[2][24], speeds[2][24], closing[2];
    void *texture, *values;
} SquadScreen;
typedef struct { int x, y; } ScreenOrigin;

extern SquadScreen *D_801ED5C0;
extern void *D_801ED5B8, *D_801ED5BC;
extern int D_801ED5C4, D_801ED5C8, D_801F3678, D_801F3684;
extern ScreenOrigin D_801F0B94, D_801F0B78;
extern int D_801F0B7C;
extern u16 D_800E8100, *D_801F0CA0;
extern u8 D_8018F53C, D_801F3A48;
void *resource_free(void *);
u32 func_00022e60(void);
void func_0005c090(int, int);
int func_0005c110(int);
void func_0013581C(void);
void func_00135EE4(int, int);

#define FADE_OUT(opacity) { if ((opacity) >= 25) (opacity) -= 25; else (opacity) = 0; }
void func_001361FC(int first, int second)
{
    int slot;
    if (first == -1) {
        if (D_801ED5C0 == 0) {
            D_801ED5C4 = D_801ED5C8 = -1;
            return;
        }
        D_801ED5C0->closing[0] = 1;
        FADE_OUT(D_801F3678)
        if (D_801ED5C8 != -1) {
            D_801ED5C0->closing[1] = 1;
            FADE_OUT(D_801F3684)
        }
    } else if (second == -1 && D_801ED5C0 != 0) {
        D_801ED5C0->closing[1] = 1;
        FADE_OUT(D_801F3684)
    }
    D_8018F53C = 1;
    if (D_800E8100 & D_801F0CA0[11] || D_800E8100 & D_801F0CA0[10] || D_800E8100 & D_801F0CA0[2]) {
        if (func_0005c110(39)) func_0005c090(39, 0);
        else func_0005c090(39, 1);
    }
    if (D_801ED5C0 == 0) func_0013581C();
    else if (D_801ED5C0->closing[0] == 1) {
        if (first == -1) goto update_second;
        D_801ED5C0->closing[0] = 0;
        if (second != -1 && D_801ED5C0->closing[1] == 1) D_801ED5C0->closing[1] = 0;
    }
    if (first != -1) {
        func_00135EE4(first, 0);
        D_801ED5C4 = first;
    }
update_second:
    if (second != -1) {
        func_00135EE4(second, 1);
        if (D_801ED5C8 == -1) {
            D_801ED5C8 = second;
            D_801ED5C0->closing[1] = 0;
            for (slot = 0; slot < 24; slot++) {
                D_801ED5C0->offsets[1][slot] = D_801F0B7C + 92;
                D_801ED5C0->speeds[1][slot] = ((s32)func_00022e60() % 3) * 3 + 10;
            }
        }
    }
    if (D_801ED5C4 == -1) {
        if (D_801ED5C0 != 0) {
            resource_free(D_801ED5C0->textures[0]);
            resource_free(D_801ED5C0->textures[1]);
            resource_free(D_801ED5C0->textures[2]);
            resource_free(D_801ED5C0->texture);
            resource_free(D_801ED5C0->values);
            resource_free(D_801ED5C0);
            resource_free(D_801ED5B8);
            D_801ED5B8 = 0;
            resource_free(D_801ED5BC);
            D_801ED5BC = 0;
            D_801ED5C0 = 0;
            D_8018F53C = 0;
        }
    } else {
        SquadScreen *screen = D_801ED5C0;
        void *squad = screen->first;
        ScreenOrigin *origin = &D_801F0B94;
        int *opacity = &D_801F3678;
        u8 *speeds = screen->speeds[0], *offsets = screen->offsets[0];
        u8 *closing = &screen->closing[0];
next_side:
        {
            int moving = 0;
            for (slot = 0; slot < 24; slot++) moving += offsets[slot] != 0;
            if (!moving) {
                if (*opacity < 246) *opacity += 10;
                else *opacity = 255;
            }
            if (!*closing) {
                for (slot = 0; slot < 24; slot++) {
                    if (offsets[slot] >= speeds[slot]) offsets[slot] -= speeds[slot];
                    else if (offsets[slot] != 0) offsets[slot] = 0;
                }
            } else {
                for (slot = 0; slot < 24; slot++) {
                    if (offsets[slot] > 260 - origin->y - speeds[slot]) offsets[slot] = 280 - origin->y;
                    else offsets[slot] += speeds[slot];
                }
                for (slot = 0; slot < 24; slot++) {
                    if (offsets[slot] != 280 - origin->y) break;
                }
                if (slot == 24) {
                    if (squad == screen->first) D_801ED5C4 = -1;
                    else D_801ED5C8 = -1;
                }
            }
            if (squad == screen->second || D_801ED5C8 == -1) goto pulse;
            squad = screen->second;
            origin = &D_801F0B78;
            speeds = screen->speeds[1];
            opacity = &D_801F3684;
            offsets = screen->offsets[1];
            closing = &screen->closing[1];
            goto next_side;
        }
pulse:
        if (D_801F3A48 & 128) {
            if (!(--D_801F3A48 & 15)) D_801F3A48 &= 127;
        } else if ((++D_801F3A48 & 15) >= 5) D_801F3A48 |= 128;
    }
}

/* Clip the rectangle in signed 10.2 screen coordinates before packing its words. */
#define QUARTER(v) ((s16)((u32)(v) * 4))
#define CLIPPED(v) ((u32)(QUARTER(v) > 0 ? QUARTER(v) : 0) & 0xFFF)
#define NEGATIVE_PART(v) ((v) < 0 ? (v) : 0)
static void func_00136738(int x, int y, int value, int limit)
{
    int frame, s, t;
    if (value == limit) frame = 0;
    else if (value == 0) frame = 11;
    else {
        frame = 9 - value / (limit / 10);
        frame = frame >= 0 ? frame + 1 : 0;
    }
    t = ((frame % 6) * 256) | 32;
    s = ((frame / 6) * 640) | 32;
    COMBAT_DRAW_PAIR(0xE7000000, 0)
    COMBAT_DRAW_PAIR(0xE4000000 | (CLIPPED(x + 18) << 12) | CLIPPED(y + 8),
                     (CLIPPED(x) << 12) | CLIPPED(y + 1))
    COMBAT_DRAW_PAIR(0xE1000000,
        ((u32)(s - (QUARTER(x) < 0 ? NEGATIVE_PART(QUARTER(x) * 8) : 0)) << 16) |
        ((t - ((int)((u32)(y + 1) * 4) < 0 ? NEGATIVE_PART(QUARTER(y + 1) * 8) : 0)) & 0xFFFF))
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400)
    COMBAT_DRAW_PAIR(0xE7000000, 0)
}
