#ifndef GAME_ARMY_ORG_WINDOW_CALLS_H
#define GAME_ARMY_ORG_WINDOW_CALLS_H

#include "game/army_org_window.h"

void func_0008b910(ArmyOrgWindow *window, u8 first, u8 selected);
void func_00090E54(s32 unused, s32 window_address, u8 page);
void func_00096b74(s32 unused, s32 window_address, u8 page);
void func_00096d18(s32 unused, s32 window_address, u8 page);
void D_801AA114(s32 unused, s32 window_address, u8 page);
void D_801AA2B8(s32 unused, s32 window_address, u8 page);
void D_801A43F4(s32 unused, s32 window_address, u8 page);
s32 func_000b93d4(u16 kind, u8 order, ArmyOrgWindowCallback callback,
                  s16 x, s16 y, s16 w, s16 h,
                  s16 target_x, s16 target_y, s16 target_w, s16 target_h);
s32 func_000b94b0(u16 kind, u8 order, ArmyOrgWindowCallback callback,
                  s16 x, s16 y, s16 w, s16 h);

#endif
