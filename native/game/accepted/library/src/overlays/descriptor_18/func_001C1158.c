#include "overlays/descriptor_18_script_text.h"

extern void *resource_alloc(u32);
extern void bzero(void *, s32);

u8 *func_001C1158(s32 index, u8 *text, s32 flags, s16 left, s16 top, s16 right, s16 bottom,
                  s16 end_left, s16 end_top, s16 end_right, s16 end_bottom) {
    u8 mode;
    s16 spacing;
    ScriptResource *record, *last, *cursor;
    if ((u32)index >= 4) for (;;) {}
    record = &D_8022A4E0[index];
    if (record->panel) for (;;) {}
    bzero(record, sizeof(*record));
    last = 0;
    cursor = D_8022A650;
    if (cursor) {
        while (cursor->next) cursor = cursor->next;
        last = cursor;
    }
    if (last) last->next = record;
    else D_8022A650 = record;
    record->selection = 1;
    record->previous_selection = -1;
    record->interval = 1;
    record->index = index;
    record->flags = flags;
    record->text = text;
    record->field14 = flags & 0x20 ? 3 : 2;
    spacing = 2;
    if (flags & 0x20) spacing = 4;
    record->field20 = spacing;
    record->lines = (end_bottom - end_top) / 15;
    if (!record->lines) record->lines++;
    else if (record->lines > 4) record->lines = 4;
    record->capacity = 512;
    record->buffer = resource_alloc(record->capacity);
    bzero(record->buffer, record->capacity);
    mode = 3;
    if (flags & 0x20) mode = 8;
    record->panel = func_00051eb0(index | 0x5200, mode, func_001C061C,
                                  left, top, right, bottom, end_left, end_top, end_right, end_bottom);
    D_8022A838 = -1;
    return (u8 *)record;
}
