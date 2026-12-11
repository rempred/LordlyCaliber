#include "game/descriptor_15_image_state.h"
#include "common/types.h"


void func_001D9338(void)
{
    u8 *from = 0;
    u8 *to = 0;
    s32 *frame = &D_801B848C->frame;
    s32 plane;

    for (plane = 0; plane < 3; plane++) {
        u8 *out;
        s32 step;
        u8 *pixels;
        s32 index;

        pixels = D_801B8488;
        out = pixels + plane * 0x1000;
        if (*frame < 8) {
            from = pixels + (plane + 6) * 0x1000;
            to = pixels + (plane + 3) * 0x1000;
            step = *frame;
        } else if (*frame < 16) {
            D_801B848C->field110C = 1;
            from = pixels + (plane + 3) * 0x1000;
            to = pixels + (plane + 9) * 0x1000;
            step = *frame - 8;
        } else {
            step = -1;
        }
        if (step >= 0) {
            for (index = 0; index < 0x400; index++) {
                *out = (*to - *from) * step / 8 + *from;
                out++;
                from++;
                to++;
                *out = (*to - *from) * step / 8 + *from;
                out++;
                from++;
                to++;
                *out = (*to - *from) * step / 8 + *from;
                out += 2;
                from += 2;
                to += 2;
            }
        }
    }
    (*frame)++;
}
