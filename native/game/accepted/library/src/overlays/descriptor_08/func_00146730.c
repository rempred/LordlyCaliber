#include "game/ovl08_marker.h"

static __inline__ s32 direction_for(MapAnimation *anim)
{
    const MapAnimationHeaderWord *header = &anim->header.word;
    s32 direction;
    /* The class occupies byte two of the big-endian header. */
    if ((u8)(*header >> 40) != 0x87)
        direction = anim->header.fields.direction;
    else
        direction = 8;
    return direction;
}

static __inline__ void select_pending(MapAnimation *anim, MapFrameBuffer *buffer)
{
    u8 direction = direction_for(anim);
    buffer->offset = D_801FCD2C[direction][anim->header.fields.step * 2 + 1] & 15;
    buffer->image = func_00145210(anim->header.fields.class_id, anim->header.fields.mode);
    buffer->palette = anim->header.fields.class_id == 0x87 ? 0 : anim->header.fields.palette;
    buffer->size = func_00145280(anim->header.fields.class_id);
}

#define FRAME_AT(row) ((MapFrameBuffer *)((row) + 0x10))

void func_00146730(MapAnimation *anim, void *transform, s32 palette, s32 class_id, s32 direction, s32 mode)
{
    u32 i;

    memset_00023780(anim, 4);
    anim->last_class = anim->header.fields.class_id = class_id;
    anim->last_palette = anim->header.fields.palette = palette;
    anim->last_mode = anim->header.fields.mode = mode;
    anim->last_direction = anim->header.fields.direction = direction;
    for (i = 0; i < 2; i++) {
        u8 *row = (u8 *)anim + i * sizeof(MapFrameBuffer);
        MapFrameBuffer *buffer;
        u32 size;
        u8 *image, *source;
        switch (func_00145280(anim->header.fields.class_id)) {
        case 0:
            size = 0x400;
            break;
        case 1:
            size = 0x780;
            break;
        default:
            for (;;) {
            }
        }
        FRAME_AT(row)->colors = resource_alloc(size * 2);
        FRAME_AT(row)->indices = resource_alloc(size / 2);
        buffer = FRAME_AT(row);
        select_pending(anim, buffer);
        FRAME_AT(row)->last_image = FRAME_AT(row)->image;
        FRAME_AT(row)->last_offset = FRAME_AT(row)->offset;
        FRAME_AT(row)->last_palette = FRAME_AT(row)->palette;
        FRAME_AT(row)->last_size = FRAME_AT(row)->size;
        image = func_0014595C(FRAME_AT(row)->image);
        source = func_00145914(FRAME_AT(row)->image + FRAME_AT(row)->offset);
        ovl08_copy_frame(source, image, FRAME_AT(row));
        func_00145290(image);
        func_00145290(source);
    }
    func_00145DC8(anim->callback, (s32)func_0014B0A8);
    func_00145DD0(anim->callback, (s32)transform);
    anim->draw_data[11] = anim->draw_data[12] = anim->draw_data[13] = anim->draw_data[14] = 255;
    *(float *)(anim->draw_data + 0x18) = 0;
    *(float *)(anim->draw_data + 0x10) = *(float *)(anim->draw_data + 0x14) = 1;
    anim->header.fields.state = 3;
}
