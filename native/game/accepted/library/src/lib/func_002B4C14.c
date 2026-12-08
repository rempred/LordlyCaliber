#include "game/dispatch_edges.h"

typedef struct { s32 value[4]; } DispatchFlags;
extern DispatchFlags D_80243CE8;

void func_002B4C14(void)
{
    DispatchFlags enabled = D_80243CE8;
    DispatchEdgePosition *previous = 0;
    s32 index;
    s32 slot;
    if (D_8022A970) {
        s32 mask = D_8022A970->mask;
        if (D_8022A970->active != 1) return;
        if (mask & 2) enabled.value[0] = 0;
        if (mask & 16) enabled.value[1] = 0;
        if (mask & 8) enabled.value[2] = 0;
        if (mask & 64) enabled.value[3] = 0;
        {
            DispatchEdgeScene *initial_scene;
            index = 0;
            initial_scene = g_cutscene_scene_manager;
            mask = 29;
            for (; index < 4; index++) {
                DispatchEdgePosition *record = initial_scene->records[mask - index];
                if (record) previous = record;
            }
        }
        {
            DispatchEdgeScene *scene;
            u8 *state;
            s32 *flag;
            index = 0;
            scene = g_cutscene_scene_manager;
            slot = 29;
            state = (u8 *)D_8022A970;
            flag = enabled.value;
        next_slot:
            if (*flag == 0) {
                if (scene->records[slot] == 0) {
                    scene->records[slot] = *(DispatchEdgePosition **)(state + 0xA8);
                    if (previous) {
                        scene->records[slot]->x = previous->x;
                        scene->records[slot]->y = previous->y;
                    }
                }
            } else if (scene->records[slot]) {
                scene->records[slot] = 0;
            }
            slot--;
            state += 4;
            index++;
            flag++;
            if (index < 4) goto next_slot;
        }
    }
}
