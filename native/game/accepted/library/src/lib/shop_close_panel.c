/*
 * Start closing the shop panel in D_80219F38 and clear its slot.
 * The shop input handler uses this on both confirmation and cancellation.
 */
struct Panel;
#include "common/types.h"

extern void *D_80219F38;
extern void func_00052284(struct Panel *);

void func_0019BAB4(void)
{
    void **slot = &D_80219F38;
    func_00052284(*slot);
    *slot = 0;
}
