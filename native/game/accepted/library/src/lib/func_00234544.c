#include "game/battle_roster_types.h"

extern signed char g_battle_element_affinity_table[][5];
extern const double D_801F6D10;
extern const double D_801F6D18;

float func_00234544(unsigned int element, BattleRosterRecord *actor)
{
    switch (element) {
    case 1: case 2: case 3: case 4: case 5: case 6:
        break;
    case 11:
        element = 3;
        break;
    case 12:
        element = 4;
        break;
    case 9: case 13:
        element = 1;
        break;
    case 10: case 14:
        element = 2;
        break;
    default:
        element = 0;
        break;
    }

    if (element == 5) {
        return (actor->alignment - 50) * D_801F6D10;
    }
    if (element == 6) {
        return (50 - actor->alignment) * D_801F6D18;
    }
    return g_battle_element_affinity_table[element][actor->element];
}
