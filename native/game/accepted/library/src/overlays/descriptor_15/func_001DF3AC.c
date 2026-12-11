#include "game/descriptor_15_image_scene.h"
#include "common/bcopy.h"
#include "game/descriptor_15_palettes.h"

void func_001DF3AC(u32 palette, s32 index)
{
    if (palette < 4) {
        SizeCE *image = *descriptor15_image_slot(index + 16);
        u8 *source;
        if (palette == 0) {
            source = second_palette(image) + 0x110;
        } else {
            source = first_palette(image) + (palette * 16 + 0x130);
        }
        memcpy(source, second_palette(image) + 0x110, 16);
    }
}
