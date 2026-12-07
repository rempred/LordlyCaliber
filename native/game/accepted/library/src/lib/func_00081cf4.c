#include "game/cold_boot_loader_79730.h"
#include "game/combat_draw_commands.h"

typedef struct { u8 values[10]; } NodeList;
typedef struct { u8 values[4]; } FrameList;
extern const NodeList D_801A8218;
extern const FrameList D_801A8224;
extern u8 D_80196A86[], D_80196A93[];

#define QUARTER(v) ((s16)((v) * 4))
#define EDGE(v) ((u32)(QUARTER(v) > 0 ? QUARTER(v) : 0) & 0xFFF)
#define STEP(v) (((s32)QUARTER(v) * 1024) >> 7)
#define NEGATIVE(v) ((v) < 0 ? (v) : 0)

static inline void draw_node(s32 x, s32 y, s32 height)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | (EDGE(x + 16) << 12) | EDGE(y + height), (EDGE(x) << 12) | EDGE(y));
    COMBAT_DRAW_PAIR(0xE1000000,
        ((u32)(0 - (QUARTER(x) < 0 ? NEGATIVE(STEP(x)) : 0)) << 16) |
        ((0 - (y * 4 < 0 ? NEGATIVE(STEP(y)) : 0)) & 0xFFFF));
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_00081cf4(s32 left, s32 top)
{
    NodeList list = D_801A8218;
    FrameList frames = D_801A8224;
    s32 i, j, x, y;
    u8 kind;
    s32 listed;
    u8 *image, *palette;
    for (i = 0; i < 40; i++) {
        if (D_801A7510[i].x) {
            listed = 0;
            for (j = 0; j < 10; j++) {
                if (list.values[j] - 1 == i) {
                    listed++;
                    break;
                }
            }
            x = left + D_801A7510[i].x - 4;
            y = top + D_801A7510[i].y - 8;
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
            COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
            switch (kind = (D_80196A86[i / 4] >> ((i & 3) * 2)) & 3) {
            case 0: break;
            case 1:
                if (listed) {
                    palette = D_80197AF8->buffer04 + 0x140;
                    image = D_80197AF8->buffer04 + 0xF68;
                } else {
                    palette = D_80197AF8->buffer04 + 0x100;
                    image = D_80197AF8->buffer04 + (0xCB0 + ((i + D_80197AF8->frame / 6) % 3) * 128);
                }
                func_0007e4f0(palette, image, 16, 16, 0);
                draw_node(x, y, 16);
                break;
            case 2:
                {
                    s32 height = 16;
                    if (listed) {
                        palette = D_80197AF8->buffer04 + 0x160;
                        image = D_80197AF8->buffer04 + 0xFE8;
                    } else {
                        u32 phase;
                        palette = D_80197AF8->buffer04 + 0x120;
                        image = D_80197AF8->buffer04 + 0xE30;
                        phase = D_80197AF8->frame;
                        phase %= 90;
                        if (phase < 4) image += frames.values[phase] * 104;
                        height = 13;
                    }
                    func_0007e4f0(palette, image, 16, height, 0);
                    draw_node(x, y, height);
                }
                break;
            }
            if (kind != 3 && ((D_80196A93[i / 8] >> (i & 7)) & 1)) {
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE3001001, 0);
                COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
                COMBAT_DRAW_PAIR(0xFD180000, (u32)(D_80197AF8->buffer04 + 0x4888));
                COMBAT_DRAW_PAIR(0xF5180000, 0x07000100);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x0727F080);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5181000, 0x100);
                COMBAT_DRAW_PAIR(0xF2000000, 0x7C04C);
                if (listed) func_0007e7ac(x + 10, y + 4, 21);
                else if (kind == 1) func_0007e7ac(x + 8, y + 4, 21);
                else func_0007e7ac(x + 8, y, 21);
            }
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    }
}
