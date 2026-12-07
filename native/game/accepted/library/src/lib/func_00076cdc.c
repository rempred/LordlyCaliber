#include "game/cold_boot_071280.h"
#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u32 size;
    u8 pad4[4];
    u16 marker;
    u8 extension[4], name[16], pad1E[2];
} NoteRecord;
typedef struct {
    u8 prefix00[0x24];
    s32 first_row;
    u8 pad28[8];
    s32 visible_rows, row_count, last_column, mode, column, selected_note, slot, field4C,
        selected_row;
    NoteRecord records[16];
    u8 pad254[0x450 - 0x254];
    s32 row_slots[4];
    u8 pad460[0x18];
    s32 free_bytes;
} Directory;
#define MENU ((Directory *)D_8019780C)
typedef struct {
    s16 x[4];
} HeaderPositions;
extern const HeaderPositions D_801A2644;
extern char *D_801A1A2C[], *D_801A1A20[];
extern char D_801A25F8[], D_801A2600[], D_801A2608[], D_801A2650[];
extern const char D_801A264C[];
extern char D_801A265C[], D_801A2680[], D_801A2694[], D_801A26A4[];
extern const char D_801A26A0[];
extern char D_801A26A8[], D_801A26B8[], D_801A26C0[], D_801A26C4[], D_801A26CC[], D_801A26D0[];
extern u8 *D_8019780C;
extern void func_000523b4(int);
extern void func_0004ef34(void *, s32, s32);
extern void func_00057404(s32, s32, s32);
extern void func_0007819c(s32, s32, u8);
extern void func_00078344(u8 *, u8 *, s32);
extern void func_0007828c(u8 *, u8 *);
extern void decode_glyph_to_ascii(const u8 *glyphs, u8 *output, u32 length);
extern int func_000238B0(char *, const char *, ...);

#define MENU_FLAGS (*(u32 *)D_8019780C)

void func_00076cdc(Panel *panel, s32 slot)
{
    char *label;
    char number[32];
    HeaderPositions positions = D_801A2644;
    u8 name[128];
    u8 extension[24];
    char text[256];
    s32 row_offset_y, row_y;
    s32 x, y, row, note_index, label_style, mode;
    s16 value = ((s16 *)((u32)panel + (u32)slot * 2))[12];
    if (value == 0) {
        return;
    }
    x = panel->field2C;
    y = panel->field30;
    func_000523b4(value);
    for (row = 0; row < 4; row++) {
        switch (MENU->mode) {
        case 0:
        case 100:
        case 107:
        case 108:
        case 115:
        case 117:
        case 118:
            func_000238B0(text, D_801A264C, D_801A1A2C[row]);
            break;
        case 1:
            func_000238B0(text, D_801A2650, MENU->column == row ? D_801A25F8 : D_801A2608,
                          D_801A1A2C[row]);
            break;
        default:
            func_000238B0(text, D_801A2650, MENU->column == row ? D_801A2600 : D_801A2608,
                          D_801A1A2C[row]);
        }
        func_0004ef34(text, x + positions.x[row] + 16, y + 4);
    }
    mode = MENU->mode;
    if (mode >= 3 && (mode <= 7 || MENU->mode == 101)) {
        func_0004ef34(D_801A265C, x + 64, y + 19);
    } else {
        func_0004ef34(D_801A2680, x + 64, y + 19);
        func_0004ef34(D_801A2694, x + 192, y + 19);
    }
    for (row = 0; row < MENU->visible_rows; row++) {
        row_offset_y = row * 13 + 40;
        note_index = MENU->first_row + row;
        label_style = -1;
        switch (MENU->mode) {
        case 2:
            label_style = 0;
            /* Fall through. */
        case 3:
            if (label_style == -1) {
                label_style = MENU->selected_row == row ? 2 : 0;
            }
            /* Fall through. */
        case 4:
        case 5:
        case 6:
        case 7:
        case 101:
            if (label_style == -1) {
                label_style = MENU->selected_row == row ? 1 : 0;
            }
            func_000238B0(number, D_801A26A0, D_801A1A20[label_style]);
            func_0004ef34(number, x + 30, y + row_offset_y);
            number[0] = (row + 1) % 10 + '0';
            number[1] = 0;
            if (row == 0) {
                func_0004ef34(number, x + 30, y + 40);
            } else {
                func_0004ef34(number, x + 28, y + row_offset_y);
            }
            row_y = y + row_offset_y;
            func_0004ef34(D_801A26A4, x + 36, row_y);
            if (MENU->row_slots[row] != -1) {
                func_000238B0(text, D_801A26A8, row + 1);
                label = text;
            } else {
                label = D_801A26B8;
            }
            func_0004ef34(label, x + 44, row_y);
            func_000238B0(number, D_801A26A0, D_801A1A20[0]);
            func_0004ef34(number, x + 30, y + row_offset_y);
            continue;
        case 0:
        case 1:
        case 100:
        case 102:
        case 104:
        case 106:
        case 107:
        case 108:
        case 115:
        case 117:
        case 118:
            label_style = 0;
            /* Fall through. */
        case 8:
        case 13:
            if (label_style == -1) {
                label_style = MENU->selected_note == note_index ? 2 : 0;
            }
            /* Fall through. */
        default:
            if (label_style == -1) {
                label_style = MENU->selected_note == note_index ? 1 : 0;
            }
            func_000238B0(number, D_801A26A0, D_801A1A20[label_style]);
            func_0004ef34(number, x + 30, (y + 40) + row * 13);
            if (note_index < MENU->row_count) {
                s32 digit;
                NoteRecord *record;
                if ((note_index + 1) / 10 != 0) {
                    func_0004ef34(D_801A26C0, x + 22, (y + 40) + row * 13);
                }
                digit = (note_index + 1) % 10;
                number[0] = digit + '0';
                number[1] = 0;
                if (digit == 1) {
                    func_0004ef34(number, x + 30, y + row_offset_y);
                } else {
                    func_0004ef34(number, x + 28, y + row_offset_y);
                }
                func_0004ef34(D_801A26A4, x + 36, (y + 40) + row * 13);

                if (MENU->records[note_index].marker != 0) {
                    record = &MENU->records[note_index];
                    func_00078344(record->name, (u8 *)text, 16);
                    decode_glyph_to_ascii((u8 *)text, name, 16);
                    name[16] = 0;
                    func_0007828c(name, (u8 *)text);
                    func_00078344(MENU->records[note_index].extension, (u8 *)text, 4);
                    decode_glyph_to_ascii((u8 *)text, extension, 4);
                    extension[4] = 0;
                    func_0007828c(extension, (u8 *)text);
                    func_000238B0(text, D_801A26C4, name, extension);
                    func_0004ef34(text, x + 44, (y + 40) + row * 13);
                    func_000238B0(text, D_801A26CC,
                                  (u32)(MENU->records[note_index].size + 255) >> 8);
                    func_0004ef34(text, x + 200, (y + 40) + row * 13);
                }
            }
        }
        func_000238B0(number, D_801A26A0, D_801A1A20[0]);
        func_0004ef34(number, x + 30, y + row_offset_y);
    }
    func_0004ef34(D_801A26D0, x + 36, y + 98);
    func_000238B0(number, D_801A26CC, MENU->free_bytes / 256);
    func_0004ef34(number, x + 200, y + 98);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_00057404(x - 3, y + 16, panel->field34 + 2);
    func_00057404(x - 3, y + 30, panel->field34 + 2);
    func_00057404(x - 3, y + 92, panel->field34 + 2);
    switch (MENU->mode) {
    case 1:
        func_0007819c(x + positions.x[MENU->column] - 4, y + 4,
                      (MENU_FLAGS & 0xFFFF00FF) == 0x20001);
        break;
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 101:
        func_0007819c(x, MENU->selected_row * 13 + y + 42, (MENU_FLAGS & 0xFFFF0001) == 0x20001);
        break;
    case 8:
    case 13:
        func_0007819c(x, (MENU->selected_note - MENU->first_row) * 13 + y + 42,
                      (MENU_FLAGS & 0xFFFF0001) == 0x20001);
    }
    if (MENU->mode < 3)
        goto draw_scrollbar;
    if (MENU->mode < 8)
        return;
    if (MENU->mode == 101)
        return;
draw_scrollbar:
    if (MENU->row_count >= 5) {
        s32 right;
        s32 top;
        s32 bottom;
        Panel *window;
        u8 first;
        u8 last;
        u8 visible;
        right = panel->field34 - 4;
        top = panel->field30 + 32;
        bottom = panel->field38 - 24;
        window = panel;
        first = MENU->first_row;
        last = MENU->row_count - 1;
        visible = MENU->visible_rows;
        func_000535d0(window, first, visible, last, right, top, bottom);
    }
}
