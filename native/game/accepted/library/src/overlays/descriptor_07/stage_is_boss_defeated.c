#include "game/stage_map_events.h"
#include "common/types.h"

extern u8 D_8018F481;
extern u32 *D_801F0D28;
extern u32 *D_801F0D2C;
extern u16 D_801952A4;

s32 stage_is_boss_defeated(void)
{
    u32 stage = D_8018F481;
    u32 *unit;

    if (stage == 0x2D || stage == 0x2E) {
        /* KMC reuses the stage test register for the first unit flag. */
        stage = *D_801F0D28;
        stage &= 0x10;
        if (stage) {
            return 0;
        }
        unit = D_801F0D2C;
    } else {
        if ((u8)stage == 8 && (D_801952A4 & 2)) {
            return 1;
        }
        unit = D_801F0D28;
    }
    if (*unit & 0x10) {
        return 0;
    }
    return 1;
}
