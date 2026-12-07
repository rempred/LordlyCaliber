#include "game/cold_boot_loader_79730.h"
#include "game/combat_draw_commands.h"

typedef struct { u8 values[4]; } LoaderFrameOrder;
extern const LoaderFrameOrder D_801A8214;

void func_000819ec(s32 x, s32 y)
{
    LoaderFrameOrder order = D_801A8214;
    s32 tile = D_80197AF8->direction * 3 + order.values[(D_80197AF8->frame / 6) % 4];

    COMBAT_DRAW_PAIR(0xE3001001, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xFD180000, (u32)(D_80197AF8->buffer04 + 0x1068));
    COMBAT_DRAW_PAIR(0xF5180000, 0x07000130);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x07057200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5180400, 0x130);
    COMBAT_DRAW_PAIR(0xF2000000, 0x1C028);
    func_0007e7ac(x - 8, y, 11);
    COMBAT_DRAW_PAIR(0xFD180000, (u32)((u8 *)D_80197AF8->buffer34 + (tile << 12)));
    COMBAT_DRAW_PAIR(0xF5180000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5181000, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C07C);
    func_0007e7ac(x - 16, y - 24, 10);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
}
