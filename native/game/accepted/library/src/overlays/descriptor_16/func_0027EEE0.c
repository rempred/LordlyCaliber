#include "game/ovl16_list.h"

extern u8 *D_8022D104;
extern u8 *D_8022D100;
extern u8 *D_8022D120;
extern u8 D_8022C9D8[];
extern s32 g_player_goth;
void func_0027EEE0(Obj27 *object)
{
    Panel *panel = object->win;
    Ovl16List *list = (Ovl16List *)&object->w18;
    s16 x = panel->field2C;
    s16 y = panel->field30;
    s16 width = object->w;
    s32 right;
    s16 slot;

    ovl16_emit(0xDE000000, (u32)D_8022CAB8);
    y += 3;
    right = x + width;

    for (slot = 0; slot < 5; slot++) {
        Ovl16ListEntry *entry = list->entries[slot];
        s16 mark = ovl16_entry_mark(list, entry);
        if (mark != 0) {
            s16 baseY = y;
            s32 offset = class_get_unit_size(entry->primary_class_id.bytes.low, entry->secondary_class_id.bytes.low) == 2 ? 22 : 20;
            s32 cost;
            s16 palette;
            func_0027D050(D_8022D104 + 0x320, D_8022D100 + 0x2828, 48, 32, 2);
            func_0027D30C(right - 26, baseY + offset + 1, 12);
            cost = func_0027A0BC(slot);
            palette = ((u32)g_player_goth < cost);
            func_0027D050(palette * 64 + D_8022C9D8, D_8022D120, 80, 17, 2);
            func_0027D68C(right - 80, baseY + offset, cost, -7);
            if (class_get_unit_size(entry->primary_class_id.bytes.low, entry->secondary_class_id.bytes.low) == 2) {
                y += 28 + 8;
            } else {
                y += 24 + 12;
            }
        }
    }
}
