#include "game/army_records.h"
#include "game/map_unit.h"

extern s32 D_801F0DE0;
extern s32 D_801F3658;
extern s8 D_801F3680;
extern s16 D_801F36D0;
extern u8 D_801F3674;
s32 func_0012E968(void *);
s32 func_0012E950(s32);
void D_8020CDA0(s32 k);
extern u8 D_801F0FE0;
extern u8 D_801F0FE1;
extern u8 D_801F0FDF;
s32 stage_unit_fatigue_below_90(u8 *);
s32 func_0012F530(void *);
void stage_map_cmd_exit_camp(void) {
    MapUnit *u = g_map_unit_ptrs[D_801F3658];
    if (stage_unit_fatigue_below_90((u8 *)u) != 0) {
        if (u->flags & 0x40) {
            LegionRecord *lg = &g_legion_records[func_0012E968(u)];
            s32 i;
            for (i = 0; i < 5; i++) {
                u8 m = ((u8 *)lg + i)[2];
                if (m != 0xFF) {
                    g_map_unit_ptrs[func_0012E950(m)]->flags &= ~0x20000;
                }
            }
        } else {
            u->flags &= ~0x20000;
        }
        D_801F0DE0 = 4;
        D_801F0FE1 = func_0012F530(u);
        D_801F0FE0 = 0;
        D_801F0FDF = 0;
    } else {
        D_801F0DE0 = 9;
        D_801F3680 = 0xB;
        D_801F36D0 = 0x10;
        D_8020CDA0(9);
        D_801F3674 = 1;
    }
}
