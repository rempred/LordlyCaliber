#include "game/selection_display_rows.h"
#include "game/army_records.h"

extern u8 D_800E95AF[][8];
extern u8 D_80213783;
extern s32 D_801F0BA8;

void func_001581D8(s8 mode, void *page_data, void *record_data,
                   void *unused, void *row_data)
{
    SelectionPage *pages = page_data;
    SelectionUnitRow *records = record_data;
    SelectionDisplayRow *rows = row_data;
    u16 selected;
    s32 record_index;
    u8 squad_index;

    pages += mode;
    selected = pages->indices.bytes.selected_index;

    switch (mode) {
    case 0:
        D_80213783 = records[(u8)selected].key | 0x40;
        break;
    case 1:
        if ((s8)D_80213778->pad5F6[0] == 2) {
            u8 base = D_80213778->mode_one_page_offset;
            base += rows[(u8)selected].source_index;
            record_index = D_80213778->pad5D8[1 + base];
            D_80213783 = records[record_index].key | 0x40;
        } else {
            D_80213783 = (u8)selected | 0x80;
        }
        break;
    case 2:
        selected = (u8)selected + D_80213778->pad5F6[1];
        D_80213783 = records[selected].key | 0x40;
        break;
    case 3:
        if (D_800E95AF[(u8)selected][0]) {
            D_80213783 = D_801F0BA8 | 0x80;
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
            D_80213783 = squad_index | 0x40;
        }
        break;
    }
}
