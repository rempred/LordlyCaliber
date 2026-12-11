#include "game/ovl18_table_script.h"

#include "game/army_records.h"
#include "game/character_record.h"

s32 func_001C3D14(TableScript *script)
{
    MapUnit *unit = g_map_unit_ptrs[script->cursor.fetched[1]];

    if (table_script_unit_active(unit)) {
        SquadRecord *squad = &g_squad_records[unit->squad_index];
        u32 slot;
        u16 percent = *(u16 *)(script->cursor.fetched + 2);
        for (slot = 0; slot < 5; slot++) {
            u8 member = ((u8 *)squad + slot)[2];
            CharacterRecord *record;
            if ((member == 0) | (member >= 100U)) {
                continue;
            }
            record = &g_player_character_records[member].record;
            record->hp = (record->max_hp * percent) / 100;
        }
    }
    script->cursor.fetched += 4;
    return 0;
}
