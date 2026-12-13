#include "common/syncprintf.h"
#include "game/ovl18_table_script.h"

extern u8 D_801969B4;
extern u8 D_80196AEC;
extern u8 *D_80193674;
extern s32 D_8022A9F0[][2];
extern s16 *D_80196AF8;

static const char D_8022F840[] = "tusc_hc_test come \n";

void func_001BA5E8(void);

void func_001C9050(void)
{
    func_001BA5E8();
}

static void func_001C906C(void)
{
}

void func_001C9074(void)
{
    ScriptCtx *script;

    if (D_801969B4 >= 13) {
        for (;;) {
        }
    }
    script = func_001BAAF0(0, D_8022A9F0[D_801969B4][0], 0);
    if (D_80196AEC & 4) {
        script->pc = D_80193674;
    }
    func_001BA3EC(D_8022A9F0[D_801969B4][1]);
}

static inline s32 wait_for_operand(TableScript *script, int equal)
{
    u8 *command = script->cursor.fetched;
    s32 waiting = 1;

    if ((D_80196AF8[0x90 + command[1]] == *(s16 *)(command + 2)) == equal) {
        waiting = 0;
        script->cursor.fetched = command + 4;
    }
    return waiting;
}

static s32 func_001C9100(TableScript *script)
{
    return wait_for_operand(script, 1);
}

static s32 func_001C913C(TableScript *script)
{
    return wait_for_operand(script, 0);
}

static s32 func_001C9178(TableScript *script)
{
    if (!script->state) {
        D_80196AF8[0x90] = 999;
        script->state++;
    }
    return 1;
}

s32 func_001C91A8(TableScript *script)
{
    func_00023940(D_8022F840);
    script->cursor.fetched += 4;
    return 0;
}
