#include "game/character_record.h"

extern char *attack_get_name(int attack_id);

char *class_get_middle_row_attack_name(int primary_class_id, int secondary_class_id)
{
    CharacterClassRecord *classes = (CharacterClassRecord *)0x80187C14;
    u8 attack_id;

    /* KMC barrier: preserves prologue sw $ra scheduling before index masking. */
    do {
        attack_id = classes[secondary_class_id & 0xFF].middle_row_attack_id;
    } while (0);
    return attack_get_name(attack_id);
}
