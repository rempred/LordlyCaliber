#include "game/cold_boot_task.h"
extern u8 *D_801F0564;
extern u8 *D_801F0568;
struct Task23 *func_0023D050(u8 *p) {
    D_801F0564 = p;
    D_801F0568 = p + 0xF8;
    return func_0023B588(func_0023C114);
}
