#ifndef OB64_GAME_RDP_SETUP_DISPLAYLIST_H
#define OB64_GAME_RDP_SETUP_DISPLAYLIST_H

#include "common/types.h"

typedef struct Fade {
    float cur;
    float start;
    float end;
    u8 dir;
    float step;
    s32 r;
    s32 g;
    s32 b;
} Fade;

typedef struct Gfx {
    u32 w0;
    u32 w1;
} Gfx;

void emit_rdp_setup_displaylist(Gfx **pp, Fade *f);

#endif
