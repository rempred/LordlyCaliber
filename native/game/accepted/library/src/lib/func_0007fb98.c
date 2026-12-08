#include "game/cold_boot_loader_79730.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"
#include "game/cold_boot_loader_panels.h"
#include "game/army_records.h"

void func_000523b4(s32 alpha);

void func_0004ef34(void *text, s32 x, s32 y);
void func_000577a0(s32 x, s32 y);

void func_0007fb98(Panel *panel, s32 index)
{
    s16 alpha = *(s16 *)((u8 *)panel + index * 2 + 0x18);
    if (alpha) {
        s32 x = panel->field2C, y = panel->field30;
        s32 i;
        s32 row;
        func_000523b4(alpha);
        row = (u16)D_80197AF8->field31C;
        for (i = 0; i < (u16)D_80197AF8->field31E; i++, row++) {
            if (i < D_80197AF8->squadCount) {
                s32 numberY, textY;
                numberY = i * 16 + 10;
                textY = i * 16 + 6;
                COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
                func_0007e4f0((u8 *)D_80197AF8->buffer10 + 0x2A0, (u8 *)D_80197AF8->buffer0C + 0x948, 64, 64, 0);
                func_0008265c(x + 16, y + numberY, g_squad_records[D_80197AF8->squads[row].squad].number, -2);
                func_0004ef34(g_player_character_records[g_squad_records[D_80197AF8->squads[row].squad].members[0]].record.name, x + 32, y + textY);
            }
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        {
            s32 offset = (D_80197AF8->field31A - (u16)D_80197AF8->field31C) * 16;
            offset += 8;
            func_000577a0(x - 2, y + offset);
        }
        COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)D_80197AF8->buffer10 + 0x4E0));
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFD500000, (u32)((u8 *)D_80197AF8->buffer0C + 0x3C48));
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x0703F400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5400400, 0);
        COMBAT_DRAW_PAIR(0xF2000000, 0x7C01C);
        func_0007e7ac(x + 32, y - 3, 0);
        if ((u16)D_80197AF8->field31E <= (u16)D_80197AF8->lastSquad)
            func_000535d0(panel, D_80197AF8->field31C, D_80197AF8->field31E, D_80197AF8->lastSquad,
                          panel->field34 - 3, panel->field30 + 4, panel->field38 - 12);
    }
}
