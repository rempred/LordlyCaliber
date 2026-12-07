#include "game/ovl18_table_script.h"

extern u8 D_80197AFC, D_80197AE6, D_80196AEC;
extern u8 *D_801971E8;
extern s32 D_8022CF98[][2];

void func_001C3E0C(void)
{
    ScriptCtx *script;

    if (D_80197AFC >= 10) {
        for (;;) {
        }
    }
    if (!(D_80196AEC & 2)) {
        D_80197AE6 = D_80197AFC;
    }
    script = func_001BAAF0(0, D_8022CF98[D_80197AE6][0], 0);
    if (D_80196AEC & 2) {
        script->pc = D_801971E8;
    }
    func_001BA3EC(D_8022CF98[D_80197AE6][1]);
}
