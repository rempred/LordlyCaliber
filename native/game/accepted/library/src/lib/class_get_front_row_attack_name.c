#include "game/character_record.h"

extern char *attack_get_name(int attack_id);

char *class_get_front_row_attack_name(int primary_class_id, int secondary_class_id)
{
    CharacterClassRecord *classes;
    int primary_class;
    int alternate_class;
    u8 attack_id;

    classes = (CharacterClassRecord *)0x80187C14;
    primary_class = primary_class_id & 0xFF;
    alternate_class = secondary_class_id & 0xFF;
    if (classes[primary_class].related_class_id == alternate_class) {
        attack_id = classes[primary_class].front_row_attack_id;
    } else {
        attack_id = classes[alternate_class].front_row_attack_id;
    }

    return attack_get_name(attack_id);
}
