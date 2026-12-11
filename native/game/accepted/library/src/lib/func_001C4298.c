#include "game/ovl18_table_panels.h"

extern s32 D_801F0DE0;

extern TablePanel D_8022D124[];
extern u8 D_8022A821;
extern void func_001BA074(u16 id, u8 value);

void func_001C4298(void)
{
    u32 index;

    switch (D_802305C5) {
    case 0:
        for (index = 0; index < 4; index++) {
            if (D_801F0DE0 == D_8022D124[index].key.mode)
                break;
        }
        if (index < 4) {
            if ((D_801F0DE0 != 40) & (D_801F0DE0 != 37)) {
                void *data = D_8022D124[index].data;
                u16 width = D_8022D124[index].width;
                u16 height = D_8022D124[index].height;
                s16 x = D_8022D124[index].x, y = D_8022D124[index].y;
                Panel *panel = func_00051eb0(0x102, 0, func_00052484, x, y, width, height, x, y,
                                             width, height);
                *(void **)(panel->padD4 + 12) = data;
                func_000566f4(panel, 0x52057);
                panel->content->field5F4 = 2;
                func_001BA074(0x102, 1);
            }
        }
        D_802305C5 = 1;
        if (D_801F0DE0 == 36)
            D_8022A821 = 1;
        break;
    case 1:
    case 2:
    case 3:
    case 4:
    case 5: {
        u8 *state = &D_802305C5;
        (*state)++;
    } break;
    case 6:
        if (!panel_find_by_id(0x102)) {
            D_802305C5 = 7;
            if (D_801F0DE0 == 36)
                D_8022A821 = 2;
        }
        break;
    case 7:
        break;
    }
    if (D_802305C5 < 7 && ((D_801F0DE0 != 40) & (D_801F0DE0 != 37))) {
        mask_panel_inputs(0xFF3F);
    }
}
