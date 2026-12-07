#include "game/cold_boot_loader_panels.h"

typedef struct { s16 x, y; u8 right, left, down, up; u16 flags; } Marker;
typedef struct { Marker *markers; u8 current, field05; u8 pad06[2]; u32 key; } MarkerList;
extern u8 D_80213EA4[];
extern MarkerList D_80213EA0[];
extern u8 D_80213EEC, D_801939D4, D_801939D3, D_801F36A0;
extern s32 D_801F401C;
extern u16 *D_801F0CA0, *D_800C4BDC, *D_800C4C4C;
s32 func_0015E498(u8 kind);
void func_0015DF10(u32 sound);

void func_0015E02C(u8 selector)
{
    u8 current, before, selection;
    s32 index, offset;
    Marker *markers;
    Panel *panel;
    D_80213EEC++;
    markers = D_80213EA0[selector].markers;
    current = D_80213EA0[selector].current;
    if ((*D_800C4BDC & *D_801F0CA0) && !func_0005526c(0x300)) {
        u16 flags = markers[current].flags;
        s32 key = flags & 0x4000 ? func_0015E498((u8)flags) : D_80213EA0[selector].key | (u8)flags;
        D_801939D3 = D_801F36A0 & 1;
        D_801939D4 = D_801F401C;
        func_00054e24(key | 0x30000, 0x200, 152, 142, 168, 158, 24, 130, 296, 170);
        panel = func_0005526c(0x300);
        panel->content->field5F4 = 2;
        panel->content->field5F0 = 255;
        func_0015DF10(16);
        return;
    }
    panel = func_0005526c(0x300);
    if (panel) {
        if (panel->content->field5F0 == 255) panel->content->field5F0 = 0;
        return;
    }
    before = D_80213EA0[selector].current;
    if (*D_800C4BDC & 0x4000) {
        D_80213EA0[selector].current = D_80213EA0[selector].field05 = 0;
    } else if (*D_800C4C4C & 0x200) {
        D_80213EA0[selector].current = markers[current].left;
    } else if (*D_800C4C4C & 0x100) {
        D_80213EA0[selector].current = markers[current].right;
    } else if (*D_800C4C4C & 0x800) {
        D_80213EA0[selector].current = markers[current].up;
    } else if (*D_800C4C4C & 0x400) {
        D_80213EA0[selector].current = markers[current].down;
    }
    index = selector;
    offset = index * 12;
    if (before != ((MarkerList *)((u8 *)D_80213EA0 + offset))->current) func_0015DF10(2);
    selection = ((MarkerList *)((u8 *)D_80213EA0 + offset))->current;
    if (selection & 128) {
        if (index == 0) {
            if (D_801F36A0 & 4) D_80213EA0[0].current = D_80213EA4[0] & 127;
            else D_80213EA0[0].current = 5;
        } else {
            u8 target;
            if ((index == 2) | (index == 4)) target = (D_801F36A0 & 4) ? selection & 127 : 1;
            else target = selection & 127;
            ((MarkerList *)((u8 *)D_80213EA0 + offset))->current = target;
        }
    }
}
