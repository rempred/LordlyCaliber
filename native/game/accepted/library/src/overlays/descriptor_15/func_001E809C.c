#include "game/descriptor_15_image_resources.h"

extern CombatDrawCommand D_801B9628[], D_801B9698[];

static inline void draw_layer(Descriptor10ResourceHeader *image)
{
    if (image->magic0 == '6' && image->magic1 == '4') {
        func_001E5FD4((SizeCE *)image, -160, -120, 2);
    } else if (image->field_02 == 1) {
        func_001E65B4((u8 *)image);
    } else if (image->field_02 == 3) {
        func_001E6AF4((u8 *)image, 0, 0, 0);
    } else {
        func_001E6FAC((u8 *)image, 0, 0, 0);
    }
}

static inline void draw_first_layer(void)
{
    if (D_801BA608.layers[0].image) {
        Descriptor10ResourceHeader *image;
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9698);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
        image = D_801BA608.layers[0].image;
        draw_layer(image);
    }
}

void func_001E809C(void)
{
    u32 index;

    draw_first_layer();
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9628);
    for (index = 0; index < D_801BA608.count; index++) {
        float z = D_801BA608.objects[index].z;
        float first_distance = D_801BA608.layers[0].translation[2] - z;
        float second_distance;
        if (!(first_distance > 0.0f)) first_distance = -first_distance;
        second_distance = D_801BA608.layers[1].translation[2] - z;
        if (!(second_distance > 0.0f)) second_distance = -second_distance;
        if (!(second_distance < first_distance)) {
            func_001E5694(&D_801BA608.objects[index]);
        }
    }
}
