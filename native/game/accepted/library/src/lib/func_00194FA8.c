#include "game/army_records.h"
#include "game/map_unit.h"
#include "game/scenario_18f100_slots.h"
extern s32 D_801F3658;
extern s32 D_801F0DE0;
extern u8 D_801F0FDF;
extern u8 D_801F0FE0;
extern u8 D_801F0FE1;
extern u8 D_801969BA[];
extern u16 g_stage_site_records[];
extern u8 D_801971F1[];
s32 D_801DADF0(void *u);
s32 D_801DA228(void *u);
s32 D_801DD244(void);
void D_801DCC48(u8 *sq);
void func_00194FA8(void) {
    MapUnit *u;
    s32 n;
    s32 bit;
    s32 loc;
    s32 i;
    SquadRecord *sq;
    if (func_00191E50() != 0) {
        return;
    }
    u = g_map_unit_ptrs[D_801F3658];
    D_801F0DE0 = 4;
    D_801F0FE1 = D_801DADF0(u);
    D_801F0FDF = 5;
    n = 3;
    if (!(*(u32 *)u & 0x40)) {
        loc = u->location;
    } else {
        loc = g_map_unit_ptrs[D_801969BA[D_801DA228(u) * 11]]->location;
    }
    bit = 0x200;
    {
        u16 f = g_stage_site_records[loc * 18];
        if (f & 0x100) {
            n++;
        } else {
            n += (f & 0x200) == bit;
        }
    }
    if (D_801DD244() != 0) {
        n = 2;
    }
    D_801F0FE0 = n;
    {
        s32 o;
        for (i = 0, sq = g_squad_records, o = 0; i < 30; i++, o += 25) {
            if (D_801971F1[o] & 1) {
                D_801DCC48((u8 *)sq);
            }
            sq++;
        }
    }
}
