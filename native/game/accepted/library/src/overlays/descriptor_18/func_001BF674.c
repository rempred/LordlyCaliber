#include "overlays/descriptor_18_script_text.h"

#include "overlays/descriptor_18_text_tokens.h"

static __inline__ s32 decimal_pair(const u8 *digits) {
    s32 tens = digits[0];
    s32 units = digits[1];
    return (tens - '0') * 10 + (units - '0');
}

s32 func_001BF674(ScriptResource *record) {
    s32 result = 0, line_ended = 0, bytes;
    u32 row_offset = (u8 *)record->rows - (u8 *)record;
    u8 *line_base = (u8 *)record + record->line * sizeof(*record->rows);
    u8 **row = (u8 **)(line_base + row_offset);
    if (!*row) {
        *row = record->buffer + record->used;
        record->buffer[record->used] = 0;
    }
    while (token_kind(record->text + record->cursor) == 5) {
        bytes = func_001BF59C(record->text + record->cursor);
        for (; bytes > 0; --bytes) record->buffer[record->used++] = record->text[record->cursor++];
        if (record->used >= record->capacity - 4) for (;;) {}
    }
    bytes = func_001BF59C(record->text + record->cursor);
    switch (token_kind(record->text + record->cursor)) {
    case 0: break;
    case 1:
        for (; bytes > 0; --bytes) record->buffer[record->used++] = record->text[record->cursor++];
        record->buffer[record->used] = 0;
        break;
    case 2:
        record->cursor += bytes;
        record->buffer[record->used++] = 0;
        line_ended = 1;
        record->line++;
        result = 1;
        record->total_lines++;
        if (record->line >= 4) result = 2;
        break;
    case 3:
        record->cursor += bytes;
        record->delay = decimal_pair(record->text + record->cursor);
        record->cursor += 2;
        break;
    case 4: result = 4; break;
    }
    if (record->line && record->line >= record->lines) result = 2;
    if (!record->text[record->cursor]) {
        if (!line_ended) record->total_lines++;
        if (record->total_lines % record->lines)
            record->total_lines = (record->total_lines / record->lines + 1) * record->lines;
        result = 3;
        record->buffer[record->used] = 0;
    }
    if (record->used >= record->capacity - 4) for (;;) {}
    return result;
}
