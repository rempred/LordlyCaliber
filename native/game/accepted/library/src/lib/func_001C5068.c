#include "game/ovl18_table_script.h"
extern void func_0005c078(void);
extern u8 D_802305CD;
extern u8 D_802305CC, D_80197AFC, D_80197AE6;
extern u8 D_80196AEC;
extern u16 D_802305C0, D_801951CC[][18];
extern u8 *D_801971E8;

s32 func_001C5068(TableScript *script)
{
    func_0005c078();
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C509C(TableScript *script)
{
    u8 index = script->cursor.fetched[1];
    u16 value = *(u16 *)(script->cursor.fetched + 2);

    D_802305CD = 1;
    script->cursor.fetched += 4;
    D_802305CC = index;
    D_802305C0 = value;
    return 0;
}

static s32 func_001C50DC(TableScript *script)
{
    script->operand.halves[0] = D_80197AFC == D_80197AE6;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C510C(TableScript *script)
{
    s32 index = *(s16 *)(script->cursor.fetched + 2);

    D_801951CC[index][0] &= ~6;
    if (script->cursor.fetched[1]) {
        D_801951CC[index][0] |= 4;
    } else {
        D_801951CC[index][0] |= 2;
    }
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C5170(TableScript *script)
{
    u16 flags = D_801951CC[*(u16 *)(script->cursor.fetched + 2)][0];

    if (flags & 2) {
        script->operand.halves[0] = 0;
    } else if (flags & 4) {
        script->operand.halves[0] = 1;
    } else {
        for (;;) {
        }
    }
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C51D0(TableScript *script)
{
    u8 *saved_pc = *(u8 **)(script->cursor.fetched + 4);

    D_80196AEC |= 2;
    script->cursor.fetched += 8;
    D_801971E8 = saved_pc;
    return 0;
}
