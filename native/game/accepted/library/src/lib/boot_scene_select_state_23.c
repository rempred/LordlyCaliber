/*
 * Select the boot scene record for state 23 using bit 3 of D_80196AEC.
 * The D_8018FE30 path also clears bit 5 before returning the record.
 */
#include "game/boot_scene_record.h"

extern u8 D_80196AEC;

void *func_0005c1d0(void)
{
    u8 flags = D_80196AEC;

    if (!(flags & 8)) {
        D_80196AEC = flags & 0xDF;
        return &D_8018FE30;
    }
    return &D_8018FE44;
}
