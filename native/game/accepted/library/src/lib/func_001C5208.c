#include "game/ovl18_table_script.h"

extern void func_00131A14(MapUnit *unit, s32 first, s32 second);

s32 func_001C5208(TableScript *script)
{
    MapUnit *unit = g_map_unit_ptrs[script->operand.words[0]];

    if (table_script_unit_active(unit)) {
        u8 *command = script->cursor.fetched;
        func_00131A14(unit, command[2], command[3]);
    }
    script->cursor.fetched += 4;
    return 0;
}
