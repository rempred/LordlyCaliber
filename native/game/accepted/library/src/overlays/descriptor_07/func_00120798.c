#include "game/stage_map_dialog_calls.h"
#include "game/map_unit.h"
struct Q7Unit;
extern s32 D_801F0DE0;
extern s32 D_801F0DE8;
extern s32 D_801F3658;
extern u8 D_801F365D;
extern s32 D_801F0E00;
extern s8 D_801F3680;
extern u8 D_801F0E07;
extern s16 D_801F36D0;
void D_8020CDA0(s32 k);
void func_0013A3D8(struct Q7Unit *, s32);
void D_801B2B78(void *unit);
void func_00120798(void) {
    if (D_8019FC8C(0) & 1) {
        switch (D_801F3680) {
        case 5:
            D_8020CDA0(0x17C);
            g_map_unit_ptrs[D_801F3658]->flags &= ~0x20;
            break;
        case 14: {
            MapUnit *unit = g_map_unit_ptrs[D_801F0E00];
            func_0013A3D8((struct Q7Unit *)unit, D_801F0E07);
            D_801B2B78(unit);
            unit->bytes_90[0] = 0;
            unit->bytes_90[2] = 0;
            unit->bytes_90[1] = 0;
            unit->words_7c[2] = -1;
            unit->words_7c[1] = -1;
            unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
            break;
        }
        }
        D_801F3658 = -1;
        D_801F3680 = -1;
        D_801F0DE0 = 0;
        D_801F0DE8 = 0;
        D_801F36D0 = -1;
        D_801F365D &= 0xFE;
    }
}
