#ifndef OB64_GAME_DESCRIPTOR_15_IMAGE_RESOURCES_H
#define OB64_GAME_DESCRIPTOR_15_IMAGE_RESOURCES_H

#include "game/descriptor_15_image.h"
#include "game/descriptor_10_resource_header.h"
#include "game/combat_draw_commands.h"

typedef struct {
    s32 x, y, z, selector, id;
    u8 field14[0x4C];
} Descriptor15ImageObject;

typedef struct {
    Descriptor10ResourceHeader *image;
    float translation[3], rotation[3], scale[3];
    u8 field28[8];
} Descriptor15ImageLayer;

typedef struct {
    Descriptor15ImageLayer layers[2];
    Descriptor15ImageObject *objects;
    u32 count;
    void *field68;
    u32 record_count;
    void *field70, *field74, *field78, *field7C;
    u8 field80[0x1C];
} Descriptor15ImageResources;

extern Descriptor15ImageResources D_801BA608;
void cutscene_slide_set_layer_transform(Descriptor15ImageLayer *layer);
void cutscene_slide_draw_image_object(Descriptor15ImageObject *object);
void cutscene_slide_draw_image_strips(SizeCE *image, s16 x, s16 y, s16 format);
void cutscene_slide_draw_16bit_parts(u8 *image);
void cutscene_slide_draw_32bit_parts(u8 *image, u8 mode, int offset_x, int offset_y);
void cutscene_slide_draw_offset_parts(u8 *image, u8 mode, int offset_x, int offset_y);
void cutscene_slide_draw_two_plane_parts(u8 *image);
#endif
