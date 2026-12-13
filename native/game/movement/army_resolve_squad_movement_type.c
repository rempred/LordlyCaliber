#include "movement_config.h"
extern int lc_movement_kind(unsigned int);
extern int lc_movement_rule(unsigned int, unsigned int);
extern int lc_movement_profile_selector(unsigned int, int);
extern unsigned char lc_movement_raw(int, int);
extern float lc_movement_factor(unsigned int, float, int);
typedef unsigned char u8;
typedef unsigned int u32;
typedef signed int s32;

extern u8 D_80186FBC[];

s32 army_resolve_squad_movement_type(u8 first, u8 second, u8 third, u8 fourth, u8 fifth)
{
    u8 values[5];
    u32 order_index;
    s32 slot;

    values[0] = first;
    values[1] = second;
    values[2] = third;
    values[3] = fourth;
    values[4] = fifth;
    for (order_index = 0; order_index < LC_MOVE_COUNT; order_index++) {
        const u8 *cursor = values;
        for (slot = 0; slot < 5; slot++) {
            /* A word temporary avoids an extra byte mask in this leaf. */
            u32 value = *cursor++;
            if (value == D_80186FBC[order_index]) {
                return value;
            }
        }
    }
    return 7;
}
