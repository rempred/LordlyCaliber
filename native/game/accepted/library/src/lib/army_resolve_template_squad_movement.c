/*
 * Collect movement types for the five members of a new squad.
 * Use player record zero for soldier IDs and resolve the combined type.
 */
#include "game/army_records.h"
#include "game/character_record.h"

unsigned char class_get_movement_type(int, int);
int army_resolve_squad_movement_type(unsigned char, unsigned char, unsigned char, unsigned char, unsigned char);
u8 func_002487E0(u16 k) {
    SquadRecord *sq = &g_squad_records[k];
    u8 v[5];
    s32 i;
    u8 c;
    CharacterRecord *record;
    for (i = 4; i >= 0; i--) {
        v[i] = 0;
    }
    for (i = 0; i < 5; i++) {
        c = ((u8 *)sq + i)[2];
        if (c != 0) {
            if (c >= 100) {
                record = &g_player_character_records[0].record;
            } else {
                record = &g_player_character_records[c].record;
            }
            v[i] = class_get_movement_type(record->primary_class_id, record->secondary_class_id);
        }
    }
    return army_resolve_squad_movement_type(v[0], v[1], v[2], v[3], v[4]);
}
