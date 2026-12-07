#include "game/scenario_loader_1a4c10.h"
#include "game/cutscene_panels.h"
#include "game/cold_boot_loader_options.h"
#include "game/icon_coordinate.h"

extern LoaderOption D_80219420[13];
extern s16 D_80219634, D_80219636, D_80219638, D_8021963A;
extern s32 D_80214F4C;
extern u8 *D_80219640;
void func_001524F4(s32 x0, s32 y0, s32 x1, s32 y1);
void func_001520E0(void *palette, void *image, u16 width, u16 height, u16 mode);
extern void *D_80219500[];
void func_000523b4(s32 alpha);
void func_0004ef34(void *text, s32 x, s32 y);
void func_00057b2c(s32 left, s32 y, s32 right, s32 selected, s32 count);
void func_000577a0(s32 x, s32 y);

void func_001A5388(Panel *panel, s32 index)
{
    s32 i, row_index, x, y, text_x, offset;
    s16 alpha = *(s16 *)((u8 *)panel + 0x18 + index * 2);
    if (!alpha)
        return;
    x = panel->field2C;
    y = panel->field30;
    func_000523b4(alpha);
    row_index = 0;
    for (i = 0; i <= D_80219636; i++) {
        LoaderOption *rows = D_80219420;
        row_index += !rows[i].enabled;
    }
    {
        s32 skipped = row_index;
        row_index = D_80219636 + skipped;
    }
    for (i = 0; i < D_80219638; i++, row_index++) {
        LoaderOption *row = &D_80219420[row_index];
        s32 row_y;
        offset = i * 16 + 6;
        while (!row->enabled) {
            row_index++;
            row = &D_80219420[row_index];
        }
        row_y = y + offset;
        func_0004ef34(row->text, x + 18, row_y);
        if (row->flags & 0x80) {
            func_00057b2c(x + 152, row_y, x + 190, row->saved - row->first, row->last - row->first + 1);
            text_x = x + 194;
        } else
            text_x = x + 152;
        func_0004ef34(D_80219500[(row->flags & 0x7F) + row->saved - row->first], text_x, y + offset);
    }
    {
        s32 *rect = (s32 *)((u8 *)panel + 0x7C);
        s32 phase;
        func_001524F4(rect[0] - 4, rect[1] - 4, rect[2] + 8, rect[3]);
        D_80214F4C++;
        D_80214F4C %= 8;
        if (D_80214F4C < 4)
            phase = D_80214F4C;
        else
            phase = 7 - D_80214F4C;
        {
            s32 cursor_x = phase - 4;
            s32 cursor_y = (D_80219634 - D_80219636) * 16 + 8;
            func_000577a0(x + cursor_x, y + cursor_y);
        }
    }
    func_001520E0(D_80219640 + 0x80, D_80219640 + 0x340, 48, 16, 0);
    func_00151F40(x + 88, y - 3, 0x5B);
    if (D_80219638 <= D_8021963A)
        func_000535d0(panel, D_80219636, D_80219638, D_8021963A, panel->field34 - 3, panel->field30 + 4,
                      panel->field38 - 12);
}
