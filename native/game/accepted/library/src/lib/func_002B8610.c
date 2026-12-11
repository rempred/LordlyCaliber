#include "game/battle_scene.h"
extern u8 D_8022A7F0;
void *func_00001330(unsigned int size);
void bzero(void *p, s32 n);
void D_801BE71C(void);
void D_801C1D90(void);
void D_801C1A94(void);
void D_801C2310(void);
void D_801AECA4(u8 a);
void func_002B8610(void) {
    BattleSceneContext *p;
    D_801BE71C();
    p = func_00001330(sizeof(*p));
    g_battle_scene_context = p;
    bzero(p, sizeof(*p));
    g_battle_command_stream = (BattleCommandStream *)g_battle_scene_context->field_57E0;
    D_801C1D90();
    D_801C1A94();
    D_801C2310();
    D_801AECA4(D_8022A7F0);
}
