#include "game/character_record.h"
#include "game/class_field_lookups.h"

typedef struct {
    s16 *list;
    s16 x, y;
    s32 unknown08;
} MenuEntry;

extern MenuEntry D_801EF728[];
extern EquipmentSelector g_func_000c4a40_callbacks[];
extern u8 *D_80196AF8;
void func_000c54c0(s32 request);
void func_000c4e5c(u8 *menu, s16 *list, s16 x, s16 y);
u8 func_000bbad0(void);
u8 func_00043dc4(s32 primary, s32 secondary);

void func_000c4a40(void *object, s32 request)
{
    u8 *menu;
    u16 selection;
    s32 index, count;
    u8 *state, *flags, *unit;
    s32 unit_index;
    CharacterRecord *character;
    s16 character_index;
    u8 class_id;

    menu = object;
    selection = request;
    func_000c54c0(0x2E1);
    *(s16 *)(D_80196AF8 + 0x90) = selection;
    func_000c4e5c(menu, D_801EF728[selection].list,
                  D_801EF728[selection].x, D_801EF728[selection].y);
    switch (selection) {
    case 9:
        if (!func_000bbad0()) {
            menu[0xB]++;
        }
        break;
    case 0: case 1: case 5: case 6:
        state = D_80196AF8;
        character_index = *(s16 *)(state + 0x18A);
        flags = state + (character_index * 2 + 0x1872);
        character = &D_80193BC0[character_index].record;
        if (!(*flags & 0x20)) {
            menu[0xB]++;
        }
        if (!(*flags & 8)) {
            menu[0xC]++;
        }
        character_index = *(s16 *)(D_80196AF8 + 0x18A);
        if (character_index == 0) {
            menu[8]++;
            for (index = 5; index < 10; index++) {
                (menu + index)[8]++;
            }
            menu[0xA]++;
            menu[0x12]++;
            menu[0x13]++;
            menu[0x14]++;
            menu[0x17]++;
        } else if (character_index >= 100) {
            menu[8]++;
            for (index = 5; index < 11; index++) {
                (menu + index)[8]++;
            }
            menu[9]++;
            menu[0x18]++;
        } else {
            if (!func_00043dc4(character->primary_class_id, character->secondary_class_id)) {
                menu[0x10]++;
            }
            menu[9]++;
            menu[0xA]++;
            menu[0x17]++;
            menu[0x18]++;
        }
        break;
    case 2: case 3:
        state = D_80196AF8;
        unit_index = *(u16 *)(state + 0x18C);
        unit = state + (unit_index * 54 + 0x117C);
        if (!(unit[1] & 8) && unit[2] == 0xFF) {
            menu[9]++;
        }
        for (index = unit[0x20]; index < 10; index++) {
            (menu + index)[0xD]++;
        }
        break;
    case 7:
        count = 0;
        for (index = 0; index < 4; index++) {
            class_id = D_80196AF8[0x5E9];
            count += (u16)g_func_000c4a40_callbacks[index](class_id, class_id) != 0;
        }
        for (; count < 4; count++) {
            (menu + count)[0xD]++;
        }
        break;
    case 8: {
        u8 *cursor;
        index = 0;
        cursor = menu;
        for (; index < 4; index++) {
            if (!D_80196AF8[0x60C] ||
                !(u16)g_func_000c4a40_callbacks[index](D_80196AF8[0x5E9], D_80196AF8[0x5E9])) {
                cursor[0xB]++;
                cursor++;
            } else {
                cursor++;
            }
        }
        break;
    }
    case 10:
        state = D_80196AF8;
        unit_index = *(u16 *)(state + 0x18C);
        unit = state + (unit_index * 54 + 0x117C);
        if (unit[2] == 0xFF) {
            menu[0xB]++;
        }
        break;
    }
    for (index = 0; (menu + index)[8]; index++) {
    }
    *(s32 *)(menu + 0x3C) = index;
}
