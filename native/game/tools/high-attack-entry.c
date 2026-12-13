/* Enter the resident module only after its lifetime check. The iterator's
 * activation flag lives in the unused end of its own overlay allocation. */
#include "common/types.h"
extern void lc_load_high_attack(void);
#ifdef LC_ITERATOR
extern u32 lc_next(u32, int);
u32 battle_command_next_offset(u32 offset)
{
    lc_load_high_attack();
    return lc_next(offset, 1);
}
#else
extern void lc_run(void);
void LC_OWNER(void)
{
    lc_load_high_attack();
    lc_run();
}
#endif
