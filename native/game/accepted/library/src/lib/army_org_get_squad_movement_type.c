#include "game/class_field_lookups.h"
#include "game/character_record.h"

typedef struct AssignmentEntry {
    u8 bytes[54];
} AssignmentEntry;

typedef struct Data {
    u8 unk_0000[0x117C];
    AssignmentEntry entries[1];
} Data;

extern int army_resolve_squad_movement_type(u8, u8, u8, u8, u8);

/* Collect member class results for the selected nine-slot assignment. */
int army_org_get_squad_movement_type(int assignment_index)
{
    u8 values[5];
    int index;
    u8 *clear_output;
    u8 *output;
    u8 *end;
    u8 *entry;
    u8 character_index;
    CharacterRecord56 *characters;
    CharacterRecord56 *character;
    u8 result;

    index = 4;
    clear_output = &values[4];
    assignment_index &= 0xFFFF;
    entry = (*(Data **)0x80196AF8)->entries[assignment_index].bytes;
    do {
        *clear_output = 0;
        index--;
        clear_output--;
    } while (index >= 0);

    index = 0;
    characters = g_player_character_records;
    output = values;
    end = values + 5;
    for (; index < 9; index++) {
        character_index = (entry + index)[4];
        if ((character_index != 0xFF) & ((int)output < (int)end)) {
            if (character_index >= 100) {
                character = g_player_character_records;
            } else {
                character = (CharacterRecord56 *)((character_index * sizeof(CharacterRecord56))
                                                + (int)characters);
            }
            result = class_get_movement_type(character->record.primary_class_id,
                                   character->record.secondary_class_id);
            *output = result;
            output++;
        }
    }

    return army_resolve_squad_movement_type(values[0], values[1], values[2], values[3],
                         values[4]) & 0xFF;
}
