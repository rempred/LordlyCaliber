#include "game/ovl08_resource_slots.h"

extern void *resource_alloc(u32 bytes);
extern void func_00145C14(u8 *source, u8 *dest, s32 size);
extern void func_00145C4C(u8 *source, u8 *image, u16 variant, u16 *dest, s32 size);

typedef struct {
    u16 *colors[3];
    u8 *indices[3];
} ResourceFrames;

static __inline__ void set_frame_storage(ResourceFrames *frames, s32 frame_count, s32 color_words,
                                         s32 index_words)
{
    s32 i, total;
    u32 offset;
    ResourceFrames *row;
    i = 0;
    total = 0;
    row = frames;
    offset = sizeof(*frames);
frame:
    /* KMC barrier: preserves frames register allocation and prevents loop hoisting. */
    do {
        u8 *indices;
        u16 *colors = (u16 *)((u8 *)frames + offset);
        offset += color_words * 8;
        total += color_words;
        indices = (u8 *)frames + offset;
        offset += index_words * 8;
        total += index_words;
        row->colors[0] = colors;
        row->indices[0] = indices;
        row = (ResourceFrames *)((u8 *)row + sizeof(row->colors[0]));
        ++i;
        if (i < frame_count)
            goto frame;
    } while (0);
    if (total != (color_words + index_words) * frame_count) {
        for (;;) {
        }
    }
}

u8 *func_001453E8(u16 variant)
{
    s32 frame_count, color_words, index_words;
    ResourceFrames *frames;
    s32 i, image_size;
    u8 *image;
    frame_count = 3;
    color_words = 0x100;
    index_words = 0x40;
    frames = resource_alloc(0x1E20);
    set_frame_storage(frames, frame_count, color_words, index_words);
    image = func_0014595C(0x4F4);
    image_size = 0x400;
    for (i = 0; i < frame_count; i++) {
        u8 *source = func_00145914(0x4F5 + i);
        func_00145C4C(source, image, variant, frames->colors[i], image_size);
        func_00145C14(source, frames->indices[i], image_size);
        func_00145290(source);
    }
    func_00145290(image);
    return (u8 *)frames;
}
