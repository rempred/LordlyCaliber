#include "game/cutscene_panels.h"
#include "game/cutscene_panel_timestamp.h"
#include "game/ovl14_names.h"

extern s32 sprintf(char *destination, const char *format, ...);
extern int strlen(const signed char *text);
extern u16 func_0004f3c8(s8 *text);
extern void bzero(void *destination, s32 bytes);
extern s8 *D_8023E060[];
extern s8 D_8023E0A0[];
extern const char D_8023E378[], D_8023E38C[], D_8023E394[];

PanelContent *func_00295B9C(PanelContent *content, s32 line) {
    s8 buffer[100];
    TimeStamp *stamp;
    s32 width;
    s32 offset;
    s32 selected;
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
                goto matched;
            }
            row++;
        } else if (last_mid != record->mid) {
            if (line == row) {
                goto matched;
            }
            row++;
            last_mid = record->mid;
        }
        if (line == row) {
            selected = index;
            goto use_stamp;
        }
        row++;
    }
    selected = row;
use_stamp:
    stamp = func_0028ab74(selected);
    bzero(content->text, sizeof(content->text));
    bzero(buffer, sizeof(buffer));
    sprintf((char *)buffer, D_8023E378, D_8023E0A0, stamp->hi, D_8023E060[stamp->mid], stamp->lo);
    content->rows[0] = content->text;
    strcpy_0002c950((s8 *)content->text, buffer);
    offset = strlen((s8 *)content->text) + 1;
    bzero(buffer, sizeof(buffer));
    width = func_0004f3c8((s8 *)g_cutscene_panel_params->field24);
    width = (242 - width) / 2;
    if (width > 0) {
        goto center_title;
    }
    goto append_title;

matched:
    selected = index;
    goto use_stamp;

center_title:
    sprintf((char *)buffer, D_8023E38C, width);
append_title:
    sprintf((char *)buffer + strlen(buffer), D_8023E394, g_cutscene_panel_params->field24);
    content->rows[1] = content->text + offset;
    strcpy_0002c950((s8 *)content->text + offset, buffer);
    return content;
}
