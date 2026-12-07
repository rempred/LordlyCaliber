#include "game/scenario_graphics_request.h"

void bzero(void *p, s32 size);
u8 *func_00145914(u16 a) {
    u16 msg[4];
    u16 *p = msg;
    bzero(p, 8);
    p[0] = a;
    return func_00145538(4, p);
}
