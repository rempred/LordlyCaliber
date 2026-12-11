#include "game/battle_scene.h"
#include "game/scene_projection.h"

typedef float f32;
void * func_00001330(unsigned int);
void bzero(void *p, s32 n);
extern s32 D_801CEAB0;
extern f32 D_801CE8EC;
extern f32 D_801CE8F0;
extern f32 D_801CE8F4;
extern s32 D_801F0400;
extern f32 D_801F0540;
extern f32 D_801F0544;
extern f32 D_801F0548;
void D_801BE71C(void);
void func_002410A0(void);
void func_0023B3E0(void);
void D_8020B030(void);
void func_00242638(s32 k) {
    D_801BE71C();
    g_battle_scene_context = func_00001330(0x6094);
    bzero(g_battle_scene_context, 0x6094);
    g_battle_scene_context->field_6073 = k;
    func_002410A0();
    func_0023B3E0();
    D_801AEA90();
    D_8020B030();
    D_801CEAB0 = 0x3F;
    D_801F0400 = 0;
    D_801F0540 = D_801CE8EC;
    D_801F0544 = D_801CE8F0;
    D_801F0548 = D_801CE8F4;
    g_battle_scene_context->result_phase = 0;
}
