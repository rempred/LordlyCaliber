#include "game/cutscene_scene.h"

typedef float f32;
typedef struct {
    u8 unk000[0xE8];
    s32 wE8;
    s32 wEC;
    s32 wF0;
    s32 wF4;
    u8 unk0F8[0x30];
    f32 field128;
    u8 unk12C[8];
    s16 h134;
    u8 unk136[4];
    s16 h13A;
    u8 unk13C;
    u8 b13D;
    u8 unk13E[7];
    u8 b145;
    u8 b146;
} BUnit;
void func_0029DEC8(s32 i, f32 v, s32 flag) {
    BUnit *u = (BUnit *)g_cutscene_scene_manager->actors[i];
    u->field128 = v;
    u->b145 |= 2;
    if (flag) {
        u->b145 = 4;
    } else {
        u->b145 = 2;
    }
}
