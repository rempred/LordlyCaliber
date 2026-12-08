#include "game/ovl16_list.h"

void func_0027F234(Obj27 *object)
{
    Panel *panel = object->win;
    Ovl16List *list = (Ovl16List *)&object->w18;
    s16 x = panel->field2C;
    s16 y = panel->field30;
    s16 slot;

    ovl16_emit(0xDE000000, (u32)D_8022CAB8);
    y += 3;
    x += 5;
    for (slot = 0; slot < 5; slot++) {
        Ovl16ListEntry *entry = list->entries[slot];
        s16 mark = ovl16_entry_mark(list, entry);
        if (mark != 0) {
            s32 kind = class_get_unit_size(entry->primary_class_id.bytes.low, entry->secondary_class_id.bytes.low);
            func_0027D930(x, y + 1, kind);
            func_0027DF68(entry, x, y + 1, mark);
            if (mark == 1) {
                func_0027DB44(x - 15, y + 20, 12);
            } else if (mark == 2) {
                func_0027DB44(x - 7, y + 20, 4);
            }
            if (kind == 2) {
                y += 28 + 8;
            } else {
                y += 24 + 12;
            }
        }
    }
}
