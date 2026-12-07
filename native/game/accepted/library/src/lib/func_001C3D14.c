#include "game/ovl18_table_script.h"

#include "game/character_record.h"

extern u8 D_801971F0[][25];

s32 func_001C3D14(TableScript *script)
{
    MapUnit *unit = D_801F0CB0[script->cursor.fetched[1]];

    if (table_script_unit_active(unit)) {
        u8 *squad = D_801971F0[unit->squad];
        u32 slot;
        u16 percent = *(u16 *)(script->cursor.fetched + 2);
        for (slot = 0; slot < 5; slot++) {
            u8 member = (squad + slot)[2];
            CharacterRecord *record;
            if ((member == 0) | (member >= 100U)) {
                continue;
            }
            record = &D_80193BC0[member].record;
            record->hp = (record->max_hp * percent) / 100;
        }
    }
    script->cursor.fetched += 4;
    return 0;
}
