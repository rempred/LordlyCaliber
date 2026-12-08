#include "game/character_record.h"

u8 class_get_middle_row_attack_id(int primary_class_id, int secondary_class_id)
{
    int alternate_class;
    int entry_offset;
    u8 related_class;

    related_class = ((CharacterClassRecord *)0x80187C14)[primary_class_id & 0xFF].related_class_id;
    alternate_class = secondary_class_id & 0xFF;
    if (related_class != alternate_class) {
        entry_offset = alternate_class * sizeof(CharacterClassRecord);
    } else {
        entry_offset = related_class * sizeof(CharacterClassRecord);
    }

    return ((CharacterClassRecord *)(entry_offset + 0x80187C14))->middle_row_attack_id;
}
