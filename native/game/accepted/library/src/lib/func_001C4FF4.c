#include "game/ovl18_table_script.h"

extern u16 D_80230594;
extern s32 D_802305A0;
extern void func_001BA860(ScriptCtx *script);

s32 func_001C4FF4(TableScript *script)
{
    u8 *command = script->cursor.fetched;

    D_802305A0 = *(u16 *)(command + 2);
    D_80230594 |= 8;
    func_001BA860((ScriptCtx *)script);
    return 1;
}
