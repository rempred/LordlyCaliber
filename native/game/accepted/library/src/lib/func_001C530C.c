#include "game/ovl18_table_script.h"
#include "game/ovl14_names.h"

extern void func_001BDB98(void);
extern void func_001BA37C(void);
extern void func_0005c1a8(void);
extern u16 D_80230594;
extern s32 D_802305A4;
extern s32 D_802305A8[4];
extern u8 D_80197207[][25];

s32 func_001C530C(TableScript *script)
{
    func_001BDB98();
    func_001BA37C();
    D_80230594 = 0;
    D_802305A4 = 0;
    memset_00023780(D_802305A8, sizeof(D_802305A8));
    func_0005c1a8();
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C5370(TableScript *script)
{
    MapUnit *unit = g_map_unit_ptrs[*(u16 *)(script->cursor.fetched + 2)];

    if (table_script_unit_active(unit)) {
        D_80197207[unit->squad_index][0] = script->cursor.fetched[1];
    }
    script->cursor.fetched += 4;
    return 0;
}
