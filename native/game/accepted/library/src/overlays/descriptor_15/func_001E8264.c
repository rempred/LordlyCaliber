#include "game/descriptor_15_image_resources.h"

extern CombatDrawCommand D_801B9628[], D_801B9710[];

void func_001E8264(void)
{
    u32 index;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9628);
    for (index = 0; index < D_801BA608.count; index++) {
        float z = D_801BA608.objects[index].z;
        float first_distance = D_801BA608.layers[0].translation[2] - z;
        float second_distance;
        if (!(first_distance > 0.0f)) first_distance = -first_distance;
        second_distance = D_801BA608.layers[1].translation[2] - z;
        if (!(second_distance > 0.0f)) second_distance = -second_distance;
        if (!(first_distance <= second_distance) && !(z <= D_801BA608.layers[1].translation[2])) {
            func_001E5694(&D_801BA608.objects[index]);
        }
    }
    if (D_801BA608.layers[1].image) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9710);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
        func_001E7884((u8 *)D_801BA608.layers[1].image);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3000A01, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9628);
    for (index = 0; index < D_801BA608.count; index++) {
        float z = D_801BA608.objects[index].z;
        float first_distance = D_801BA608.layers[0].translation[2] - z;
        float second_distance;
        if (!(first_distance > 0.0f)) first_distance = -first_distance;
        second_distance = D_801BA608.layers[1].translation[2] - z;
        if (!(second_distance > 0.0f)) second_distance = -second_distance;
        if (!(first_distance <= second_distance) && !(D_801BA608.layers[1].translation[2] < z)) {
            func_001E5694(&D_801BA608.objects[index]);
        }
    }
}
