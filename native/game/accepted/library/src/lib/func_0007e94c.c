#include "game/cold_boot_loader_79730.h"
#include "game/combat_draw_commands.h"
#include "game/cold_boot_loader_panels.h"

void func_000523b4(s32 alpha);

typedef struct LoaderSaveRowTag {
    u8 label, number, location, pad03;
    u16 hours;
    u8 minutes, seconds;
    char text[1];
} LoaderSaveRow;
extern char *D_801A77E8[];
extern char D_801A81A4[], D_801A81A8[], D_801A81AC[], D_801A81BC[], D_801A6E98[];
s32 sprintf(char *buffer, const char *format, ...);
s8 *strcpy_0002c950(s8 *destination, s8 *source);
void func_0004ef34(void *text, s32 x, s32 y);
void func_000577a0(s32 x, s32 y);
void func_00081474(s32 x, s32 y, s32 value, s32 digits);

static inline void draw_save_cursor(s16 cursor, s32 x, s32 y)
{
    s32 offset = cursor * 38;
    offset += 10;
    func_000577a0(x - 2, y + offset);
}

void func_0007e94c(Panel *panel, s32 index)
{
    s32 numbers[2];
    char nameStorage[64], previousStorage[64];
    char *name, *previous;
    s32 x = panel->field2C, y = panel->field30;
    s32 i, slot;
    s32 offset, textY, timeY;
    s32 label;
    u16 hours;
    u8 minutes, seconds;
    s32 textX;
    s32 emptyOffset, detailOffset, timeOffset, nameOffset;

    func_000523b4(*(s16 *)((u8 *)panel + index * 2 + 0x18));
    name = nameStorage;
    i = 0;
    previous = previousStorage;
    emptyOffset = 7;
    textX = x + 18;
    timeOffset = 0;
    detailOffset = 24;
    slot = 0;
    nameOffset = 8;
    for (; i < 2; slot++, i++) {
        LoaderSaveRow *row = D_80197AF8->saveRows[slot];
        if (row) {
            hours = row->hours;
            minutes = row->minutes;
            seconds = row->seconds;
            offset = nameOffset;
            textY = y + offset;
            if (hours >= 100) {
                hours = 99;
                minutes = 59;
                seconds = 59;
            }
            offset = timeOffset;
            offset += 24;
            timeY = y + offset;
            func_00081474(x + 128, timeY, hours, 2);
            func_0004ef34(D_801A81A4, x + 148, timeY);
            func_00081474(x + 158, timeY, minutes, 2);
            func_0004ef34(D_801A81A4, x + 178, timeY);
            func_00081474(x + 188, timeY, seconds, 2);
            label = D_80197AF8->saveRows[slot]->label;
            sprintf(name, D_801A81A8,
                    D_801A77E8[D_80197AF8->saveRows[slot]->location == 0x35 ? label + 1 : label]);
            numbers[slot] = D_80197AF8->saveRows[slot]->number;
            if (numbers[slot] == 0) {
                strcpy_0002c950((s8 *)previous, (s8 *)name);
                sprintf(name, D_801A81BC, previous);
            } else if (D_80197AF8->saveRows[slot]->location != 0x35) {
                strcpy_0002c950((s8 *)previous, (s8 *)name);
                sprintf(name, D_801A81AC, previous, numbers[slot]);
            } else {
                strcpy_0002c950((s8 *)previous, (s8 *)name);
                sprintf(name, D_801A81BC, previous);
            }
            func_0004ef34(nameStorage, textX, textY);
            func_0004ef34(D_801A7510[D_80197AF8->saveRows[slot]->location - 1].text, x + 107, textY);
            offset = detailOffset;
            func_0004ef34(D_80197AF8->saveRows[slot]->text, textX, y + offset);
        } else {
            offset = emptyOffset;
            func_0004ef34(D_801A6E98, x + 18, y + offset);
        }
        emptyOffset += 38;
        detailOffset += 40;
        timeOffset += 40;
        nameOffset += 40;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    draw_save_cursor(D_80197AF8->saveRowIndex, x, y);
    func_0007e4f0(D_80197AF8->buffer04 + 0x80, D_80197AF8->buffer04 + 0x340, 48, 16, 0);
    func_0007e7ac(x + 16, y - 3, 3);
}
