#ifndef OB64_GAME_CUTSCENE_PANEL_GRID_H
#define OB64_GAME_CUTSCENE_PANEL_GRID_H

#include "common/types.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panel_timestamp.h"

typedef struct {
    u16 year;
    u8 month;
    u8 day;
} Date28;

typedef struct {
    s16 end_top;
    s16 end_bottom;
    s16 start_top;
    s16 start_bottom;
    s16 step;
    s16 duration;
    s16 field0C;
} PanelBoundsTransition;

extern PanelBoundsTransition *D_8023DE38;
extern s32 D_8023DE40;
extern s32 D_8023DE44;
extern CombatDrawCommand D_8023DF48[];

extern u8 D_8023DE3C;
extern Date28 D_8023DE84;
extern Date28 D_8023DEAC;
extern Date28 D_8023DEF4;
extern Date28 D_8023DF00;
extern Date28 D_8023DF08;
extern u8 D_8023DF0C;
extern TimeStamp D_8023DF10;
extern s16 D_8023DF16;
extern u8 D_8023DF18[48];

#endif
