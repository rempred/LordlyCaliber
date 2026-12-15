/*
 * Test the alpha byte of a four-channel color.
 * func_00202330 returns one for alpha values of 128 or more.
 */
#include "common/types.h"

typedef struct { u8 r, g, b, a; } Color;

int func_00202330(Color rgba)
{
    Color color = rgba;
    int negative_part = color.a;

    /* KMC retains this zero in the final alpha predicate. */
    if (negative_part >= 0) {
        negative_part = 0;
    }
    if (color.a >= 128) {
        return negative_part == 0;
    }
    return 0;
}
