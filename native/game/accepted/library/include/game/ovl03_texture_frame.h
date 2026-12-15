#ifndef OB64_OVL03_TEXTURE_FRAME_H
#define OB64_OVL03_TEXTURE_FRAME_H

#include "common/types.h"
#include "game/boot_command_stream.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u8 pad00[0x104];
    s32 frame;
    u8 pad108[0x40];
    u8 color[2][3];
    u8 pad14E[0x0E];
    float opacity;
} Ovl03TextureState;

extern void *D_801ABA58;
#define OVL03_TEXTURE_STATE ((Ovl03TextureState *)D_801ABA58)

static inline void *ovl03_load_frame_image(u16 image)
{
    return boot_command_stream_dispatch(0x0203C53E, image, -10);
}

static inline void ovl03_draw_texture_frame(const u16 *imageIds, int colorSet)
{
    s32 frame = OVL03_TEXTURE_STATE->frame;
    s32 frameIndex = frame / 6;
    u16 image;
    void *texture;

    frameIndex %= 6;
    image = imageIds[frameIndex];
    /* KMC merges these calls after assigning the frame and image registers.
     * Both paths fetch the same image and emit a single dispatch in retail. */
    if (image == frame || image < frame) {
        texture = ovl03_load_frame_image(image);
    } else {
        texture = ovl03_load_frame_image(image);
    }

    /* Load the 64 x 64 intensity texture, then set its primitive color. */
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD900000, (u32)texture);
    COMBAT_DRAW_PAIR(0xF5900000, 0x07098260);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x077FF100);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5881000, 0x00098260);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC0FC);
    COMBAT_DRAW_PAIR(0xFA000000, ((u32)OVL03_TEXTURE_STATE->color[colorSet][0] << 24)
                     | (OVL03_TEXTURE_STATE->color[colorSet][1] << 16) | (OVL03_TEXTURE_STATE->color[colorSet][2] << 8)
                     | (u8)(OVL03_TEXTURE_STATE->opacity * 255.0f));
}

#endif
