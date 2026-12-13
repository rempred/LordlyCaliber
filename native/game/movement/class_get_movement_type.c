#include "movement_config.h"
extern int lc_movement_kind(unsigned int);
extern int lc_movement_rule(unsigned int, unsigned int);
extern int lc_movement_profile_selector(unsigned int, int);
extern unsigned char lc_movement_raw(int, int);
extern float lc_movement_factor(unsigned int, float, int);
extern unsigned char lc_movement_class_records[];
#include "game/character_record.h"
#include "game/class_field_lookups.h"

u8 lc_movement_raw(int primary_class_id, int secondary_class_id)
{
    CharacterClassRecord *classes;
    int primary_class;
    int alternate_class;

    classes = (CharacterClassRecord *)lc_movement_class_records;
    primary_class = primary_class_id & 0xFF;
    alternate_class = secondary_class_id & 0xFF;
    if (classes[primary_class].related_class_id == alternate_class) {
        return classes[primary_class].movement_type;
    }

    return classes[alternate_class].movement_type;
}

u8 func_00043ad8(int a, int b) { return lc_movement_kind(lc_movement_raw(a,b)); }
