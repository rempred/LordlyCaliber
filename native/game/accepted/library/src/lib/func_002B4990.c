#include "game/dispatch_edges.h"

extern u8 D_8022A997;
extern s32 func_0029A7C4(u8 slot, s32 kind, s32 sub, s32 mode, s32 x, s32 y,
                         s32 layer, s32 time, s32 flags);

void func_002B4990(s32 kind)
{
    s32 index;
    s32 slot;
    s32 layer;
    DispatchEdges *state = D_8022A970;
    if (state->active == 1) return;
    index = 0;
    layer = 2;
    slot = 29;
    while (index < 4) {
        s32 x, y;
        x = y = 0;
        if (index == 1) goto left;
        if (index < 2) {
            if (index == 0) goto top;
        } else {
            if (index == layer) goto right;
            if (index == 3) goto bottom;
        }
        goto positioned;
    top:
        if (D_8022A970->height >= 191) {
            x = 0;
            y = -84;
        }
        goto positioned;
    left:
        if (D_8022A970->width >= 281) {
            y = 0;
            x = -124;
        }
        goto positioned;
    right:
        if (D_8022A970->width >= 281) {
            y = 0;
            x = 124;
        }
        goto positioned;
    bottom:
        if (D_8022A970->height >= 191) {
            x = 0;
            y = 84;
        }
    positioned:
        if ((x != 0) | (y != 0)) {
            func_0029A7C4(slot, kind, 700, index, x, y, layer, 100, 0);
        }
        D_8022A970->entries[index++] = g_cutscene_scene_manager->records[slot--];
    }
    D_8022A970->active = 1;
    D_8022A997++;
    if (D_8022A970->width < 281) D_8022A970->mask &= 0x42;
    if (D_8022A970->height < 191) D_8022A970->mask &= 0x18;
}
