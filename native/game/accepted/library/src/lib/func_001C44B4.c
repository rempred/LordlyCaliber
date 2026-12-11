#include "game/ovl18_table_panels.h"

extern s32 D_801F0DE0;
#include "overlays/descriptor_18_script_records.h"

extern s32 D_8022A82C, D_802305C8;
extern u8 D_8022CF58[];

void func_001C44B4(void)
{
    Panel *panel;
    u16 input;
    u8 *record;

    switch (D_802305C4) {
    case 0:
        D_802305C4 = 2;
        D_802305C5 = 1;
        func_001BA4B0(0xC000);
        break;
    case 1:
        D_8022A82C = 0x89265651;
        D_802305C4 = 10;
        mask_panel_inputs(0xFF3F);
        break;
    case 2:
        D_802305C5 = D_801F0DE0 == 4;
        if (D_802305C8 != D_801F0DE0) {
            D_802305C8 = D_801F0DE0;
            mask_panel_inputs(0xFF3F);
            D_802305C4 = 5;
        } else if (D_802305C8 == 4) {
            input = D_800E8100;
            if (input & 0x8000) {
                mask_panel_inputs(0xFF3F);
                D_802305C4 = 3;
            } else if (input & 0x4000) {
                D_802305C4 = 6;
            }
            func_001BA4B0(0x4000);
        }
        break;
    case 3:
        mask_panel_inputs(0xFF3F);
        if (D_80196F58 == 15) {
            D_802305C5 = 0;
            D_802305C4 = 5;
        } else {
            D_802305C4 = 2;
        }
        {
            u16 *flags = &D_800E8100;
            *flags |= 0x8000;
        }
        break;
    case 5:
        mask_panel_inputs(0xFF3F);
        {
            s16 *counter = &D_802305C6.counter;
            if (++*counter >= 10) {
                *counter = 0;
                D_802305C4 = 2;
            }
        }
        break;
    case 6:
        panel = func_00051eb0(0x106, 0, func_00052484, 160, 18, 160, 18, 28, 18, 292, 60);
        *(void **)(panel->padD4 + 12) = D_8022CF58;
        func_000566f4(panel, 0x52057);
        panel->content->field5F4 = 2;
        {
            u8 *state = &D_802305C4;
            (*state)++;
        }
        mask_panel_inputs(0xFF3F);
        break;
    case 7:
        if (g_panel_list->fieldD4 == 0) {
            D_802305C4 = 8;
        } else if (g_panel_list->fieldD4 == 1) {
            D_802305C4 = 9;
        }
        mask_panel_inputs(0xFF3F);
        break;
    case 8:
        if (!panel_find_by_id(0x106))
            D_802305C4 = 1;
        mask_panel_inputs(0xFF3F);
        D_802305C5 = 0;
        break;
    case 9:
        if (!panel_find_by_id(0x106))
            D_802305C4 = 2;
        mask_panel_inputs(0xFF3F);
        break;
    case 10:
        break;
    }

    if (D_802305C5) {
        if (!*func_001BBFFC(1)) {
            record = func_001BBFB0(1);
            record[0] = 2;
            *(s16 *)(record + 2) = 171;
            *(s16 *)(record + 4) = 131;
            record[22] = 16;
            *(s16 *)(record + 6) = -24;
            *(s16 *)(record + 8) = -25;
            *(s16 *)(record + 10) = 24;
            *(s16 *)(record + 12) = 25;
            *(s16 *)(record + 14) = -17;
            *(s16 *)(record + 16) = -18;
            *(s16 *)(record + 18) = 17;
            *(s16 *)(record + 20) = 18;
        }
    } else if (*func_001BBFFC(1)) {
        *func_001BBFFC(1) = 0;
    }
}
