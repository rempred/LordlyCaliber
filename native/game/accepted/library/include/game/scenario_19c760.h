#ifndef OB64_GAME_SCENARIO_19C760_H
#define OB64_GAME_SCENARIO_19C760_H

#include "game/cutscene_panels.h"

u8 func_0019C760(void *entries);
void func_0019D64C(Panel *panel, s32 page);
void func_0019E2E0(Panel *panel, s32 page);
void func_0019F830(Panel *panel, s32 page);
void func_0019FF9C(s32 x, s32 y, s32 value, s32 digits);
void func_001A0264(Panel *panel, s32 page);
s32 func_001A11F8(s32 unit_index, s32 other_index);
s32 func_001A131C(u8 slot, u8 mode);
void func_001A1440(void);
void func_001A1B38(void);
s32 func_001A215C(u8 group_index, u8 direction);
void func_001A2580(void);
void func_001A2990(s32 site);

/* The resident loader calls this slab entry through its VRAM symbol. */
void func_8021B1B0(s32 site);

#endif
