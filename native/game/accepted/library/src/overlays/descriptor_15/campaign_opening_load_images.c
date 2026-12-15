/*
 * Load the thirteen image slots for the scripted opening.
 * Center the final three images and start slot 10 above the screen.
 */
#include "game/descriptor_15_image.h"

typedef struct {
    SizeCE *image;
    s16 opacity;
    u8 field06[4];
    s16 x, y;
    u8 field0E[2];
} ImageSlot;

extern u8 *D_801B81B0;
void *campaign_load_indexed_resource(s32 archive, s32 index);

void func_001D7514(void)
{
    ImageSlot *slot;
    s32 index;

    for (index = 0; index < 11; index++) {
        slot = (ImageSlot *)(D_801B81B0 + (0x6C0 + index * sizeof(ImageSlot)));
        slot->opacity = 255;
        slot->image = campaign_load_indexed_resource(0x322952, index + 1);
        if (index == 10) {
            slot->x = (320 - slot->image->w) / 2;
            slot->y = -slot->image->h * 2;
        }
    }
    slot = (ImageSlot *)(D_801B81B0 + 0x770);
    slot->image = campaign_load_indexed_resource(0x322952, 0);
    slot->x = (320 - slot->image->w) / 2;
    slot->y = 91;

    slot = (ImageSlot *)(D_801B81B0 + 0x780);
    slot->image = campaign_load_indexed_resource(0x322952, 12);
    slot->x = (320 - slot->image->w) / 2;
    slot->y = 60;
}
