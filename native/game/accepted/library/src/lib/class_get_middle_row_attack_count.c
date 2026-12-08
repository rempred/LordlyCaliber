#include "game/character_record.h"

u8 class_get_middle_row_attack_count(int primary_class_id, int secondary_class_id)
{
    CharacterClassRecord *classes;
    int primary_class;
    int alternate_class;

    classes = (CharacterClassRecord *)0x80187C14;
    primary_class = primary_class_id & 0xFF;
    alternate_class = secondary_class_id & 0xFF;
    if (classes[primary_class].related_class_id == alternate_class) {
        return classes[primary_class].middle_row_attack_count;
    }

    return classes[alternate_class].middle_row_attack_count;
}
