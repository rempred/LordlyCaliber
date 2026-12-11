#include "game/descriptor_15_sprite.h"
#include "common/bcopy.h"

void *resource_alloc(u32 size);
void *resource_free(void *pointer);
u32 resource_read_header_size(u32 key);
void *resource_dma_read(void *destination, u32 key);
void *resource_load_decompressed(u32 key);
void bzero(void *destination, s32 length);

void func_001E3848(u32 archive, s32 selector)
{
    Descriptor15Sprite *model = D_801BA6F8;
    u32 remaining, previous;
    u32 *handles, *layout;
    u32 pointer_bytes, index_bytes, count;
    u8 *cursor, *source, *attributes, *palette_indices, *timers;
    remaining = 9;
    do {
        if (!model->id) goto initialize;
        previous = remaining;
        model++;
        remaining--;
    } while (previous != 0);
initialize:
    model->id = selector | 0x8000;
    handles = resource_alloc(resource_read_header_size(archive));
    resource_dma_read(handles, archive);
    model->key = handles[selector];
    model->chunks = resource_alloc(resource_read_header_size(model->key));
    resource_dma_read(model->chunks, model->key);
    resource_free(handles);
    model->offsets3C = resource_load_decompressed(model->chunks[0]);
    model->offsets38 = resource_load_decompressed(model->chunks[1]);
    layout = resource_load_decompressed(model->chunks[2]);
    model->palettes = resource_load_decompressed(model->chunks[3]);
    model->count44 = model->offsets3C[0] >> 2;
    model->count40 = model->offsets38[0] >> 2;
    model->element = 0;
    model->field10 = 0;
    model->selector = 0;
    model->count = layout[0];
    model->field1C = layout[1];
    model->field20 = layout[2];
    count = model->count;
    model->field24 = layout[3];
    index_bytes = (count + 7) & ~7U;
    pointer_bytes = (count * sizeof(void *) + 7) & ~7U;
    cursor = resource_alloc(pointer_bytes + index_bytes + index_bytes + index_bytes + index_bytes);
    model->parts = (void **)cursor;
    model->allocation = cursor;
    source = cursor + pointer_bytes;
    model->source = source;
    attributes = source + index_bytes;
    model->attributes = attributes;
    palette_indices = attributes + index_bytes;
    model->palette_indices = palette_indices;
    timers = palette_indices + index_bytes;
    model->timers = timers;
    bzero(model->parts, pointer_bytes);
    bzero(model->attributes, index_bytes);
    bzero(model->timers, index_bytes);
    memcpy(layout + 8, model->source, model->count);
    memcpy((u8 *)layout + layout[7], model->palette_indices, model->count);
    resource_free(layout);
}
