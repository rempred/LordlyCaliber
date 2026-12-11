#include "game/ovl18_table_panels.h"

extern s32 D_801F0DE0, D_80196F58;

void func_001C55E8(void)
{
    u32 selected = 0;
    u32 index;
    Panel *panel;

    if (D_801F0DE0 == 4) {
        for (index = 0; index < 6; index++) {
            if (D_8022D0C0[index].key.id == D_80196F58) {
                selected = index;
                break;
            }
        }
    }
    if (selected) {
        D_802305C5 = 0;
        func_001C3EBC(selected);
    } else {
        D_802305C4 = 0;
        D_802305C6.index = 0;
        panel = panel_find_by_id(0x5600);
        if (panel) {
            panel_destroy(panel);
        }
        func_001C4298();
    }
}
