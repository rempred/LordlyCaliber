#include "game/effect_math_e04.h"

extern int battle_formation_row_to_world_x(int);

int func_0024BE1C(unsigned char value)
{
    return battle_formation_row_to_world_x((value - 20) / 3);
}
