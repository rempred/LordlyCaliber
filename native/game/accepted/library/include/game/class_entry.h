#ifndef GAME_CLASS_ENTRY_H
#define GAME_CLASS_ENTRY_H

#include "common/types.h"

/* Shifted class-table view starting at +0x2C (0x80187C40) in the 0x48-byte row. */
typedef struct ClassEntry {
    u8 movement_type;
    u8 field_01;
    u16 default_equipment_slot_0;
    u16 default_equipment_slot_1;
    u16 default_equipment_slot_2;
    u16 default_equipment_slot_3;
    u8 field_0A;
    u8 front_row_attack_id;
    u8 front_row_attack_count;
    u8 middle_row_attack_id;
    u8 middle_row_attack_count;
    u8 rear_row_attack_id;
    u8 rear_row_attack_count;
    u8 field_11[4];
    u8 first_history_class_id;
    u8 first_history_level_cutoff;
    u8 second_history_class_id;
    u8 second_history_level_cutoff;
    u8 related_class_19;
    u8 element;
    u8 item_capacity;
    u8 unk_1C[0x2C];
} ClassEntry;

typedef char ClassEntry_size[(sizeof(ClassEntry) == 0x48) ? 1 : -1];

#endif
