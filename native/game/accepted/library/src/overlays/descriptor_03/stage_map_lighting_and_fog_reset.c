/*
 * Reset map overlay timers and seed D_8018F53F from the stage ID.
 * The light tables use this variant. func_000F16FC sets the initial fog range.
 */
#include "common/types.h"

extern u8 D_8018F481;
extern u8 D_8018F53F;
extern u8 D_8018F55B;
extern u16 D_8018F55C;
extern u16 D_8018F55E;
extern void func_000F16FC(void);

void func_000EE050(void)
{
    u8 selector = D_8018F481;
    D_8018F55B = 0;
    D_8018F55C = 0;
    D_8018F55E = 0;
    D_8018F53F = selector & 3;
    func_000F16FC();
}
