#include "game/descriptor_15_frame.h"

extern u8 D_801B8CF0[], D_801B8C80[], D_801B8C50[];
extern s32 D_801BA6EC, D_801BA6F0;
void func_001DF494(void);
void func_001DD0C8(void);
void func_001DEE0C(void);

static inline void draw_fade(s32 alpha)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8C50);
    COMBAT_DRAW_PAIR(0xFA000000, (u8)alpha);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE44FC3BC, 0);
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_001E0148(Descriptor15Frame *frame)
{
    D_801969B0 = frame->matrices + gCardMatrixCount;
    D_80197178 = frame->vertices + D_800E79E0;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDC080008, (u32)D_801B8CF0);
    func_001DF494();
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8C80);
    func_001DD0C8();
    func_001DEE0C();
    switch (D_801BA6EC) {
    case 0:
    case 1:
    case 16:
    case 17:
        draw_fade(255);
        break;
    case 2:
        draw_fade(255 - (s16)(D_801BA6F0 * 255 / 20));
        break;
    case 14:
    case 15:
        draw_fade(255 - (s16)(255 - D_801BA6F0 * 255 / 20));
        break;
    }
    COMBAT_DRAW_PAIR(0xD7000000, 0);
    gCardMatrixCount += D_801969B0 - (frame->matrices + gCardMatrixCount);
    D_800E79E0 += D_80197178 - (frame->vertices + D_800E79E0);
}
