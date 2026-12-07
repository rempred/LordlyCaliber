#include "game/scenario_1a9290.h"
#include "game/panel_constructor.h"
#include "game/combat_draw_commands.h"
#include "game/boot_command_stream.h"

extern u8 D_8021E03C[][3], D_8021E03D[][3], D_8021E03E[][3], D_8021E108[][20];
extern u8 D_8021E1E2, D_8021E1E3, D_8021E1E4, D_8021E1E5, D_8021E1E6, D_8021E1E7, D_801F0BD1;
extern u16 D_801F4020, D_801F0B50;
extern void *D_801EB2AC[], *D_801EB2B0, *D_801EB2B4, *D_801EB2B8, *D_801EB2BC, *D_801EB2C0;
extern Panel *D_801EB284;
extern s8 *D_801ED42C;
extern void func_001466E4(u32), func_00132B80(s32);
extern u16 func_0004f3c8(s8 *);
extern void func_001AF754(Panel *, s32), func_0015DF10(u32), func_001324E8(void);

#define PAIR COMBAT_DRAW_PAIR
#define Y_COORD(y) (((u32)(y) * 4) & 0xFFF)
#define RELEASE(frame) boot_command_stream_resource_node_dispatch(0x0218E9B4, 21, -20, frame)

void func_001B044C(void)
{
    s32 center = 160;
    s32 y = (255 - D_8021E03D[D_8021E1E2][0]) / 12 + 92;
    PAIR(0xE7000000, 0);
    PAIR(0xE200001C, 0x005041C8);
    PAIR(0xFCFF9BFF, 0xFF34FE7F);
    PAIR(0xE3001201, 0x2000);
    PAIR(0xE3001001, 0);
    PAIR(0xFB000000, D_8021E03D[D_8021E1E2][0]);
    PAIR(0xFD180000, (u32)D_801EB2AC[D_8021E03E[D_8021E1E2][0] >= 10 ? D_8021E03E[D_8021E1E2][0] - 10 : D_8021E03E[D_8021E1E2][0]]);
    PAIR(0xF5180000, 0x07094150);
    PAIR(0xE6000000, 0);
    PAIR(0xF3000000, 0x073FF080);
    PAIR(0xE7000000, 0);
    PAIR(0xF5181000, 0x94150);
    PAIR(0xF2000000, 0x7C07C);
    PAIR(0xE7000000, 0);
    PAIR(0xE4000000 | (Y_COORD(center + 16) << 12) | Y_COORD(y + 32), (Y_COORD(center - 16) << 12) | Y_COORD(y));
    PAIR(0xE1000000, (D_8021E03E[D_8021E1E2][0] >= 10) << 26);
    PAIR(0xF1000000, 0x04000400);
    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);

    if (++D_8021E1E3 >= (u32)(D_8021E03C[D_8021E1E2][0] >> 1)) {
        D_8021E1E3 = 0;
        if (++D_8021E1E2 >= 36U && D_801F4020) D_8021E1E2 = 27;
    }
    if (!D_8021E03D[D_8021E1E2][0]) {
        if (D_801EB284 == 0) {
            u16 item;
            func_001466E4(0);
            item = D_801F0B50;
            if (item) func_00132B80(item);
            else {
                s32 width = func_0004f3c8(D_801ED42C);
                s32 half_width = width >> 1;
                D_801EB284 = func_00051eb0(4, 0, func_001AF754, 158, 126, 162, 130, 156 - half_width, 118, 164 + half_width, 138);
                func_0015DF10(0x2D3);
                D_801F0B50 = item;
            }
        }
        D_8021E1E5 += 32;
        if (D_8021E1E5 >= (u32)(D_8021E108[D_8021E1E4][0] >> 1)) {
            D_8021E1E4++;
            D_8021E1E5 = 0;
        }
        if (D_8021E108[D_8021E1E4][0] == 255) {
            D_8021E1E4 = 6;
            D_8021E1E5 = 0;
            if (D_8021E1E6 >= 64) D_8021E1E6 -= 64; else D_8021E1E6 = 0;
            if (D_8021E1E7 >= 16) D_8021E1E7 -= 16; else D_8021E1E7 = 0;
        } else {
            D_8021E1E7 = D_8021E1E7 >= 224 ? 255 : D_8021E1E7 + 32;
        }
    }
    if (D_8021E03C[D_8021E1E2][0] == 255) {
        D_8021E1E3 = 0;
        if (D_8021E1E6 == 0 && D_801F0BD1 == 0) {
            func_001324E8();
            D_8021E1E2 = 0;
            D_8021E1E3 = 0;
            D_8021E1E4 = 0;
            D_8021E1E5 = 0;
            D_8021E1E6 = 255;
            D_8021E1E7 = 0;
            RELEASE(0);
            RELEASE(1);
            RELEASE(2);
            RELEASE(3);
            RELEASE(4);
            RELEASE(5);
            D_801EB2AC[0] = 0;
            D_801EB2B0 = 0;
            D_801EB2B4 = 0;
            D_801EB2B8 = 0;
            D_801EB2BC = 0;
            D_801EB2C0 = 0;
        }
    }
}
