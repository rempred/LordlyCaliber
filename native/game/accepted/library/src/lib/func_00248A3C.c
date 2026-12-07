#include "game/loader_2447a0_entries.h"
extern int func_0002CBCC(void);
extern const double D_801D7B90;

double func_00248A3C(double scale)
{
    double sum = 0.0;
    sum += func_0002CBCC() % 100;
    sum += func_0002CBCC() % 100;
    sum += func_0002CBCC() % 100;
    sum += func_0002CBCC() % 100;
    sum += func_0002CBCC() % 100;
    sum += func_0002CBCC() % 100;
    return sum * scale / D_801D7B90;
}
