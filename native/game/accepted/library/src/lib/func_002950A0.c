#include "game/cutscene_panels.h"
#include "game/cutscene_panel_timestamp.h"
#include "game/ovl14_names.h"

extern s32 sprintf(char *destination, const char *format, ...);
extern int strlen(const signed char *text);
extern void bzero(void *destination, s32 bytes);
#include "game/boot_memory_copy.h"
extern s8 *D_8023E060[];
extern const char D_8023E304[], D_8023E320[];

static inline s16 group_start(s32 section) {
    s32 group = 0;
    u8 mid = 0;
    u16 hi = 0;
    s32 index;
    TimeStamp *stamp;

    for (index = 0; index < 121; index++) {
        stamp = func_0028ab74(index);
        if (stamp == 0) {
            break;
        }
        if (hi != stamp->hi) {
            hi = stamp->hi;
            mid = stamp->mid;
            group++;
        } else if (mid != stamp->mid) {
            group++;
            mid = stamp->mid;
        }
        if (section == group - 1) {
            return index;
        }
    }
    return group;
}

s16 func_002950A0(PanelContent *content, s32 section, PanelSlot *slot) {
    s8 buffer[100];
    s32 last_hi = 0;
    s32 last_mid = 1;
    s32 offset = 0;
    u8 *text = slot->field08;
    s32 index;
    s32 first;
    s32 rows;
    s32 has_room;
    TimeStamp *stamp;

    bzero(text, 0x500);
    bzero(content->text, 0x500);
    first = group_start(section);
    if (first > 0) {
        last_hi = func_0028ab74(first - 1)->hi;
    }
    index = 0;
    rows = 0;
    do {
        bzero(buffer, sizeof(buffer));
        stamp = func_0028ab74(first + index);
        if (!stamp) {
            break;
        }
        if (last_hi != stamp->hi) {
            last_mid = stamp->mid;
            last_hi = stamp->hi;
            sprintf((char *)buffer, D_8023E304, D_8023E060[last_mid], last_mid, last_hi);
        } else if (last_mid != stamp->mid) {
            sprintf((char *)buffer, D_8023E320, D_8023E060[stamp->mid], stamp->mid);
            last_mid = stamp->mid;
        } else {
            has_room = rows < 5;
            goto next_stamp;
        }
        ((u8 **)slot->field04)[rows] = text + offset;
        content->rows[rows] = content->text + offset;
        strcpy_0002c950((s8 *)text + offset, buffer);
        offset += strlen(buffer);
        offset += 2;
        rows++;
        /* KMC barrier: keep the row limit check in the branch that appends text. */
        do {
            has_room = rows < 5;
        } while (0);
next_stamp:
        index++;
    } while (has_room);
    memcpy_aligned(content->text, text, offset);
    return rows;
}
