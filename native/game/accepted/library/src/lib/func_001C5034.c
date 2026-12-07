#include "game/ovl18_table_script.h"

extern void func_0005c060(void);

s32 func_001C5034(TableScript *script)
{
    func_0005c060();
    script->cursor.fetched += 4;
    return 0;
}
