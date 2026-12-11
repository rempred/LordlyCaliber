#include "game/selection_display_rows.h"
#include "game/army_records.h"

extern u8 D_800E95AF[][8];
extern u8 D_80213781, D_80213782;

void func_00158024(s8 mode, void *page_data, void *record_data,
                   void *unused, void *row_data)
{
    u8 *output_mode = &D_80213781;
    SelectionPage *pages = page_data;
    SelectionUnitRow *records = record_data;
    SelectionDisplayRow *rows = row_data;
    u16 selected;
    s32 record_index;
    u8 squad_index;

    *output_mode = mode;
    pages += mode;
    selected = pages->indices.bytes.selected_index;

    switch (mode) {
    case 0:
        D_80213782 = records[(u8)selected].key;
        break;
    case 1:
        if ((s8)D_80213778->pad5F6[0] == 2) {
            u8 base;
            *output_mode = 0;
            base = D_80213778->mode_one_page_offset;
            base += rows[(u8)selected].source_index;
            record_index = D_80213778->pad5D8[1 + base];
            D_80213782 = records[record_index].key;
        } else {
            D_80213782 = (u8)selected;
        }
        break;
    case 2:
        *output_mode = 0;
        selected = (u8)selected + D_80213778->pad5F6[1];
        D_80213782 = records[selected].key;
        break;
    case 3:
        *output_mode = D_800E95AF[(u8)selected][0];
        if (*output_mode) {
            D_80213782 = 0;
        } else {
            u32 squad_limit;

            squad_index = 0;
            squad_limit = 50;
            for (; squad_index < squad_limit; squad_index++) {
                if (g_squad_records[squad_index].number ==
                        (D_80213778->mode_three_rows[(u8)selected].source_index & 0x7F) &&
                    (g_squad_records[squad_index].flags & 1)) {
                    break;
                }
            }
            D_80213782 = squad_index;
        }
        break;
    }
}
