#include "game/ovl16_list.h"

void func_0027F0EC(Obj27 *object)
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
            func_0004ef34((void *)func_0027A06C(slot), x + 30, y + 2);
            if (class_get_unit_size(entry->primary_class_id.bytes.low, entry->secondary_class_id.bytes.low) == 2) {
                y += 28 + 8;
            } else {
                y += 24 + 12;
            }
        }
    }
}
