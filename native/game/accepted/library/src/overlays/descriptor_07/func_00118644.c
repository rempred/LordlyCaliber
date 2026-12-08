#include "game/battle_clash.h"

extern u16 g_stage_clock_hour;
extern u8 D_801976D9, D_801976DA;
extern u8 D_801976DD, D_801976E9;
extern u32 D_801976E0, D_801976E4, D_801976EC, D_801976F0;
extern u8 D_80193670;
extern void func_80093380(void *, u32);

void func_00118644(u8 source_index, s32 location)
{
    u16 hours = g_stage_clock_hour;

    g_battle_clash_descriptor.flags = 2;
    D_801976D9 = 0;
    g_battle_side0_source.squad_index = source_index;
    D_801976DD = 0;
    D_801976E0 = 0;
    D_801976E4 = 0;
    g_battle_side1_source.squad_index = location;
    D_801976E9 = 0;
    D_801976EC = 0;
    D_801976F0 = 0;
    D_801976DA = hours;
    func_80093380(&D_80193670, 4);
}
