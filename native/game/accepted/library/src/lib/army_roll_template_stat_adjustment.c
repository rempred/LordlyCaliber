/*
 * Roll the random component of a roster template's stat adjustment.
 * Sum six rolls modulo 100, multiply by the requested scale and divide by 600.
 */
#include "game/loader_2447a0_entries.h"
extern int rand(void);
extern const double D_801D7B90;

double func_00248A3C(double scale)
{
    double sum = 0.0;
    sum += rand() % 100;
    sum += rand() % 100;
    sum += rand() % 100;
    sum += rand() % 100;
    sum += rand() % 100;
    sum += rand() % 100;
    return sum * scale / D_801D7B90;
}
