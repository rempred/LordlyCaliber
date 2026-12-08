#include "game/class_field_lookups.h"

typedef struct ClassRowAttackTable {
    u8 unk_00[0x0B];
    u8 front_row_attack_id;
    u8 front_row_attack_count;
    u8 middle_row_attack_id;
    u8 middle_row_attack_count;
    u8 back_row_attack_id;
    u8 back_row_attack_count;
    u8 unk_11[8];
    u8 related_class_id;
    u8 unk_1A[0x2E];
} ClassRowAttackTable;

static inline int lookup_row_attack_count(
    ClassRowAttackTable *classes, int selected_class, int alternate_class, int row_index)
{
    int attack_count;

    if (row_index == 0) {
        attack_count = classes[selected_class & 0xFF].front_row_attack_count;
        return (attack_count == 0xFF) ? classes[alternate_class].front_row_attack_count : attack_count;
    } else if (row_index == 1) {
        attack_count = classes[selected_class & 0xFF].middle_row_attack_count;
        return (attack_count == 0xFF) ? classes[alternate_class].middle_row_attack_count : attack_count;
    } else {
        attack_count = classes[selected_class & 0xFF].back_row_attack_count;
        return (attack_count == 0xFF) ? classes[alternate_class].back_row_attack_count : attack_count;
    }
}

s32 class_get_row_attack_count(s32 primary_class_id, s32 secondary_class_id, s32 row_index)
{
    ClassRowAttackTable *classes = (ClassRowAttackTable *)0x80187C40;
    int selected_class = primary_class_id;
    int alternate_class = secondary_class_id & 0xFF;

    if (classes[selected_class & 0xFF].related_class_id != alternate_class) {
        selected_class = secondary_class_id;
    }

    return lookup_row_attack_count(classes, selected_class, alternate_class, row_index & 0xFF);
}
