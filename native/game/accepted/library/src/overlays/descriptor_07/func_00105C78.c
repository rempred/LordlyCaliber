#include "common/bcopy.h"
#include "game/stage_map_commands.h"
typedef signed int s32;
typedef unsigned int u32;
extern Unit105 D_801F38D8;
void func_00105C78(Unit105 *u) {
    u32 keep = u->w[0x2A];
    bcopy(&D_801F38D8, u, sizeof(Unit105));
    u->w[0x2A] = keep;
}
