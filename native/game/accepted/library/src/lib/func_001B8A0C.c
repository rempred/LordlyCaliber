#include "game/scenario_1b_sprite.h"
#include "common/bcopy.h"

extern u8 D_80187C59[][72];
extern u8 *D_8021C9E0, *D_8021C9E4;
void *resource_alloc(u32);
void *resource_free(void *);
u32 resource_read_header_size(u32);
void *resource_dma_read(void *, u32);
void *resource_load_decompressed(u32);
int equipment_get_element(int);
void bzero(void *, s32);

static inline u16 model_selector(s32 primary, s32 secondary, s32 variant, s32 side)
{
    if (D_80187C59[primary][0] == secondary)
        return ((u16 *)D_8021C9E0)[primary * 4 + variant * 2 + side];
    return ((u16 *)D_8021C9E0)[secondary * 4 + variant * 2 + side];
}

static inline u8 model_kind(s32 primary, s32 secondary, s32 variant, s32 side)
{
    if (D_80187C59[primary][0] == secondary)
        return ((u16 *)D_8021C9E0)[primary * 4 + variant * 2 + side] >> 12;
    return ((u16 *)D_8021C9E0)[secondary * 4 + variant * 2 + side] >> 12;
}

SprRec *func_001B8A0C(SprRec *model, s32 primary, s32 secondary, s32 variant, s32 side, s32 palette)
{
    u32 *handles;
    u32 *layout;
    u32 pointer_bytes, index_bytes, size;
    u8 *next;

    model->id = model_selector(primary, secondary, variant, side) & 0xFFF;
    if (!model->id)
        return 0;
    handles = resource_alloc(resource_read_header_size(0x3B6CD0));
    resource_dma_read(handles, 0x3B6CD0);
    model->chunk = handles[model->id - 1];
    model->chunks = resource_alloc(resource_read_header_size(model->chunk));
    if (!model->chunks) {
        resource_free(handles);
        return 0;
    }
    resource_dma_read(model->chunks, model->chunk);
    resource_free(handles);
    model->res44 = resource_load_decompressed(model->chunks[0]);
    model->res40 = resource_load_decompressed(model->chunks[1]);
    layout = resource_load_decompressed(model->chunks[2]);
    model->res50 = resource_load_decompressed(model->chunks[3]);
    model->kind = model_kind(primary, secondary, variant, side);
    model->byte10 = ((u8 *)D_8021C9E4)[palette];
    model->byte14 = (u8)equipment_get_element((u16)palette);
    model->count = layout[0];
    model->hdr1C = layout[1];
    model->hdr20 = layout[2];
    model->hdr24 = layout[3];
    index_bytes = (model->count + 7) & ~7U;
    pointer_bytes = (model->count * sizeof(void *) + 7) & ~7U;
    size = pointer_bytes + index_bytes + index_bytes + index_bytes + index_bytes;
    model->buf = resource_alloc(size);
    model->bufEnd = model->buf + size;
    next = model->buf;
    model->words = next;
    next += pointer_bytes;
    model->bytes48 = next;
    next += index_bytes;
    model->bytes3C = next;
    next += index_bytes;
    model->bytes4C = next;
    next += index_bytes;
    model->bytes38 = next;
    bzero(model->words, pointer_bytes);
    bzero(model->bytes3C, index_bytes);
    bzero(model->bytes38, index_bytes);
    bcopy(layout + 8, model->bytes48, model->count);
    bcopy((u8 *)layout + layout[7], model->bytes4C, model->count);
    resource_free(layout);
    return model;
}
