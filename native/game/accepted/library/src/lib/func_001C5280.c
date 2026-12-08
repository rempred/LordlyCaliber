#include "game/ovl18_table_script.h"

typedef struct {
    s32 id;
    u16 flags;
    u8 unk06[5];
    u8 bB;
} MapEntry;

extern MapEntry *func_00147B80(s32 id);

s32 func_001C5280(TableScript *script)
{
    MapUnit *unit = g_map_unit_ptrs[*(u16 *)(script->cursor.fetched + 2)];

    if (table_script_unit_active(unit)) {
        u8 *entry = (u8 *)func_00147B80((s32)unit);
        if (entry) {
            entry[0xC8] = script->cursor.fetched[1];
        }
    }
    script->cursor.fetched += 4;
    return 0;
}
