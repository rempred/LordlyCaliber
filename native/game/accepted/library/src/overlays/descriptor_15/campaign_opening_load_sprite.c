/*
 * Load the opening sprite's sequence tables, layout and palettes.
 * Partition Descriptor15Sprite storage into part pointers and byte arrays.
 */
#include "game/descriptor_15_sprite.h"
#include "game/equipment_data.h"
#include "common/bcopy.h"

void *resource_alloc(u32 size);
void *resource_free(void *pointer);
u32 resource_read_header_size(u32 key);
void *resource_dma_read(void *destination, u32 key);
void *resource_load_decompressed(u32 key);
void bzero(void *destination, s32 length);

Descriptor15Sprite *func_001D5894(Descriptor15Sprite *model, s32 first, s32 second,
                                  s32 selector, s32 fourth, s32 equipment)
{
    u32 *handles;
    u32 *layout;
    u32 pointer_bytes, index_bytes, size;
    u8 *next;

    model->id = 0x25;
    handles = resource_alloc(resource_read_header_size(0x3B6CD0));
    resource_dma_read(handles, 0x3B6CD0);
    model->key = handles[model->id - 1];
    model->chunks = resource_alloc(resource_read_header_size(model->key));
    if (!model->chunks) {
        resource_free(handles);
        return 0;
    }
    resource_dma_read(model->chunks, model->key);
    resource_free(handles);
    model->offsets3C = resource_load_decompressed(model->chunks[0]);
    model->offsets38 = resource_load_decompressed(model->chunks[1]);
    layout = resource_load_decompressed(model->chunks[2]);
    model->palettes = resource_load_decompressed(model->chunks[3]);
    model->count44 = model->offsets3C[0] >> 2;
    model->count40 = model->offsets38[0] >> 2;
    model->selector = selector;
    model->field10 = 0;
    model->element = (u8)equipment_get_element((u16)equipment);
    model->count = layout[0];
    model->field1C = layout[1];
    model->field20 = layout[2];
    model->field24 = layout[3];
    index_bytes = (model->count + 7) & ~7U;
    pointer_bytes = (model->count * sizeof(void *) + 7) & ~7U;
    size = pointer_bytes + index_bytes + index_bytes + index_bytes + index_bytes;
    model->allocation = resource_alloc(size);
    model->end = model->allocation + size;
    next = model->allocation;
    model->parts = (void **)next;
    next += pointer_bytes;
    model->source = next;
    next += index_bytes;
    model->attributes = next;
    next += index_bytes;
    model->palette_indices = next;
    next += index_bytes;
    model->timers = next;
    bzero(model->parts, pointer_bytes);
    bzero(model->attributes, index_bytes);
    bzero(model->timers, index_bytes);
    bcopy(layout + 8, model->source, model->count);
    bcopy((u8 *)layout + layout[7], model->palette_indices, model->count);
    resource_free(layout);
    return model;
}
