#include "game/selection_display_rows.h"
#include "game/army_records.h"

extern u8 D_800E95AF[][8];
extern s32 D_801F0BA8;

s32 func_00158380(s8 mode, s32 line, void *pages, void *records, void *unused, void *rows)
{
    u8 entry;
    s32 record;
    u8 member;
    s32 result = 0;
    pages = (u8 *)pages + mode * (s32)sizeof(SelectionPage);
    entry = ((SelectionPage *)pages)->indices.bytes.first_index + line;
    switch (mode) {
    case 0:
        result = ((SelectionUnitRow *)records)[entry].key;
        break;
    case 1:
        if ((s8)D_80213778->pad5F6[0] == 2) {
            u8 base = D_80213778->mode_one_page_offset;
            base += ((SelectionDisplayRow *)rows)[entry].source_index;
            record = *((u8 *)D_80213778 + base + 0x5D9);
            result = ((SelectionUnitRow *)records)[record].key;
        } else {
            result = entry;
        }
        break;
    case 2:
        record = entry;
        record += D_80213778->pad5F6[1];
        result = ((SelectionUnitRow *)records)[record].key;
        break;
    case 3:
        member = 0;
        if (D_800E95AF[entry][0]) {
            result = D_801F0BA8;
        } else {
            u32 bound = mode == 3 ? 50 : 0;
            for (; member < bound; member++) {
                if (g_squad_records[member].number == (D_80213778->mode_three_rows[entry].source_index & 0x7F) && (g_squad_records[member].flags & 1))
                    break;
            }
            result = member;
        }
        break;
    }
    return result;
}
