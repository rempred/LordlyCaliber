#ifndef OB64_GAME_STAGE_MAP_OVERLAY_LOAD_H
#define OB64_GAME_STAGE_MAP_OVERLAY_LOAD_H

#include "common/bcopy.h"
#include "common/types.h"

extern void os_inval_icache(void *start, s32 bytes);
extern void os_inval_dcache(void *start, s32 bytes);
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);

#endif
