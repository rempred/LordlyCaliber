#include "game/loader_scene.h"
#include "common/types.h"
typedef struct { s16 score; u16 id; } Rank;
typedef struct { u16 id[4]; } Order;
typedef struct PanelChoices Choices;
extern Order D_802393C8;
extern u16 D_802390E6[];
extern u8 *g_cutscene_scene_manager, D_801936A6, D_80239084[], D_802390E4[];
void memcpy_aligned(void *dst, const void *src, s32 size);
void *resource_free(void *pointer);

void func_002A4B44(Choices *choices)
{
    Rank ranked[4], swap;
    Order order = D_802393C8;
    u8 *scores = *(u8 **)(g_cutscene_scene_manager + 0x19F4);
    s16 round, i;
    for (round = 0; round < 4; round++) {
        ranked[3].score = scores[0];
        ranked[2].score = scores[1];
        ranked[1].score = scores[3];
        ranked[0].score = scores[2];
        ranked[2].id = 1;
        ranked[1].id = 2;
        ranked[3].id = 0;
        ranked[0].id = 3;
        if (round > 0) ranked[3 - order.id[0]].score -= 32;
        if (round > 1) ranked[3 - order.id[1]].score -= 32;
        if (round > 2) ranked[3 - order.id[2]].score -= 32;
        for (i = 0; i < 3; i++) {
            if (ranked[i].score > ranked[i+1].score) {
                memcpy_aligned(&swap, &ranked[i + 1], 4);
                memcpy_aligned(&ranked[i + 1], &ranked[i], 4);
                memcpy_aligned(&ranked[i], &swap, 4);
                i = -1;
            }
        }
        order.id[round] = ranked[3].id;
    }
    D_801936A6 = (u8)order.id[0] + (u8)order.id[1] * 4 + (u8)order.id[2] * 16 + (u8)order.id[3] * 64;
    for (round = 0; round < 3; round++)
        memcpy_aligned(&choices->ids[round * 4], D_80239084 + (order.id[round] * 3 + round) * 8, 8);
    {
        s32 index = (s16)order.id[0];
        order.id[0] = ((u16 *)D_802390E4)[index * 2];
        order.id[1] = D_802390E6[index * 2];
        memcpy_aligned(&choices->ids[12], &order, 4);
    }
    for (i = 0; i < 13; i++) {
        for (round = 0; round < 14; round++) {
            if ((choices->ids[i] == choices->ids[round]) & (i != round)) {
                choices->ids[round] = 0xFFFF;
                choices->counts[i]++;
            }
        }
    }
    for (i = 0; i < 13; i++) {
        u16 left = choices->ids[i], right = choices->ids[i + 1];
        if (right < left) {
            u16 amount = choices->counts[i+1];
            choices->ids[i+1] = left;
            choices->ids[i] = right;
            choices->counts[i+1] = choices->counts[i];
            choices->counts[i] = amount;
            i = -1;
        }
    }
    for (i = 0; i < 14; i++) {
        if (choices->ids[i] != 0xFFFF) func_00048700(choices->ids[i], (u8)(choices->counts[i] + 1), 0);
    }
    resource_free(*(void **)(g_cutscene_scene_manager + 0x19F4));
    *(void **)(g_cutscene_scene_manager + 0x19F4) = 0;
}
