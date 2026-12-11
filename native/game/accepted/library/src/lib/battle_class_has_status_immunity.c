#include "game/combat_types.h"

extern unsigned char *g_battle_class_status_immunity_table;

int battle_class_has_status_immunity(int first, int second, int selector)
{
    switch ((u32)selector) {
    case 2: {
        int result = 0;
        if ((g_battle_class_status_immunity_table[(u32)first - 1u] & 8) || (g_battle_class_status_immunity_table[(u32)second - 1u] & 8)) result = 1;
        return result;
    }
    case 8: {
        int result = 0;
        if ((g_battle_class_status_immunity_table[(u32)first - 1u] & 4) || (g_battle_class_status_immunity_table[(u32)second - 1u] & 4)) result = 1;
        return result;
    }
    case 4: {
        int result = 0;
        if ((g_battle_class_status_immunity_table[(u32)first - 1u] & 2) || (g_battle_class_status_immunity_table[(u32)second - 1u] & 2)) result = 1;
        return result;
    }
    case 16: {
        int result = 0;
        if ((g_battle_class_status_immunity_table[(u32)first - 1u] & 1) || (g_battle_class_status_immunity_table[(u32)second - 1u] & 1)) result = 1;
        return result;
    }
    default:
        return 0;
    }
}
