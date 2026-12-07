#include "overlays/descriptor_18_panels.h"
#include "overlays/descriptor_18_clip_rect.h"

extern void bzero(void *, s32);
extern u16 func_0004f3c8(s8 *);

void *func_001C216C(s32 index, void *text, s32 x, s32 y, u8 flags) {
    ScriptPanel *slot;
    Panel *panel;
    PanelCallback callback;
    u8 mode;
    u16 kind;
    if (index >= 4) {
        for (;;) {}
    }
    slot = &D_8022A698[index];
    if (slot->panel) {
        for (;;) {}
    }
    bzero(slot, sizeof(*slot));
    slot->text = text;
    slot->x = x;
    slot->y = y;
    slot->width = func_0004f3c8(slot->text) + 16;
    slot->flags = flags;
    if (flags & 1) {
        slot->target_width = slot->width;
        if (!(flags & 2)) slot->target_width -= 16;
        slot->target_alpha = 255;
        slot->state = 1;
    } else {
        slot->current_width = slot->width;
        if (!(flags & 2)) slot->current_width -= 16;
        slot->current_alpha = 255;
        slot->state = 0;
    }
    if (flags & 2) {
        mode = 0;
        callback = func_001C1D00;
        kind = index | 0x5400;
    } else {
        callback = func_001C15C4;
        mode = 3;
        kind = index | 0x5400;
    }
    panel = func_00051f74(kind, mode, callback, 0, 0, 0, 0);
    slot->panel = panel;
    panel->field26 = 0;
    return slot;
}

extern s16 D_8022A718, D_8022A71A, D_8022A71C;
static void func_001C22CC(s16 left, s16 top, s16 right, s16 bottom) {
    D_8022A718 = left;
    D_8022A71A = top;
    D_8022A71C = right;
    D_8022A71E = bottom;
}
