#include "game/ovl08_marker.h"

extern u16 D_801FDA60;

static __inline__ MapFrameBuffer *pending_buffer(MapAnimation *anim)
{
    return &anim->buffers[anim->pending];
}

static __inline__ s32 collect_batch(void)
{
    s32 queued = 0, count = 0;
    MapAnimation **batch;

    while (D_801FDA68 != D_801FDA6A && queued < (s16)D_801FDA60) {
        MapAnimation *anim = ((MapAnimation **)D_801FDA5C)[D_801FDA68++];
        s32 i, found;
        if (D_801FDA68 >= D_801FDA58)
            D_801FDA68 = 0;
        found = 0;
        for (i = 0; i < D_801FDA32; i++) {
            Ovl08Marker *marker = D_801FDA34[i];
            if (marker && &marker->animation == anim) {
                found = 1;
                break;
            }
        }
        if (found) {
            MapFrameBuffer *buffer = pending_buffer(anim);
            if (buffer->image == buffer->last_image && buffer->offset == buffer->last_offset &&
                buffer->palette == buffer->last_palette && buffer->size == buffer->last_size) {
                func_001469B0(anim, 2);
            } else {
                ((MapAnimation **)D_801FDA50)[count++] = anim;
                queued++;
            }
        }
    }
    batch = D_801FDA50;
    batch[count] = 0;
    return count;
}

void func_001462D0(void)
{
    s32 count = collect_batch();
    s32 i;
    s32 last_image, last_offset;
    u8 *image, *source;
    MapAnimation **batch = D_801FDA50;
    if (count <= 0)
        return;
    {
        s32 row, candidate, limit;
        MapAnimation **sorted;
        /* The last entry is a candidate for every preceding row. */
        for (row = 0, limit = count - 1; row < limit; ++row, limit = count - 1) {
            sorted = batch;
            limit = count;
            for (candidate = row + 1; candidate < limit; candidate++) {
                MapFrameBuffer *right = pending_buffer(sorted[candidate]);
                MapFrameBuffer *left = pending_buffer(sorted[row]);
                if ((right->image == left->image && right->offset < left->offset) ||
                    right->image < left->image) {
                    MapAnimation *swap = sorted[candidate];
                    sorted[candidate] = sorted[row];
                    sorted[row] = swap;
                }
            }
        }
    }
    image = source = 0;
    last_offset = -1;
    last_image = -1;
    for (i = 0; i < count; i++) {
        MapAnimation *anim = ((MapAnimation **)D_801FDA50)[i];
        MapFrameBuffer *buffer = pending_buffer(anim);
        if (last_image != buffer->image) {
            if (image)
                func_00145290(image);
            last_offset = -1;
            image = func_0014595C(buffer->image);
            last_image = buffer->image;
        }
        if (last_offset != buffer->offset) {
            if (source)
                func_00145290(source);
            source = func_00145914(buffer->image + buffer->offset);
            last_offset = buffer->offset;
        }
        ovl08_copy_frame(source, image, buffer);
        func_001469B0(((MapAnimation **)D_801FDA50)[i], 2);
    }
    if (image)
        func_00145290(image);
    if (source)
        func_00145290(source);
}
