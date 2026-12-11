#include "game/army_org_draw_calls.h"
#include "game/scenario_panel_rect.h"

#include "game/army_org_icon_texture.h"

void func_00087200(s32 x, s32 y, s32 index)
{
    Icon151 *icon = &D_801EE888[(u16)index];
    PANEL_RECT(x, y, x + icon->w, y + icon->h, icon->s, icon->t);
}
