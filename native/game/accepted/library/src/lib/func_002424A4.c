#include "common/types.h"
#include "game/battle_scene.h"
#include "game/sound_channel_table.h"
#include "game/cold_boot_task.h"

extern u16 D_800E8100;
extern SoundChannel g_bgm_sound_channel;
extern u8 D_801CEAAB;
void func_0003fd74(SoundChannel *, s32);
s32 func_00240F50(void);
s32 func_00240F98(void);
void func_0023B4BC(void);
void func_0023FF6C(void);
void func_0024179C(void);
void func_0023DC6C(void);
void func_0023F604(void);
void func_0025FCB4(void);
void battle_scene_sort_draw_queue(void);

s32 func_002424A4(void)
{
    u8 step = g_battle_scene_context->result_phase;
    if (((step != 0) & (step < 4)) && D_800E8100) {
        func_0003fd74(&g_bgm_sound_channel, 30);
        g_battle_scene_context->result_phase = 5;
    }
    switch (g_battle_scene_context->result_phase) {
    case 0:
        D_800EA6B0(&g_bgm_sound_channel, 2, 10);
        g_battle_scene_context->result_phase = 1;
        D_801CEAAB = 0xFF;
        break;
    case 1:
        if (func_00240F50()) g_battle_scene_context->result_phase = 2;
        break;
    case 2:
        func_0023B588(func_00241BE8);
        g_battle_scene_context->result_phase = 3;
        break;
    case 4:
    case 5:
        if (func_00240F98()) g_battle_scene_context->result_phase = 6;
        break;
    case 6:
        return 1;
    }

    func_0023B4BC();
    func_0023FF6C();
    func_0024179C();
    func_0023DC6C();
    func_0023F604();
    if (!(g_battle_scene_context->result_code & 1)) {
        func_0025FCB4();
        g_battle_scene_context->field_6080++;
    }
    battle_scene_sort_draw_queue();
    return 0;
}
