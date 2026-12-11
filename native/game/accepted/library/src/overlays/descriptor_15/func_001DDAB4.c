#include "game/descriptor_15_image_scene.h"
#include "game/descriptor_15_palettes.h"
#include "common/bcopy.h"

void func_001DD880(SizeCE *destination, SizeCE *source, s32 x, s32 y);

void func_001DDAB4(void)
{
    SizeCE *source = func_001CED40(0x39A1B0, 16);
    SizeCE *image;
    s32 x, y;
    image = func_001DD220(0, 0);
    {
        u8 *from = first_palette(source);
        memcpy(from, first_palette(image) + 0x130, 16);
        for (y = 0; y < 10; y++) {
            for (x = 0; x < 10; x++) {
                func_001DD880(image, source, (x * 11) + 16, 16 + y * 8);
            }
        }
    }
    D_801B8BDC->grids[0] = image;
    if (image != 0) D_801B8BDC->images[6] = image;
    image = func_001DD220(0, 1);
    {
        u8 *from = first_palette(source);
        memcpy(from, first_palette(image) + 0x130, 16);
        for (y = 0; y < 10; y++) {
            for (x = 0; x < 10; x++) {
                func_001DD880(image, source, (x * 11) + 16, 16 + y * 8);
            }
        }
    }
    D_801B8BDC->grids[1] = image;
    if (image != 0) D_801B8BDC->images[7] = image;
    resource_free(source);
}
