#include "game/character_record.h"
extern void bzero(void *destination, s32 length);

u8 func_00041f48(void)
{
    u8 used[100];
    s32 index;
    CharacterRecord56 *character;

    bzero(used, sizeof(used));
    for (index = 1; index < 100; index++) {
        character = &g_player_character_records[index];
        if (character->record.primary_class_id)
            used[character->field_34] = 1;
    }
    for (index = 1; index < 100; index++) {
        if (!used[index])
            break;
    }
    return index;
}
