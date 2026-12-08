#ifndef OB64_GAME_OVL18_TABLE_SCRIPT_H
#define OB64_GAME_OVL18_TABLE_SCRIPT_H

#include "common/types.h"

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

typedef struct {
    u32 flags;
    u8 squad;
    u8 unk05[3];
    float x;
    float y;
    float z;
    s32 unk14;
    float heading;
    u8 unk1C[0x30];
    float savedX;
    float savedY;
    float savedZ;
    u8 unk58[0xC];
    s32 unk64;
    u8 unk68[0xC];
    s32 loc;
    u8 unk78[8];
    s32 unk80;
    s32 unk84;
    u8 unk88[9];
    u8 unk91;
    u8 unk92;
    u8 unk93[0xD];
    struct PathJob *job;
    u8 unkA4[4];
    s32 *ids;
    u8 unkAC[0xE];
    u8 unkBA;
} MapUnit;

extern MapUnit *g_map_unit_ptrs[];

static inline s16 table_script_unit_active(MapUnit *unit)
{
    if (unit && (unit->flags & 0x11)) {
        return 1;
    }
    return 0;
}

#endif
