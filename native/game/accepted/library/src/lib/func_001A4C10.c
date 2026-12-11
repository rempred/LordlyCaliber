#include "game/scenario_loader_1a4c10.h"
#include "game/panel_constructor.h"
#include "game/cold_boot_loader_options.h"
#include "game/scenario_item_views.h"

extern LoaderOption D_80219420[13];
extern ScenarioCursor D_80219634;
extern u8 D_80219550, D_80214A66, D_80214A67, D_80219600;
extern u16 D_80219554[], D_800E8100, D_800C4B28;
extern u16 *D_801F0CA0, *D_800C4BDC;
extern s8 *D_800C47F0;
extern void *D_80219640;
void *resource_load_decompressed(u32 key);
void *resource_free(void *memory);
void func_001A5658(void);
void func_001A578C(void);
void func_001A58BC(s32 key);
void func_0015DF10(u32 value);
void func_8020DDD0(ScenarioCursor *cursor);
void func_00052284(Panel *panel);

void func_001A4C10(void)
{
    LoaderOption *row;
    u8 position, previous;
    s32 row_index;
    u16 action;

    s8 stick_x, stick_y;
    switch (D_80219550) {
    case 1: {
        s32 visible_row, skipped;
        D_80219640 = resource_load_decompressed(0x01DD2486);
        D_80219634.field04 = 6;
        D_80219634.field06 = 12;
        position = D_80214A66 & 0x7F;
        if ((u8)func_001A5968()) {
            D_80219420[5].enabled = 1;
            D_80219634.field06++;
            if (!(D_80214A66 & 0x80)) {
                skipped = 0;
                for (row_index = 0; row_index <= position; row_index++)
                    skipped += !D_80219420[row_index].enabled;
                position += skipped;
            }
        } else {
            D_80219420[5].enabled = 0;
            if (D_80214A66 & 0x80) {
                skipped = 0;
                for (row_index = 0; row_index <= position; row_index++)
                    skipped -= !D_80219420[row_index].enabled;
                position += skipped;
            }
        }
        if (!position || position > D_80219634.field06) {
            D_80219634.field02 = 0;
            D_80219634.field00 = 0;
        } else {
            D_80219634.field00 = position;
            D_80219634.field02 = D_80214A67;
        }
        skipped = 0;
        for (visible_row = 0; visible_row <= D_80219634.field00; visible_row++)
            skipped += !D_80219420[visible_row].enabled;
        func_001A58BC((D_80219634.field00 + skipped) | 0x5C000);
        func_00051eb0(0x400, 0, func_001A5388, 160, 44, 160, 48, 40, 44, 282, 150);
        func_001A5658();
        D_80219550 = 2;
        break;
    }
    case 2: {
        s32 cursor_position;
        s32 last_row;
        s32 row_number;
        LoaderOption *table;
        s32 option_index, last_cursor;
        s32 skipped;
        cursor_position = D_80219634.field00;
        skipped = 0;
        row_number = 0;
        if (cursor_position >= 0) {
            last_row = cursor_position;
            table = D_80219420;
            do {
                skipped += !table[row_number].enabled;
            } while (++row_number <= last_row);
        }
        option_index = D_80219634.field00 + skipped;
        last_cursor = D_80219634.field00;
        row = &D_80219420[option_index];
        action = 0;
        previous = row->saved;
        if (*D_800C4BDC & D_801F0CA0[0])
            action = 2;
        else if (*D_800C4BDC & D_801F0CA0[1]) {
            func_0015DF10(1);
            action = 3;
        } else
            func_8020DDD0(&D_80219634);
        switch (action) {
        case 2:
            if (D_80219634.field00 == D_80219634.field06) {
                func_0015DF10(27);
                func_001A578C();
            } else if (row->saved + 1 > row->last)
                row->saved = row->first;
            else
                row->saved++;
            break;
        case 3:
            func_00052284(panel_find_by_id(0x400));
            func_00052284(panel_find_by_id(5));
            D_80219550 = 3;
            D_80219600 = 0;
            break;
        default:
            if (last_cursor != D_80219634.field00) {
                cursor_position = D_80219634.field00;
                skipped = 0;
                row_number = 0;
                if (cursor_position >= 0) {
                    last_row = cursor_position;
                    table = D_80219420;
                    do {
                        skipped += !table[row_number].enabled;
                    } while (++row_number <= last_row);
                }
                option_index = D_80219634.field00 + skipped;
                row = &D_80219420[option_index];
                previous = row->saved;
                /* KMC barrier: preserves register allocation and key scheduling for func_001A58BC. */
                do {
                    row_index = option_index++;
                } while (0);
                option_index--;
                func_001A58BC(row_index | 0x5C000);
            }
            if (D_80219634.field00 != D_80219634.field06) {
                stick_x = D_800C47F0[2];
                stick_y = D_800C47F0[3];
                stick_x = stick_x < 0 ? -stick_x : stick_x;
                stick_y = stick_y < 0 ? -stick_y : stick_y;
                if (!(row->flags & 0x80)) {
                    if (stick_x > stick_y || (D_800E8100 & 0x300)) {
                        if (D_800C4B28 & 0x200) {
                            if (row->first >= row->saved)
                                row->saved = row->last;
                            else
                                row->saved--;
                        } else if (D_800C4B28 & 0x100) {
                            if (row->saved >= row->last)
                                row->saved = row->first;
                            else
                                row->saved++;
                        }
                    }
                } else if (stick_x > stick_y || (D_800E8100 & 0x300)) {
                    if (D_800C4B28 & 0x200) {
                        if (row->first < row->saved)
                            row->saved--;
                    } else if (D_800C4B28 & 0x100) {
                        if (row->saved < row->last)
                            row->saved++;
                    }
                }
            }
        }
        if (row->saved != previous) {
            if (row->flags & 0x80)
                func_0015DF10(27);
            else
                func_0015DF10(0);
            switch (option_index) {
            case 0:
                D_800E9C0A.h2 = D_80219554[row->saved];
                break;
            case 1:
                D_800E9C0A.h0 = (4 - row->saved) * 128 + 256;
                break;
            case 2:
                D_800E9C0A.b6 = row->saved;
                break;
            case 3:
                D_800E9C0A.b4 = row->saved;
                break;
            case 4:
                D_800E9C0A.b9 = row->saved;
                break;
            case 5:
                D_800E9C0A.bA = row->saved;
                break;
            case 6:
                D_800E9C0A.bB = row->saved;
                break;
            case 7:
                D_800E9C0A.bC = row->saved;
                break;
            case 8:
                D_800E9C0A.b5 = row->saved;
                break;
            case 9:
                D_800E9C0A.b8 = row->saved;
                break;
            case 10:
                D_800E9C0A.bD = row->saved;
                break;
            case 11:
                D_800E9C0A.bE = row->saved;
                break;
            case 12:
                D_800E9C0A.b7 = row->saved;
                D_800EA8CC(D_800E9C0A.b7 == 0);
                break;
            }
        }
        break;
    }
    case 3:
        if (D_80219600 >= 9) {
            D_80219550 = 0;
            D_80214A66 = D_80219634.field00;
            D_80214A67 = D_80219634.field02;
            if ((u8)func_001A5968())
                D_80214A66 |= 0x80;
            resource_free(D_80219640);
        } else
            D_80219600++;
    }
}
