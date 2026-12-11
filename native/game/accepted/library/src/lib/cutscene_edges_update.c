#include "game/dispatch_edges.h"

typedef struct { s32 value[4]; } DispatchFlags;
extern DispatchFlags D_80243CE8;

void cutscene_edges_update(void)
{
    DispatchFlags enabled = D_80243CE8;
    DispatchEdgePosition *previous = 0;
    s32 index;
    s32 slot;
    if (g_cutscene_dispatch_state) {
        s32 mask = g_cutscene_dispatch_state->mask;
        if (g_cutscene_dispatch_state->active != 1) return;
        if (mask & 2) enabled.value[0] = 0;
        if (mask & 16) enabled.value[1] = 0;
        if (mask & 8) enabled.value[2] = 0;
        if (mask & 64) enabled.value[3] = 0;
        {
            CutsceneSceneManager *initial_scene;
            index = 0;
            initial_scene = g_cutscene_scene_manager;
            mask = 29;
            for (; index < 4; index++) {
                DispatchEdgePosition *record = (DispatchEdgePosition *)initial_scene->edge_records[mask - index];
                if (record) previous = record;
            }
        }
        {
            CutsceneSceneManager *scene;
            u8 *state;
            s32 *flag;
            index = 0;
            scene = g_cutscene_scene_manager;
            slot = 29;
            state = (u8 *)g_cutscene_dispatch_state;
            flag = enabled.value;
        next_slot:
            if (*flag == 0) {
                if (scene->edge_records[slot] == 0) {
                    scene->edge_records[slot] = *(DispatchEdgePosition **)(state + 0xA8);
                    if (previous) {
                        ((DispatchEdgePosition *)scene->edge_records[slot])->x = previous->x;
                        ((DispatchEdgePosition *)scene->edge_records[slot])->y = previous->y;
                    }
                }
            } else if (scene->edge_records[slot]) {
                scene->edge_records[slot] = 0;
            }
            slot--;
            state += 4;
            index++;
            flag++;
            if (index < 4) goto next_slot;
        }
    }
}
