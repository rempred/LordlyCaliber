#ifndef OB64_OVL08_MARKER_H
#define OB64_OVL08_MARKER_H
#include "game/ovl08_class_selection.h"
#include "game/ovl08_resource_slots.h"

typedef struct {
    u16 *colors;
    u8 *indices;
    u16 image;
    u8 offset, palette, size, pad_0d;
    u16 last_image;
    u8 last_offset, last_palette, last_size, pad_13;
} MapFrameBuffer;

typedef unsigned long long MapAnimationHeaderWord __attribute__((aligned(4)));

typedef struct {
    u8 state, flags, class_id, mode, palette, direction, step, timer;
} MapAnimationFields;

typedef union {
    MapAnimationFields fields;
    MapAnimationHeaderWord word;
} MapAnimationHeader;

typedef struct {
    MapAnimationHeader header;
    u8 last_class, last_mode, last_palette, last_direction;
    u8 active, pending, pad_0e[2];
    MapFrameBuffer buffers[2];
    s32 callback[2];
    u8 draw_data[0x1C];
} MapAnimation;

typedef struct {
    DisplayUnit *unit;
    u16 flags;
    u8 state, step;
    u8 red, green, blue, alpha, field_0c, pad_0d[3];
    u8 transform[0x18];
    s16 priority;
    u8 pad_2a[6];
    MapAnimation animation;
    u8 pad_8c[0x40];
    s32 callback[4];
} Ovl08Marker;

extern Ovl08Marker **D_801FDA34;
extern u16 D_801FDA32;
extern s32 g_map_unit_active_count;
extern u8 *D_801FCD2C[];
extern s16 D_801FDA58, D_801FDA68, D_801FDA6A;
extern void *D_801FDA5C, *D_801FDA50;
extern void *resource_alloc(u32 size);
extern void memset_00023780(void *dest, s32 count);
extern s32 func_00145210(s32 index, s32 mode);
extern s32 func_00145280(s32 class_id);
extern s32 func_00145EB0(float angle);
extern void func_00145DC8(s32 *dest, s32 value);
extern void func_00145DD0(void *state, s32 value);
extern void func_00145C4C(u8 *source, u8 *image, u16 palette, u16 *colors, s32 size);
extern void func_00145C14(u8 *source, u8 *indices, s32 size);
void func_00146730(MapAnimation *anim, void *transform, s32 palette, s32 class_id, s32 direction, s32 mode);
void func_001469B0(MapAnimation *anim, u8 state);
void func_0014C59C(void *sprite);
void func_0014B0A8(void *sprite);

static __inline__ void ovl08_select_frame(MapAnimation *anim, MapFrameBuffer *buffer)
{
    u8 direction = anim->header.fields.class_id == 0x87 ? 8 : anim->header.fields.direction;
    buffer->offset = D_801FCD2C[direction][anim->header.fields.step * 2 + 1] & 15;
    buffer->image = func_00145210(anim->header.fields.class_id, anim->header.fields.mode);
    buffer->palette = anim->header.fields.class_id == 0x87 ? 0 : anim->header.fields.palette;
    buffer->size = func_00145280(anim->header.fields.class_id);
}

static __inline__ void ovl08_remember_frame(MapFrameBuffer *buffer)
{
    buffer->last_image = buffer->image;
    buffer->last_offset = buffer->offset;
    buffer->last_palette = buffer->palette;
    buffer->last_size = buffer->size;
}
static __inline__ void ovl08_copy_frame(u8 *source, u8 *image, MapFrameBuffer *buffer)
{
    s32 size;
    if (buffer->size != buffer->last_size) { for (;;) {} }
    switch (buffer->size) {
    case 0: size = 0x400; break;
    case 1: size = 0x780; break;
    default: for (;;) {}
    }
    func_00145C4C(source, image, buffer->palette, buffer->colors, size);
    func_00145C14(source, buffer->indices, size);
    ovl08_remember_frame(buffer);
}
extern void (*D_801FD094[])(Ovl08Marker *marker);
void func_001497D0(Ovl08Marker *marker);
void func_00147074(Ovl08Marker *marker);
void func_001497D8(Ovl08Marker *marker);
void func_00149888(Ovl08Marker *marker);
void func_00149954(Ovl08Marker *marker);
void func_00149A10(Ovl08Marker *marker);
void func_0014750C(Ovl08Marker *marker);
#endif
