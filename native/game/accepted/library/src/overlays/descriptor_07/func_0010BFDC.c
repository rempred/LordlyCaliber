#include "game/map_unit.h"
extern s32 D_801F0E00;
extern s32 D_801F0DE0;
extern s32 D_801F3658;
extern s8 D_801F3680;
extern s16 D_801F36D0;
extern u8 D_801F3674;
extern u8 D_801969BA[];
extern s32 D_801F0E04;
s32 func_0012E968(void *);
s32 func_0012E950(s32);
void D_8020CDA0(s32 k);
void func_0010BFDC(void) {
    MapUnit *u = g_map_unit_ptrs[D_801F3658];
    s32 k = func_0012E968(u);
    s32 cur;
    if (!(u->flags & MAP_UNIT_FLAG_LEGION_ANCHOR)) {
        cur = func_0012E950(D_801969BA[k * 11]);
        u = g_map_unit_ptrs[cur];
    } else {
        cur = D_801F3658;
    }
    if (!(u->flags & MAP_UNIT_FLAG_FORCE_PATTERN_0)) {
        D_801F0DE0 = 0x10;
        D_801F0E00 = cur;
        D_801F0E04 = k;
    } else {
        D_801F0DE0 = 9;
        D_801F3680 = 0xC;
        D_801F36D0 = 0xE;
        D_8020CDA0(9);
        D_801F3674 = 1;
    }
}
