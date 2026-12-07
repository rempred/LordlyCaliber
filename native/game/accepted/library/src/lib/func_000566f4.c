#include "game/cutscene_panels.h"
#include "common/bcopy.h"

extern void *resource_alloc(u32 bytes);
extern void func_80093380(void *destination, u32 bytes);
extern void func_000564d0(u8 *destination, s32 bank, s32 entry, s32 option);
extern int sprintf(char *destination, const char *format, ...);
extern const char D_8018FDC4[], D_8018FDE4[], D_80193A78[];
extern s32 D_801939DC[];

void func_000566f4(Panel *panel, u32 key)
{
    u8 buffer[0x500];
    u32 bank = (key >> 12) & 15;
    u32 kind, entry;
    PanelContent *content;
    u8 *cursor;
    s32 rows;
    s32 consumed;

    kind = key >> 16;
    entry = key & 0xfff;
    panel->content = resource_alloc(sizeof(PanelContent));
    func_80093380(buffer, sizeof(buffer));
    content = panel->content;
    content->key = key;
    content->field5F0 = 0;
    content->field5F3 = 128;
    content->field5F4 = bank != 11 ? 3 : 2;
    content->field5F6 = 15;
    content->field5FE = 2;
    *(s16 *)(content->pad5F8) = 0;
    *(s16 *)(content->pad5F8 + 2) = 0;
    for (rows = 0; rows < 3; rows++) {
        ((s32 *)panel->padD4)[rows] = D_801939DC[rows];
    }
    switch (kind << 16) {
    case 0x30000:
    case 0x40000:
    case 0x50000:
        func_000564d0(buffer, bank, entry, *(s32 *)(panel->padD4 + 12));
        break;
    case 0x10000:
        switch (entry) {
        case 0:
            break;
        case 1:
            sprintf((char *)buffer, D_8018FDC4, D_80193A78);
            break;
        case 2:
            sprintf((char *)buffer, D_8018FDE4);
            break;
        default:
            if (entry >= 100) {
                func_000564d0(buffer, 7, entry - 100, 0);
            } else {
                func_000564d0(buffer, 20, entry, 0);
            }
            break;
        }
        break;
    case 0x20000:
        func_000564d0(buffer, 9, entry, 0);
        content->field5F0 = 6;
        content->field5F6 = 16;
        break;
    }

    memcpy(buffer, content, sizeof(buffer));
    cursor = content->text;
    rows = 1;
    consumed = 0;
    content->rows[0] = cursor;
    content->field5F7 = 0;
    panel->field25 = 1;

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
                panel->field25++;
                consumed += 2;
                if (rows >= 48) {
                    consumed = 0x500;
                }
            } else if ((first == '@') & ((u16)second == 0x5c)) {
                *cursor = 0;
                cursor += 2;
                consumed += 2;
                content->field5F7 = 1;
                panel->field22 = 0;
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
                panel->field25++;
                consumed += 2;
                if (rows >= 48) {
                    consumed = 0x500;
                }
                break;
            case 0x818f:
                *cursor = 0;
                cursor += 2;
                consumed += 2;
                content->field5F7 = 1;
                panel->field22 = 0;
                break;
            default:
                cursor += 2;
                consumed += 2;
                break;
            }
        }
    }
    if ((kind << 16) == 0x20000) {
        content->field5F4 = panel->field25;
    }
    content->field5F5 = rows;
    content->field5F1 = 0;
    content->field5FC = 0;
    content->field5FD = 0;
    content->field5F2 = 0;
}
