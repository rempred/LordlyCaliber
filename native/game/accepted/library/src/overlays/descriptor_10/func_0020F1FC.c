#include "game/battle_scene_units.h"
#include "game/battle_scene_color.h"
#include "common/types.h"


void *func_0020F1FC(EffectPosition *effect, int kind, int x, int y, int z)
{
    effect->kind = kind;
    effect->position[0] = effect->initial[0] = x;
    effect->position[2] = effect->initial[2] = z;
    effect->position[1] = effect->initial[1] = y;
    effect->scaled[0] = x * 30;
    effect->scaled[2] = z * 30;
    effect->scaled[1] = y * 30;
    effect->color[0] = func_001FFBFC();
    effect->color[1] = func_001FFCC8();
    effect->color[2] = func_001FFDA4();
    effect->second_color[2] = 255;
    effect->second_color[1] = 255;
    effect->second_color[0] = 255;
    effect->flag = 0;
    return effect;
}
