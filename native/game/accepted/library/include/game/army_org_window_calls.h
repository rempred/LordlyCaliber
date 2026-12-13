#ifndef GAME_ARMY_ORG_WINDOW_CALLS_H
#define GAME_ARMY_ORG_WINDOW_CALLS_H

#include "game/army_org_window.h"

void army_org_draw_text_scroll_arrows(ArmyOrgWindow *window, u8 first, u8 selected);
void func_00090E54(s32 unused, s32 window_address, u8 page);
void army_org_draw_three_choice_dialog(s32 unused, s32 window_address, u8 page);
void army_org_draw_two_choice_dialog(s32 unused, s32 window_address, u8 page);
void D_801AA114(s32 unused, s32 window_address, u8 page);
void D_801AA2B8(s32 unused, s32 window_address, u8 page);
void D_801A43F4(s32 unused, s32 window_address, u8 page);
s32 army_org_open_animated_window(u16 kind, u8 order, ArmyOrgWindowCallback callback,
                  s16 x, s16 y, s16 w, s16 h,
                  s16 target_x, s16 target_y, s16 target_w, s16 target_h);
s32 army_org_create_window(u16 kind, u8 order, ArmyOrgWindowCallback callback,
                  s16 x, s16 y, s16 w, s16 h);

#endif
