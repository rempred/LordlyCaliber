#include "game/ovl16_list.h"

void func_00280460(Panel *panel, int selector);

s32 func_0027F778(void *record)
{
    Obj27 *object = record;
    Ovl16List *list = (Ovl16List *)&object->w18;
    s16 slot;
    s16 any = 0;

    object->h = 0;
    list->flags ^= list->flags;
    list->flags |= 3;
    for (slot = 0; slot < 5; slot++) {
        if (ovl16_entry_mark(list, list->entries[slot]) != 0) {
            Ovl16ListEntry *entry = list->entries[slot];
            if (class_get_unit_size(entry->primary_class_id.bytes.low, entry->secondary_class_id.bytes.low) == 2) {
                object->h += 28 + 8;
            } else {
                object->h += 24 + 12;
            }
            any = 1;
        }
    }
    if (!any) {
        return 0;
    }
    object->h += 11;
    (*(s16 *)((u8 *)object + 0x10)) = 0;
    object->w = 124;
    object->x = 30;
    object->y = 230 - object->h;
    for (slot = 0; slot < 5; slot++) {
        if (ovl16_entry_mark(list, list->entries[(*(s16 *)((u8 *)object + 0x10))])) {
            break;
        }
        ((*(s16 *)((u8 *)object + 0x10)))++;
    }
    object->fn = func_00280460;
    object->win = 0;
    return 1;
}
