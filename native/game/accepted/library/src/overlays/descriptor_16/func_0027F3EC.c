#include "game/ovl16_list.h"

#define SUBPIXEL(value) ((u32)(s32)((value) * 4.0f) & 0xFFF)

void func_0027F3EC(Obj27 *object)
{
    Panel *panel = object->win;
    Ovl16List *list = (Ovl16List *)&object->w18;
    s16 x = panel->field2C;
    s16 y = panel->field30;
    Ovl16Gfx *scissor;
    s16 slot;

    y += 3;
    ovl16_emit(0xE7000000, 0);
    scissor = gTitleCardDisplayListCursor++;
    scissor->command = 0xED000000 | SUBPIXEL(object->win->field30 < 0 ? 0 : object->win->field30);
    scissor->argument = ((object->win->field34 == 320 ? 319 * 4 : SUBPIXEL(object->win->field34)) << 12) |
                        (object->win->field38 == 240 ? 239 * 4 : SUBPIXEL(object->win->field38));
    ovl16_emit(0xE7000000, 0);
    for (slot = 0; slot < 5; slot++) {
        Ovl16ListEntry *entry = list->entries[slot];
        if (ovl16_entry_mark(list, entry)) {
            if (slot == *(s16 *)((u8 *)object + 0x10)) {
                u8 kind = class_get_unit_size(entry->primary_class_id.bytes.low, entry->secondary_class_id.bytes.low);
                if (kind == 2) {
                    y += 7;
                } else {
                    y += 8;
                }
                ovl16_draw_cursor(x - 16, y + 2, 1);
                break;
            }
            if (class_get_unit_size(entry->primary_class_id.bytes.low, entry->secondary_class_id.bytes.low) == 2) {
                y += 28 + 8;
            } else {
                y += 24 + 12;
            }
        }
    }
}
