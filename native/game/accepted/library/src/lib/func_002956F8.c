#include "game/cutscene_panels.h"
#include "game/cutscene_panel_timestamp.h"
#include "game/ovl14_names.h"

extern s32 sprintf(char *destination, const char *format, ...);
extern int strlen(const signed char *text);
extern void bzero(void *destination, s32 bytes);
extern s8 *D_8023E060[];
extern const char D_8023E340[], D_8023E354[], D_8023E360[], D_8023E370[];

static inline s16 first_stamp_for_line(s32 line) {
    s32 row = 0;
    u8 last_mid = 0;
    u16 last_hi = 0;
    s32 index;
    TimeStamp *record;

    for (index = 0; index < 121; index++) {
        record = func_0028ab74(index);
        if (record == 0) {
            break;
        }
        if (last_hi != record->hi) {
            last_mid = record->mid;
            last_hi = record->hi;
            if (line == row) {
                return index;
            }
            row++;
        } else if (last_mid != record->mid) {
            if (line == row) {
                return index;
            }
            row++;
            last_mid = record->mid;
        }
        if (line == row) {
            return index;
        }
        row++;
    }
    return row;
}

static inline s32 line_is_heading(s32 line) {
    s32 row = 0;
    u8 mid = 0;
    u16 hi = 0;
    s32 index;
    TimeStamp *stamp;

    for (index = 0; index < 121; index++, row++) {
        stamp = func_0028ab74(index);
        if (stamp == 0) {
            return 0;
        }
        if (hi != stamp->hi) {
            mid = stamp->mid;
            hi = stamp->hi;
            if (line == row) {
                break;
            }
            row++;
            if (line == row) {
                return 1;
            }
            continue;
        }
        if (mid != stamp->mid) {
            if (line == row) {
                break;
            }
            row++;
            if (line == row) {
                return 1;
            }
            mid = stamp->mid;
        }
        if (line == row) {
            return 0;
        }
    }
    return 0;
}

s16 func_002956F8(PanelContent *content, s32 line, PanelSlot *slot) {
    s8 buffer[100];
    s32 last_hi = 0;
    s32 last_mid = 1;
    s32 last_lo = 0;
    s32 offset = 0;
    s32 first;
    s32 started;
    s32 index;
    s32 rows;
    TimeStamp *stamp;
    s8 *title;
    u8 *row_base;

    bzero(content->text, 0x500);
    first = first_stamp_for_line(line);
    if (first > 0) {
        stamp = func_0028ab74(first - 1);
        last_hi = stamp->hi;
        last_mid = stamp->mid;
        last_lo = stamp->lo;
    }
    index = 0;
    rows = 0;
    started = 0;
    row_base = (u8 *)content;
    do {
        bzero(buffer, sizeof(buffer));
        stamp = func_0028ab74(first + index);
        if (!stamp) {
            break;
        }
        title = ((s8 **)slot->field04)[stamp->unk00[0]];
        if (last_hi != stamp->hi) {
            last_hi = stamp->hi;
            last_mid = stamp->mid;
            last_lo = 0;
            sprintf((char *)buffer, D_8023E340, D_8023E060[last_mid], last_hi);
            index--;
        } else if (last_mid != stamp->mid) {
            last_mid = stamp->mid;
            last_lo = 0;
            sprintf((char *)buffer, D_8023E354, D_8023E060[last_mid]);
            index--;
        } else if (last_lo != stamp->lo) {
            last_lo = stamp->lo;
            sprintf((char *)buffer, D_8023E360, last_lo, title);
        } else {
            sprintf((char *)buffer, D_8023E370, title);
        }
        if ((rows == 0) & (started == 0)) {
            s32 heading = line_is_heading(line);
            if (heading != 1) {
                goto copy_record;
            }
            started = 1;
        } else {
copy_record:
            *(u8 **)(row_base + (u32)&((PanelContent *)0)->rows[0]) = content->text + offset;
            strcpy_0002c950((s8 *)content->text + offset, buffer);
            offset += strlen(buffer);
            offset += 2;
            row_base += sizeof(content->rows[0]);
            rows++;
        }
        index++;
    } while (rows < 8);
    return rows;
}
