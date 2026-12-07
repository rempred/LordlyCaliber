#include "game/ovl18_table_script.h"
#include "game/stage_map_site.h"

s32 func_001C35E0(TableScript *script)
{
    func_0012EA80(*(s16 *)(script->cursor.fetched + 2), script->operand.position);
    script->cursor.fetched += 4;
    return 0;
}
