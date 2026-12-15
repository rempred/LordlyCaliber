/*
 * Classify roster and grid target IDs with func_0024BCA0. Convert formation
 * indices to world coordinates and test the sign of the target X coordinate.
 */
#include "game/effect_adapters_e08.h"
#include "game/effect_math_e04.h"

typedef s32 (*E08ScalarCallback)(u8 value);

extern const E08ScalarCallback g_func_0024BCE8_callbacks[];

extern int battle_formation_row_to_world_x(int);
extern int battle_formation_column_to_world_z(int);

u32 func_0024BCA0(u32 argument)
{
    /* The public word carrier is consumed through its low byte. */
    u8 value = (u8)argument;

    if (value < 20) {
        return 0;
    }
    if ((u8)(value - 20) < 27) {
        return 1;
    }
    return (u8)(value - 47) < 40 ? 2 : 255;
}

s16 func_0024BCE8(u8 value)
{
    s32 index;

    if (value < 20) {
        index = 0;
    } else if ((u8)(value - 20) < 27) {
        index = 1;
    } else {
        /* Direct constant selection changes KMC's branch lowering.
         * Keep the flag separate and narrow the fallback to a halfword. */
        s32 valid = (u8)(value - 47) < 40;

        if (valid) {
            index = 2;
        } else {
            index = (u16)(valid | 255);
        }
    }
    return g_func_0024BCE8_callbacks[index](value) >= 0;
}

int func_0024BD60(int value)
{
    return ((value & 0xFF) - 20) / 3;
}

int func_0024BD8C(int value)
{
    return ((value & 0xFF) - 20) % 3;
}

int func_0024BDBC(float coordinate)
{
    return (int)((coordinate / 38.0f) + 4.0f);
}

int func_0024BDEC(float coordinate)
{
    return (int)((coordinate / 38.0f) + 1.0f);
}

int func_0024BE1C(unsigned char value)
{
    return battle_formation_row_to_world_x((value - 20) / 3);
}

int func_0024BE5C(unsigned char value)
{
    return battle_formation_column_to_world_z((value - 20) % 3);
}
