#include "game/ovl18_table_script.h"
#include "common/syncprintf.h"

extern const char D_8022F840[];

s32 func_001C91A8(TableScript *script)
{
    func_00023940(D_8022F840);
    script->cursor.fetched += 4;
    return 0;
}
