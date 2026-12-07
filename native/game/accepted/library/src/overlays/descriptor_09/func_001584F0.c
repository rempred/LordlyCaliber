#include "game/selection_display_rows.h"


u8 func_001584F0(SelectionDisplayRow *rows, u8 first, u8 count)
{
    u8 i;
    for (i = 0; i < count; i++, first++) {
        rows[i].record = D_80213778->list.units[first].record;
        rows[i].field04 = D_80213778->list.units[first].flags & 0x80;
        rows[i].source_index = D_80213778->list.units[first].index;
        rows[i].field06 = D_80213778->list.units[first].value;
        rows[i].flags = 0;
        if (D_80213778->list.units[first].flags & 1) {
            rows[i].field06 = 255;
            rows[i].flags |= 1;
        }
        if (D_80213778->list.units[first].flags & 2) rows[i].field04 |= 1;
    }
    return 0;
}
