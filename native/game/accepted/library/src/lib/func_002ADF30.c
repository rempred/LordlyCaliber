#include "game/resource_dispatcher.h"
extern unsigned char *g_battle_scene_context;
extern void *resource_free(void *);
extern void func_00201D24(void);
extern void func_001FF108(void);
extern void func_002091F4(void);
extern void func_001F34B0(void);
extern void func_00205228(void);
extern void func_00204F2C(void);
extern void func_002057DC(void);

void func_002ADF30(void)
{
    if (g_battle_scene_context != 0) {
        func_00201D24();
        func_001FF108();
        func_002091F4();
        func_001F34B0();
        func_00205228();
        func_00204F2C();
        func_002057DC();
        resource_free(g_battle_scene_context);
        g_battle_scene_context = 0;
    }
}
