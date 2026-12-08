typedef unsigned char u8;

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

int class_get_row_attack_id(int primary_class_id, int secondary_class_id, int row_index)
{
    ClassRowAttackTable *classes = (ClassRowAttackTable *)0x80187C40;
    int selected_class = primary_class_id;
    int alternate_class = secondary_class_id & 0xFF;
    int attack_id;

    if (classes[selected_class & 0xFF].related_class_id != alternate_class) {
        selected_class = secondary_class_id;
    }

    row_index &= 0xFF;
    if (row_index == 0) {
        attack_id = classes[selected_class & 0xFF].front_row_attack_id;
        return (attack_id == 0xFF) ? classes[alternate_class].front_row_attack_id : attack_id;
    } else if (row_index == 1) {
        attack_id = classes[selected_class & 0xFF].middle_row_attack_id;
        return (attack_id == 0xFF) ? classes[alternate_class].middle_row_attack_id : attack_id;
    } else {
        attack_id = classes[selected_class & 0xFF].back_row_attack_id;
        return (attack_id == 0xFF) ? classes[alternate_class].back_row_attack_id : attack_id;
    }
}
