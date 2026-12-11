#include "game/stage_site.h"
extern s32 D_801F1070;
s32 stage_site_is_hq_liberated(void) {
    s32 i;
    for (i = 0; i < D_801F1070; i++) {
        u16 f = g_stage_site_records[i].flags;
        if (f & 0x10) {
            if (!(f & 2)) {
                break;
            }
            return 1;
        }
    }
    return 0;
}
