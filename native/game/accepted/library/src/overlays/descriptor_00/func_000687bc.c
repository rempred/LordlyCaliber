#include "game/ovl00_image.h"

extern u8 *D_8019A660;

void func_000687bc(struct NUScTask_s *task)
{
    (void)task;
    if (D_8019A660[0x7E] == 1) {
        D_8019A660[0x7E]++;
    }
    if (D_8019A660[0x7E] == 4) {
        D_8019A660[0x7E]++;
    }
}
