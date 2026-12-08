#include "game/character_record.h"

void func_00083080(CharacterRecord56 *entry);

void func_000834f8(u16 mode)
{
    s32 index;
    CharacterRecord56 *entries = g_player_character_records;

    for (index = 1; index < 100; index++) {
        CharacterRecord56 *entry = &entries[index];
        s32 primaryClass = entry->record.primary_class_id;
        s32 secondaryClass = entry->record.secondary_class_id;

        if ((u32)(primaryClass - 0x52) < 6 && (u8)primaryClass == secondaryClass) {
            switch (mode) {
            case 3:
                switch ((u8)primaryClass) {
                case 0x52:
                case 0x55:
                case 0x57:
                    func_00083080(entry);
                    break;
                }
                break;
            case 4:
                if ((u8)primaryClass == 0x53) {
                    func_00083080(entry);
                }
                break;
            }
        }
    }
}
