#include "game/ovl09_draw.h"
#include "game/panel_constructor.h"

extern u8 D_80214C30[];
extern s8 *D_80214AF8[];
s32 strlen(const s8 *);

void func_0015F504(s32 top, u8 first, u8 style)
{
    s32 i = 0;
    s32 count = D_80214C30[(u8)first];
    s32 max_width = 0;
    s32 center, left, width, bytes;
    s32 anchor;
    Panel *panel;
    for (; i < count; i++) {
        bytes = strlen(D_80214AF8[(u8)first + i]);
        bytes = bytes / 2 + (bytes & 1);
        if (max_width < bytes) max_width = bytes;
    }
    bytes = max_width;
    anchor = top + 4;
    center = anchor + count * 8;
    width = bytes * 11;
    left = (311 - width) / 2;
    panel = func_00051eb0(0x100, 0, func_0015E754, 156, center - 4, 164, center + 4,
                         left, top, left + width + 9, top + count * 16 + 8);
    panel->field22 = first;
    panel->field23 = style;
}
