#include "overlays/descriptor_18_script_text.h"

#include "overlays/descriptor_18_text_tokens.h"

void func_001BFB2C(ScriptResource *record) {
    s32 row, cursor, kind, size;
    s32 scroll;
    record->used = 0;
    for (row = 0; (u32)row < 4; row++) record->rows[row] = 0;
    scroll = record->scroll;
    row = 0;
    cursor = 0;
    while (scroll != row) {
        kind = token_kind(record->text + cursor);
        row += kind == 2;
        cursor += func_001BF59C(record->text + cursor);
    }
    for (row = 0; row < record->lines; row++) {
        kind = token_kind(record->text + cursor);
        if (kind == 0) break;
        record->rows[row] = record->buffer + record->used;
        for (;;) {
            kind = token_kind(record->text + cursor);
            size = func_001BF59C(record->text + cursor);
            if (kind == 2) { cursor += size; record->buffer[record->used++] = 0; break; }
            if (kind == 1) {
                for (; size > 0; size--) record->buffer[record->used++] = record->text[cursor++];
            } else if (kind == 0) { record->buffer[record->used++] = 0; break; }
            else if (kind == 5) {
                for (; size > 0; size--) record->buffer[record->used++] = record->text[cursor++];
            } else cursor += size;
        }
    }
}
