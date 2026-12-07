#include "game/loader_scene.h"
#include "game/cutscene_panels.h"

void func_000523b4(s32 alpha);
void func_0004f2ac(u8 *text, s32 x, s32 y);
void func_000577a0(s32 x, s32 y);

void func_002A52B0(Panel *panel, s32 index)
{
    s16 row;
    s32 line_y;
    s16 alpha = ((s16 *)((u8 *)panel + 0x18))[index];
    if (alpha) {
        PanelContent *content = panel->content;
        s32 x = panel->field2C;
        s32 y = panel->field30;
        s32 offset = (s8)panel->field22 * 16 + 4;
        func_000523b4(alpha);
        for (row = 0; row < 4; row++) {
            line_y = row * 16 + 6;
            func_0004f2ac(content->rows[row], x + 24, y + (s32)line_y);
        }
        func_000577a0(x + 4, y + offset);
    }
}
