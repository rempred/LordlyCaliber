/*
 * Draw two save slots with chapter, location, name and elapsed time.
 * Show "No Data" for an empty slot and mark the selected row with a cursor.
 */
#include "common/ob64_runtime_strings.h"
#include "game/loader_2447a0_entries.h"
#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"
#include "game/cold_boot_loader_panels.h"

void func_000523b4(s32 alpha);

typedef struct LoaderSaveRowTag {
    u8 label, number, location, pad03;
    u16 hours;
    u8 minutes, seconds;
    char text[1];
} LoaderSaveRow;
extern char *D_801D7AB0[];
extern char D_801D7CDC[], D_801D78D8[], D_801D7CE0[], D_801D7CF0[], D_801D78DC[];
s32 sprintf(char *buffer, const char *format, ...);
void func_0004ef34(void *text, s32 x, s32 y);
void panel_draw_selection_cursor(s32 x, s32 y);
extern LoaderSaveRow *D_801D7D40[2];
extern u8 *D_801D7D48;
extern int D_801D7D4C;
extern char *D_801D79D8[];
extern void func_0024A37C(void *palette, void *image, u16 width, u16 height, u16 mode);
extern void func_0024A638(void *x, s32 y, s32 index);
typedef struct { void *digits[10]; } DigitTable;
extern const DigitTable D_801D7CB4;
extern int __builtin_abs(int);

static inline void draw_digits(s32 left, s32 y, s32 value, s32 digits)
{
    DigitTable table = D_801D7CB4;
    s32 suppress = 0;
    s32 i, digit, remaining, x, width;

    value = __builtin_abs(value);
    if (digits == 0) {
        width = value < 10 ? 1 : value < 100 ? 2 : 3;
    } else if (digits < 0) {
        width = -digits;
        suppress = 1;
    } else width = digits;
    remaining = value;
    x = left + (width - 1) * 12;
    for (i = 0; i < width; i++) {
        digit = remaining % 10;
        if ((suppress && remaining == 0) && i != 0) goto advance;
        func_0004ef34(table.digits[digit], x, y);
advance:
        remaining /= 10;
        x -= 12;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

static inline void draw_save_cursor(s32 cursor, s32 x, s32 y)
{
    s32 offset = cursor * 38;
    offset += 10;
    panel_draw_selection_cursor(x - 2, y + offset);
}

void func_0024A7D8(Panel *panel, s32 index)
{
    s32 numbers[2];
    char nameStorage[64], previousStorage[64];
    s32 y = panel->field30, x = panel->field2C;
    s32 rowIndex;
    s32 nameOffset, textY;
    s32 label;
    u16 hours;
    u16 minutes, seconds;

    func_000523b4(*(s16 *)((u8 *)panel + index * 2 + 0x18));
    for (rowIndex = 0; rowIndex < 2; rowIndex++) {
        LoaderSaveRow *row = D_801D7D40[rowIndex];
        if (row) {
            hours = row->hours;
            minutes = row->minutes;
            seconds = row->seconds;
            nameOffset = 8 + 40 * rowIndex;
            textY = y + nameOffset;
            if (hours >= 100) {
                hours = 99;
                minutes = 59;
                seconds = 59;
            }

            draw_digits(x + 128, ((rowIndex * 40) + y) + 24, hours, 2);
            func_0004ef34(D_801D7CDC, x + 148, (y + 24) + rowIndex * 40);
            draw_digits(x + 158, ((rowIndex * 40) + y) + 24, minutes, 2);
            func_0004ef34(D_801D7CDC, x + 178, (y + 24) + rowIndex * 40);
            draw_digits(x + 188, ((rowIndex * 40) + y) + 24, seconds, 2);
            label = D_801D7D40[rowIndex]->label;
            sprintf(nameStorage, D_801D78D8,
                    D_801D7AB0[D_801D7D40[rowIndex]->location == 0x35 ? label + 1 : label]);
            numbers[rowIndex] = D_801D7D40[rowIndex]->number;
            if (numbers[rowIndex] && D_801D7D40[rowIndex]->location != 0x35) {
                strcpy_0002c950((unsigned char *)previousStorage, (const unsigned char *)nameStorage);
                sprintf(nameStorage, D_801D7CE0, previousStorage, numbers[rowIndex]);
            } else {
                strcpy_0002c950((unsigned char *)previousStorage, (const unsigned char *)nameStorage);
                sprintf(nameStorage, D_801D7CF0, previousStorage);
            }
            func_0004ef34(nameStorage, x + 18, textY);
            func_0004ef34(D_801D79D8[D_801D7D40[rowIndex]->location], x + 107, textY);
            func_0004ef34(D_801D7D40[rowIndex]->text, x + 18, (y + 24) + rowIndex * 40);
        } else {
            func_0004ef34(D_801D78DC, x + 18, (y + 7) + (rowIndex * 38));
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    draw_save_cursor(D_801D7D4C, x, y);
    func_0024A37C(D_801D7D48 + 0x80, D_801D7D48 + 0x340, 48, 16, 0);
    func_0024A638((void *)(x + 16), y - 3, 3);
}
