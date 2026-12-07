#include "game/selection_display_rows.h"

extern s32 D_80214E70;

u8 func_001586AC(SelectionDisplayRow *rows, u8 first, u8 count)
{
    u8 i;
    D_80214E70 = 0;
    for (i = 0; i < count; i++, first++) {
        rows[i].record = D_80213778->mode_three_rows[first].record;
        rows[i].field04 = D_80213778->mode_three_rows[first].marker_flags & 0x80;
        rows[i].source_index = D_80213778->mode_three_rows[first].source_index;
        rows[i].field06 = D_80213778->mode_three_rows[first].field_05;
        rows[i].flags = D_80213778->mode_three_rows[first].marker_flags & 1;
        if ((rows[i].source_index & 0x80) && rows[i].source_index < 0xFE) D_80214E70 = 1;
        if (rows[i].flags) rows[i].field06 = 255;
        if (D_80213778->mode_three_rows[first].label_flags) rows[i].source_index = 255;
        if (D_80213778->mode_three_rows[first].marker_flags & 2) rows[i].field04 |= 1;
    }
    return 0;
}
