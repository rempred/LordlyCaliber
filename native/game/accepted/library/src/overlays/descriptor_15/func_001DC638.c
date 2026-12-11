#include "game/descriptor_15_image_scene.h"
#include "game/descriptor_15_palettes.h"
#include "game/descriptor_15_load_palette.h"
#include "game/dispatch_view.h"

extern s32 D_801B8B60[][7], D_801B8BB4[7], D_801B8BE8;
void guMtxF2L(float matrix[4][4], void *fixed);
u32 func_001CE0C4(s32 size, u32 width);
void func_001CE174(void *image, u32 textureMemory, u32 tile,
                   int type, int format, int width, int height,
                   int x0, int y0, int x1, int y1, u32 palette,
                   u32 cms, u32 cmt, u32 masks, u32 maskt,
                   u32 shifts, u32 shiftt);

s32 func_001DC638(Descriptor15Slot *slot)
{
    Descriptor15ImageScene *scene;
    SizeCE *image;
    s32 *settings;
    s32 index;
    guMtxF2L(slot->transform->matrix, D_801969B0);
    COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0);
    index = slot->index;
    scene = D_801B8BDC;
    image = scene->images[index];
    settings = slot->index < 3 ? D_801B8B60[slot->index] : D_801B8BB4;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (D_801B8BE8 != settings[6]) {
        if (settings[6]) {
            COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
        } else {
            COMBAT_DRAW_PAIR(0xE200001C, 0x552078);
        }
        D_801B8BE8 = settings[6];
    }
    if (image->unk0[2] == 2) {
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        if (D_801B8BDC->values[D_801B8BDC->selection] == slot->index) {
            DESCRIPTOR15_LOAD_PALETTE(second_palette(image));
        } else {
            DESCRIPTOR15_LOAD_PALETTE(first_palette(image));
        }
    } else {
        COMBAT_DRAW_PAIR(0xE3001001, 0);
    }
    func_001CE174((u8 *)(image + 1), 0, 0, image->unk0[2], image->unk0[3],
                  func_001CE0C4(image->unk0[3], image->w), image->h,
                  slot->left, 0, slot->right, image->h - 1, 0,
                  settings[0], settings[1], settings[2], settings[3], settings[4], settings[5]);
    if (slot->resource != 0) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xDB060038, (u32)slot->resource - 0x80000000u);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xDE000000, 0x0E000000);
    }
    COMBAT_DRAW_PAIR(0xD8380002, 0x40);
    D_801969B0++;
    return 0;
}

static s32 func_001DCA34(s32 index)
{
    if ((u32)(index - 13) < 9) return 13;
    if ((u32)(index - 22) < 9) return 22;
    if ((u32)(index - 31) < 9) return 39;
    if ((u32)(index - 40) < 9) return 48;
    if ((u32)(index - 49) < 18) return 49;
    if ((u32)(index - 67) < 18) return 67;
    if ((u32)(index - 85) < 18) return 102;
    if ((u32)(index - 104) < 18) return 121;
    if ((u32)(index - 122) < 18) return 122;
    if ((u32)(index - 140) < 18) return 140;
    if ((u32)(index - 158) < 18) return 175;
    if ((u32)(index - 176) < 18) return 193;
    return 0;
}
