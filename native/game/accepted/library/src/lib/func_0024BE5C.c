#include "game/effect_math_e04.h"

extern int battle_formation_column_to_world_z(int);

int func_0024BE5C(unsigned char value)
{
    return battle_formation_column_to_world_z((value - 20) % 3);
}
