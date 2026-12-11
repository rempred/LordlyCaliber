#include "common/types.h"

typedef struct { s16 x, y, opacity, delay; u8 flags; } Label;
typedef struct { s16 x, y, opacity, delay; s32 number; u8 flags; } Number;
typedef struct { u16 year; u8 month, day; } Date420;
typedef struct { s16 *value, target, frames; } Fade;

extern u8 *D_801B989C;
extern u16 D_801BA6C0;
extern s16 D_801B98A0, *D_801BA6C4;
extern s32 D_801B98A4;
extern u8 g_chaos_frame;
extern Date420 g_calendar_date;
s32 calendar_increment_day(Date420 *date);
s32 func_001EB4D8(void);

static inline s32 elapsed_days(void)
{
    s32 year = g_calendar_date.year;
    s32 month = g_calendar_date.month;
    s32 day = g_calendar_date.day;
    s32 elapsed = 0;

    g_calendar_date.year = 251;
    g_calendar_date.month = 4;
    g_calendar_date.day = 1;
    for (; elapsed < 9999; elapsed++) {
        calendar_increment_day(&g_calendar_date);
        if (year == g_calendar_date.year && month == g_calendar_date.month && day == g_calendar_date.day) break;
    }
    return elapsed;
}

s16 func_001EB608(void)
{
    Label *labels[] = {
        (Label *)(D_801B989C + 0x20), (Label *)(D_801B989C + 0x48),
        (Label *)(D_801B989C + 0x70), (Label *)(D_801B989C + 0x98), 0
    };
    Number *numbers[] = {(Number *)(D_801B989C + 0xC0), (Number *)(D_801B989C + 0xE8), 0};
    Label *title = (Label *)(D_801B989C + 0x110);
    Fade *fade;
    s16 index;
    u8 complete;

    if (D_801BA6C0 & 2) {
        D_801BA6C4 = &D_801B98A0;
        switch (*D_801BA6C4) {
        case 0:
            for (index = 0; labels[index]; index++) {
                labels[index]->flags &= ~1;
            }
            for (index = 0; numbers[index]; index++) {
                numbers[index]->flags &= ~1;
            }
            title->flags &= ~1;
            labels[0]->x = 0x60;
            labels[0]->y = 0x25;
            labels[0]->opacity = 0;
            labels[0]->delay = 0x96;
            labels[0]->flags |= 1;
            labels[2]->x = 0xD0;
            labels[2]->y = 0x4D;
            labels[2]->opacity = 0;
            labels[2]->delay = 0xB4;
            labels[2]->flags |= 1;
            numbers[0]->x = 0xD0;
            numbers[0]->y = 0x4D;
            numbers[0]->opacity = 0;
            numbers[0]->delay = 0xB4;
            numbers[0]->number = g_chaos_frame & 0x7F;
            numbers[0]->flags |= 1;
            labels[1]->x = 0x96;
            labels[1]->y = 0x85;
            labels[1]->opacity = 0;
            labels[1]->delay = 0xF0;
            labels[1]->flags |= 1;
            labels[3]->x = 0xE0;
            labels[3]->y = 0xAD;
            labels[3]->opacity = 0;
            labels[3]->delay = 0x10E;
            labels[3]->flags |= 1;
            numbers[1]->x = 0xE0;
            numbers[1]->y = 0xAD;
            numbers[1]->opacity = 0;
            numbers[1]->delay = 0x10E;
            numbers[1]->number = elapsed_days();
            numbers[1]->flags |= 1;
            title->flags |= 1;
            title->opacity = 0;
            title->delay = 0;
            title->x = 16;
            title->y = 80;
            D_801B98A4 = 90;
            *D_801BA6C4 = 2;
            break;
        case 2:
            if (--D_801B98A4 < 0) *D_801BA6C4 = 3;
            break;
        case 3:
            complete = 0;
            index = 0;
            fade = (Fade *)D_801B989C;
            for (; labels[index]; index++) {
                if (labels[index]->delay > 0) {
                    labels[index]->delay--;
                } else {
                    fade->value = &labels[index]->opacity;
                    fade->target = 255;
                    fade->frames = 60;
                    complete += func_001EB4D8();
                }
            }
            for (index = 0; numbers[index]; index++) {
                if (numbers[index]->delay > 0) {
                    numbers[index]->delay--;
                } else {
                    fade->value = &numbers[index]->opacity;
                    fade->target = 255;
                    fade->frames = 60;
                    complete += func_001EB4D8();
                }
            }
            if (title->delay > 0) {
                title->delay--;
            } else {
                fade->value = &title->opacity;
                fade->target = 255;
                fade->frames = 90;
                complete += func_001EB4D8();
            }
            if (complete == 7) {
                D_801B98A4 = 0;
                D_801BA6C0 |= 4;
                *D_801BA6C4 = 4;
            }
            break;
        case 4:
            if (!(D_801BA6C0 & 4) && --D_801B98A4 < 0) *D_801BA6C4 = 5;
            break;
        case 5:
            complete = 0;
            index = 0;
            fade = (Fade *)D_801B989C;
            for (; labels[index]; index++) {
                if (labels[index]->delay > 0) {
                    labels[index]->delay--;
                } else {
                    fade->value = &labels[index]->opacity;
                    fade->target = 0;
                    fade->frames = 60;
                    complete += func_001EB4D8();
                }
            }
            for (index = 0; numbers[index]; index++) {
                if (numbers[index]->delay > 0) {
                    numbers[index]->delay--;
                } else {
                    fade->value = &numbers[index]->opacity;
                    fade->target = 0;
                    fade->frames = 60;
                    complete += func_001EB4D8();
                }
            }
            if (title->delay > 0) {
                title->delay--;
            } else {
                fade->value = &title->opacity;
                fade->target = 0;
                fade->frames = 60;
                complete += func_001EB4D8();
            }
            if (complete == 7) {
                D_801B98A4 = 0;
                *D_801BA6C4 = 6;
            }
            break;
        case 6:
            D_801BA6C0 &= ~2;
            return 1;
        }
    }
    return 0;
}
