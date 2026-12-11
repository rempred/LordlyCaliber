#include "game/cutscene_scene.h"
#include "game/loader_scene.h"
#include "common/types.h"
#include "game/combat_draw_commands.h"
#include "game/scenario_panel_rect.h"
#define PAIR COMBAT_DRAW_PAIR
typedef struct SceneTransition Transition;
extern u8 D_8022AA40[];
extern u32 (*D_801969B0)[16];
void guMtxIdent(void *matrix);

s32 func_002a4044(void)
{
    Transition *found = (Transition *)g_cutscene_scene_manager->field_1CA4;
    Transition *transition;
    s16 strip;
    if (found) {
        transition = found;
        if (transition->mode >= 2) goto live;
    }
    return 0;
live:
    PAIR(0xDE000000, (u32)D_8022AA40);
    { s32 mode = transition->mode;
    if (mode >= 4) goto sync;
    if (mode >= 2) {
        guMtxIdent(D_801969B0);
        PAIR(0xDA380002, (u32)D_801969B0++);
        PAIR(0xE7000000, 0);
        PAIR(0xE3000C00, 0);
        PAIR(0xE200001C, 0x00504240);
        PAIR(0xFCFFFFFF, 0xFFFCF67B);
        { s32 alpha = transition->elapsed * 255 / transition->duration;
          PAIR(0xFA000000, ~alpha & 255); }
        for (strip = 0; strip < 60; strip++) {
            PAIR(0xFD100000, (u32)(transition->image + strip * 0xA00));
            PAIR(0xF5100000, 0x07000000);
            PAIR(0xE6000000, 0);
            PAIR(0xF3000000, 0x074FF01A);
            PAIR(0xE7000000, 0);
            PAIR(0xF510A000, 0);
            PAIR(0xF2000000, 0x4FC00C);
            PANEL_RECT(0, strip * 4, 320, (strip + 1) * 4, 0, 0);
        }
        PAIR(0xD8380002, 0x40);
    }
    }
sync:
    PAIR(0xE7000000, 0);
    return 1;
}
