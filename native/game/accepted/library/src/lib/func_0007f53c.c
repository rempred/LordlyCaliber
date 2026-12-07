#include "game/cold_boot_loader_79730.h"
#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"
#include "game/cold_boot_loader_options.h"

extern void *D_801A7798[];
void func_000523b4(s32 alpha);
void func_0004ef34(void *text, s32 x, s32 y);
void func_00057b2c(s32 left, s32 y, s32 right, s32 selected, s32 count);
void func_000577a0(s32 x, s32 y);

void func_0007f53c(Panel *panel, s32 index)
{
    s32 i, rowIndex, x, y, textX, offset;
    s16 alpha = *(s16 *)((u8 *)panel + 0x18 + index * 2);
    if (!alpha) return;
    x = panel->field2C;
    y = panel->field30;
    func_000523b4(alpha);
    rowIndex = 0;
    for (i = 0; i <= (u16)D_80197AF8->first; i++) {
        LoaderOption *rows = D_801A76B8;
        rowIndex += !rows[i].enabled;
    }
    {
        s32 skipped = rowIndex;
        rowIndex = D_80197AF8->first + skipped;
    }
    for (i = 0; i < D_80197AF8->visibleRows; i++, rowIndex++) {
        LoaderOption *row = &D_801A76B8[rowIndex];
        s32 rowY;
        offset = i * 16 + 6;
        while (!row->enabled) {
            rowIndex++;
            row = &D_801A76B8[rowIndex];
        }
        rowY = y + offset;
        func_0004ef34(row->text, x + 18, rowY);
        if (row->flags & 0x80) {
            func_00057b2c(x + 152, rowY, x + 190, row->saved - row->first, row->last - row->first + 1);
            textX = x + 194;
        } else textX = x + 152;
        func_0004ef34(D_801A7798[(row->flags & 0x7F) + row->saved - row->first], textX, y + offset);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    {
        s32 offset = (D_80197AF8->cursor - (u16)D_80197AF8->first) * 16;
        offset += 8;
        func_000577a0(x - 2, y + offset);
    }
    func_0007e4f0(D_80197AF8->buffer04 + 0x80, D_80197AF8->buffer04 + 0x340, 48, 16, 0);
    func_0007e7ac(x + 88, y - 3, 4);
    if (D_80197AF8->visibleRows <= D_80197AF8->totalRows)
        func_000535d0(panel, D_80197AF8->first, D_80197AF8->visibleRows, D_80197AF8->totalRows,
                      panel->field34 - 3, panel->field30 + 4, panel->field38 - 12);
}
