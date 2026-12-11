#ifndef OB64_GAME_OVL18_TABLE_SCRIPT_H
#define OB64_GAME_OVL18_TABLE_SCRIPT_H

#include "common/types.h"
#include "game/map_unit.h"

typedef struct {
    u8 active;
    u8 state;
    u8 reserved02[2];
    u8 *base;
    union {
        u8 *value;
        u8 *volatile fetched;
    } cursor;
    u8 reserved0C[0x20];
    union {
        float position[3];
        s32 words[3];
        s16 halves[6];
    } operand;
} TableScript;

typedef struct {
    u8 unk00;
    u8 state;
    u8 unk02[2];
    u8 *base;
    u8 *volatile pc;
    u16 depth;
    u8 unk0E[2];
    u8 *stack[4];
    u16 loopDepth;
    u16 loopCount[4];
    u8 unk2A[2];
    u16 cond;
} ScriptCtx;

extern ScriptCtx *func_001BAAF0(u8 *base, s32 offset, s32 slot);
extern void func_001BA3EC(s32 id);

static inline s16 table_script_unit_active(MapUnit *unit)
{
    if (unit && (unit->flags & 0x11)) {
        return 1;
    }
    return 0;
}

#endif
