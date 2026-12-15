#ifndef OB64_GAME_PANEL_CONSTRUCTOR_H
#define OB64_GAME_PANEL_CONSTRUCTOR_H

#include "game/cutscene_panels.h"

Panel *panel_create(u16 kind, u8 flags, PanelCallback callback,
                     s16 x0, s16 y0, s16 x1, s16 y1);

Panel *func_00051eb0(u16 kind, u8 b, PanelCallback fn,
                     s16 x, s16 y, s16 w, s16 h,
                     s16 x2, s16 y2, s16 w2, s16 h2);

#endif
