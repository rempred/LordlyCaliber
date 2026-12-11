#include "game/cutscene_panels.h"
#include "game/ovl02_dialogue.h"
#include "game/ovl14_names.h"

extern void *cutscene_find_character_by_class(s32 class_id);
extern s16 func_0028a8c4(s16 id);
extern s32 func_002962D8(s32 limit, s8 *text, s8 *end);
#include "game/boot_memory_copy.h"

extern u8 D_8023E0DC[];
extern s8 D_8023E040[];
extern s8 D_80196A58[];

static inline void write_decimal(s32 value, s8 *buffer) {
    s8 *out;
    u8 *digits;
    s32 number;
    s8 reversed[20];
    s32 count;
    s32 digit;

    out = buffer;
    digits = D_8023E0DC;
    number = value;
    for (count = 0; count < 20; count++) {
        if (number == 0) {
            out[count] = 0;
            break;
        }
        digit = number % 10;
        number /= 10;
        reversed[count] = digits[digit];
    }
    for (number = 0; number < count; number++) {
        out[number] = reversed[count - number - 1];
    }
}

#define TEXT_LIMIT 0x500
#define ROWS_OFFSET ((s32)(u32)&((PanelContent *)0)->rows)
#define ROW_SLOT(bias) (*(u8 **)(data + row_offset + (ROWS_OFFSET + (bias))))

#define END_TEXT_LINE() { \
    *cursor = 0; \
    cursor += 2; \
    ROW_SLOT(0) = cursor; \
    row_offset += sizeof(u8 *); \
    row_count++; \
    offset += 2; \
    if (row_count >= 48) { \
        offset = TEXT_LIMIT; \
    } \
}

#define INSERT_TEXT(text) { \
    memcpy_aligned(remaining, cursor + 2, TEXT_LIMIT - offset); \
    strcpy_0002c950((s8 *)cursor, (text)); \
    strcat_0002ca20(cursor, remaining); \
}

u8 func_00295E20(u8 mode, u8 *data, s16 id) {
    PanelContent *content = (PanelContent *)data;
    s8 remaining[TEXT_LIMIT];
    s8 digits[16];
    u8 *cursor = data;
    s8 *name;
    u8 *next;
    u8 line_action;
    s32 row_offset;
    s32 row_count;
    s32 offset;

    row_count = 1;
    row_offset = sizeof(u8 *);
    offset = 0;
    content->rows[0] = data;
    while (offset < TEXT_LIMIT) {
        s32 code = cursor[1] | (cursor[0] << 8);
        switch (code) {
        case 0:
            offset = TEXT_LIMIT;
            break;
        case 0x8197:
            END_TEXT_LINE();
            break;
        case 0x0D0A:
            END_TEXT_LINE();
            break;
        case 0x83C4:
            name = cutscene_find_character_by_class(0x51);
            if (!name) {
                name = cutscene_find_character_by_class(0x52);
            }
            if (!name) {
                name = cutscene_find_character_by_class(0x53);
            }
            if (name) {
                INSERT_TEXT(name);
            }
            break;
        case 0x83C3:
            name = D_80196A58;
            if (name) {
                INSERT_TEXT(name);
            }
            break;
        case 0x814F: {
            s32 row;
            PanelParameters *params;

            *cursor++ = 0;
            row = row_count;
            while (row_count % 7 != 0) {
                row_count++;
                content->rows[row] = cursor;
                row++;
                row_offset += sizeof(u8 *);
            }
            *cursor++ = 0;
            strcpy_0002c950((s8 *)cursor, D_8023E040);
            params = g_cutscene_panel_params;
            ROW_SLOT(-(s32)sizeof(u8 *)) = cursor;
            offset = TEXT_LIMIT;
            params->field64 = 1;
            break;
        }
        case 0x81E3: {
            s32 number = func_0028a8c4(id);
            if (number >= 100) {
                number = 99;
            }
            memset_00023780(digits, sizeof(digits));
            write_decimal(number, digits);
            INSERT_TEXT(digits);
            break;
        }
        default:
            if (*cursor == '{') {
                u8 *delimiter;
                s32 count;

                delimiter = cursor + 1;
                count = 0;
                while (*delimiter != '}') {
                    delimiter++;
                    count++;
                }
                cursor += count + 2;
                offset += 2 + count;
            } else {
                line_action = 1;
                if (func_00051450(*cursor)) {
                    next = cursor + 2;
                } else {
                    next = cursor + 1;
                }
                if (((row_count < 4) & ((u8)mode == 1)) &&
                    func_002962D8(18, (s8 *)ROW_SLOT(-(s32)sizeof(u8 *)), (s8 *)next)) {
                    line_action = 2;
                } else if (func_002962D8(23, (s8 *)ROW_SLOT(-(s32)sizeof(u8 *)), (s8 *)next)) {
                    line_action = 2;
                }
                if (line_action == 2) {
                    strcpy_0002c950(remaining, (s8 *)cursor);
                    *cursor++ = 0;
                    strcpy_0002c950((s8 *)cursor, remaining);
                    ROW_SLOT(0) = cursor;
                    row_offset += sizeof(u8 *);
                    row_count++;
                    offset++;
                    if (row_count >= 48) {
                        offset = TEXT_LIMIT;
                    }
                } else if (func_00051450(*cursor)) {
                    cursor += 2;
                    offset += 2;
                } else {
                    cursor++;
                    offset++;
                }
            }
        }
    }
    return (u8)row_count;
}

