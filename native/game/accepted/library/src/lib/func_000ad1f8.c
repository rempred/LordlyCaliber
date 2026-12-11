#include "game/army_org_window.h"
#include "common/bcopy.h"

extern void *resource_alloc(u32 bytes);
extern void memset_00023780(void *destination, s32 count);
extern void func_000564b4(u8 *destination, s32 bank, s32 entry);
extern void army_org_play_sound_effect(s32 sound);
extern int sprintf(char *destination, const char *format, ...);
extern const char D_801EFA24[];
extern u8 *D_8019A380;
extern s32 D_801939DC[];

typedef struct {
    u8 text[0x500];
    u8 *rows[48];
    u8 field_5C0, first_row, field_5C2, visible_rows;
    u8 row_count, row_height, end_mode;
} ArmyOrgWindowText;

void func_000ad1f8(s32 index, s32 key)
{
    u8 buffer[0x500];
    u32 kind = key >> 16;
    s32 entry = key & 0xffff;
    ArmyOrgWindowText *content;
    u8 *cursor;
    s32 rows;
    s32 consumed;
    s32 *window_words;

    ARMY_ORG_WINDOWS->windows[index].data = resource_alloc(sizeof(ArmyOrgWindowText));
    memset_00023780(buffer, sizeof(buffer));
    window_words = (s32 *)(g_army_org_workspace + index * sizeof(ArmyOrgWindow));
    for (rows = 0; rows < 3; rows++) {
        *(s32 *)((ArmyOrgWindowList *)window_words)->windows[0].reserved_F8 = D_801939DC[rows];
        window_words++;
    }
    switch (kind << 16) {
    case 0x30000:
        sprintf((char *)buffer, D_801EFA24, D_8019A380);
        break;
    case 0x150000:
        func_000564b4(buffer, 4, entry);
        break;
    case 0x100000:
    case 0x130000:
        func_000564b4(buffer, 0, entry);
        break;
    case 0x140000:
    case 0x1b0000:
        func_000564b4(buffer, 3, entry);
        break;
    case 0x110000:
        func_000564b4(buffer, 1, entry);
        break;
    case 0x120000:
        func_000564b4(buffer, 2, entry + 7);
        break;
    case 0x160000:
        func_000564b4(buffer, 5, entry);
        break;
    case 0x170000:
        func_000564b4(buffer, 2, entry);
        break;
    case 0x180000:
        func_000564b4(buffer, 2, entry + 15);
        break;
    case 0x60000:
        func_000564b4(buffer, 6, entry);
        break;
    case 0x40000:
        army_org_play_sound_effect(9);
        func_000564b4(buffer, 6, entry);
        break;
    case 0x190000:
        func_000564b4(buffer, 2, entry);
        break;
    case 0x50000:
        func_000564b4(buffer, 7, entry);
        break;
    case 0x1c0000:
        func_000564b4(buffer, 10, entry);
        break;
    case 0x1d0000:
        func_000564b4(buffer, 13, entry);
        break;
    case 0x1e0000:
        func_000564b4(buffer, 14, entry);
        break;
    default:
        memcpy(D_8019A380, buffer, sizeof(buffer));
        break;
    }

    content = ARMY_ORG_WINDOWS->windows[index].data;
    memcpy(buffer, content, sizeof(buffer));
    cursor = content->text;
    rows = 1;
    consumed = 0;
    content->rows[0] = cursor;
    content->end_mode = 0;
    while (consumed < 0x500) {
        s32 second = cursor[1];
        s32 lead = cursor[0];
        u32 first = (u16)lead;

        if (first <= 0x80 || (((u32)(lead - 0xa0) < 0x40) | (first >= 0xfd))) {
            if ((first == '@') & ((u16)second == 'n')) {
                *cursor = 0;
                cursor += 2;
                content->rows[rows] = cursor;
                rows++;
                consumed += 2;
                if (rows >= 48) {
                    consumed = sizeof(buffer);
                }
            } else if ((first == '@') & ((u16)second == '|')) {
                *cursor = 0;
                cursor += 2;
                consumed += 2;
                content->end_mode = 2;
                ARMY_ORG_WINDOWS->windows[index].field_E7 = 0;
            } else if ((first == '@') & ((u16)second == 0x5c)) {
                *cursor = 0;
                cursor += 2;
                consumed += 2;
                content->end_mode = 1;
                ARMY_ORG_WINDOWS->windows[index].field_E7 = 0;
            } else {
                cursor++;
                consumed++;
            }
        } else {
            switch (second | (lead << 8)) {
            case 0x8197:
                *cursor = 0;
                cursor += 2;
                content->rows[rows] = cursor;
                rows++;
                consumed += 2;
                if (rows >= 48) {
                    consumed = sizeof(buffer);
                }
                break;
            case 0x8162:
                *cursor = 0;
                cursor += 2;
                consumed += 2;
                content->end_mode = 2;
                ARMY_ORG_WINDOWS->windows[index].field_E7 = 0;
                break;
            case 0x818f:
                *cursor = 0;
                cursor += 2;
                consumed += 2;
                content->end_mode = 1;
                ARMY_ORG_WINDOWS->windows[index].field_E7 = 0;
                /* fall through */
            default:
                cursor += 2;
                consumed += 2;
                break;
            }
        }
    }
    content->field_5C0 = 0;
    content->row_count = rows;
    content->first_row = 0;
    content->field_5C2 = 0;
    content->visible_rows = (((kind << 16) == 0x1c0000) | ((kind << 16) == 0x1d0000)) ||
                            (kind << 16) == 0x1e0000 ? 3 : 2;
    content->row_height = 15;
}

