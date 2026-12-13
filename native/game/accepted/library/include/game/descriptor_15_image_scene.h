#ifndef OB64_DESCRIPTOR_15_IMAGE_SCENE_H
#define OB64_DESCRIPTOR_15_IMAGE_SCENE_H

#include "game/descriptor_15_animation.h"
#include "game/descriptor_15_image.h"

typedef struct {
    void *source;
    SizeCE *image;
    s32 top, bottom, left, right;
    s32 x, y;
} Descriptor15ImageEntry;

typedef struct {
    u32 **groups;
    float *view;
} Descriptor15CameraData;

typedef struct {
    Descriptor15CameraData *data;
    float eye[3], at[3];
    float fovy, near_plane, far_plane;
} Descriptor15CameraView;

typedef struct {
    Descriptor15Animation animation;
    Descriptor15CameraView camera;
    SizeCE *images[19];
    SizeCE *grids[2], *templates[2];
    Descriptor15ImageEntry entries[9];
    s32 color, selection, previous, values[3];
    Descriptor15Slot *slots[200];
    s32 last_slot;
} Descriptor15ImageScene;

extern Descriptor15ImageScene *D_801B8BDC;
void *resource_free(void *allocation);
void *resource_alloc(u32 bytes);
void *campaign_load_indexed_resource(s32 archive, s32 index);
u32 campaign_image_pixel_bytes(s32 size, u32 width, s32 height);

static inline SizeCE **descriptor15_image_slot(s32 slot)
{
    Descriptor15ImageScene *scene = D_801B8BDC;
    u32 offset = (u32)slot * sizeof(scene->images[0]);
    u32 field_offset = (u8 *)scene->images - (u8 *)scene;
    return ((SizeCE * *)((u8 *)(offset + (u32)scene) + field_offset));
}

void save_menu_blit_nontransparent_pixels(SizeCE *destination, SizeCE *source, s32 x, s32 y);
SizeCE *save_menu_create_image_from_template(s32 direct_color, s32 alternate);
void save_menu_stamp_preview_corners(Descriptor15ImageEntry *entry);
void save_menu_stamp_slot_header(Descriptor15ImageEntry *entry, s32 index);
void save_menu_draw_progress_summary(void *source, SizeCE *image, s32 x, s32 y, s32 style, s32 count);

#endif
