#include "game/descriptor_15_image_scene.h"
#include "game/descriptor_15_palettes.h"
#include "game/descriptor_15_load_palette.h"
#include "game/combat_draw_commands.h"

extern u8 D_801B8C20[];
extern u16 D_800C4B28;
void func_001CEE8C(SizeCE *image, s32 left, s32 top, s32 right, s32 bottom, s32 x, s32 y);

void func_001DEE0C(void)
{
    SizeCE *image;

    if ((u32)(D_801B8BDC->animation.resources.frame - 96) < 48) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8C20);
        image = D_801B8BDC->images[16];
        if (D_801B8BDC->selection == 0) {
            DESCRIPTOR15_LOAD_PALETTE(second_palette(image));
        } else {
            DESCRIPTOR15_LOAD_PALETTE(first_palette(image));
        }
        func_001CEE8C(image, 15, 10, image->w - 20, image->h - 18, 174, 24);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        image = D_801B8BDC->images[17];
        if (D_801B8BDC->selection == 1) {
            DESCRIPTOR15_LOAD_PALETTE(second_palette(image));
        } else {
            DESCRIPTOR15_LOAD_PALETTE(first_palette(image));
        }
        func_001CEE8C(image, 15, 1, image->w - 20, image->h - 18, 174, 119);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        image = D_801B8BDC->images[18];
        if (D_801B8BDC->selection == 2) {
            DESCRIPTOR15_LOAD_PALETTE(second_palette(image));
        } else {
            DESCRIPTOR15_LOAD_PALETTE(first_palette(image));
        }
        func_001CEE8C(image, 9, 1, image->w - 25, image->h - 18, 28, 120);
    }
}

static s32 func_001DF2C0(void)
{
    u32 selection = D_801B8BDC->selection;
    if (D_800C4B28 & 0x808) {
        if (selection == 1 && D_801B8BDC->values[0] != -1) {
            D_801B8BDC->selection = 0;
        }
    } else if (D_800C4B28 & 0x404) {
        if (selection == 0 && D_801B8BDC->values[1] != -1) {
            D_801B8BDC->selection = 1;
        }
    } else if (D_800C4B28 & 0x101) {
        if (selection == 2 && D_801B8BDC->values[D_801B8BDC->previous] != -1) {
            D_801B8BDC->selection = D_801B8BDC->previous;
        }
    } else if (D_800C4B28 & 0x202) {
        if (selection < 2 && D_801B8BDC->values[2] != -1) {
            D_801B8BDC->previous = selection;
            D_801B8BDC->selection = 2;
        }
    }
    return selection != D_801B8BDC->selection;
}
