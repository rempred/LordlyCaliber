#include "game/resource_arena.h"

extern void *g_cutscene_fade_state;
extern u8 D_8018FC44[];
extern u8 D_80243DB0[];
void func_0004ebcc(s32 flags);
void func_00001314(void);
void D_8009DAEC(void);
void *func_0004e3bc(void) {
    g_cutscene_fade_state = ((void *)0);
    func_0004ebcc(1);
    func_00001314();
    resource_arena_init(D_80243DB0, 0x80400000U - (u32)D_80243DB0);
    D_8009DAEC();
    return D_8018FC44;
}
void func_0004ebcc(s32 flags);
