#include "game/ovl01_sprite.h"
#include "common/bcopy.h"

extern u8 D_80187C59[][72];
extern void *D_8019A790, *D_8019A794;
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
        return ((u16 *)D_8019A790)[primary * 4 + variant * 2 + side];
    return ((u16 *)D_8019A790)[secondary * 4 + variant * 2 + side];
}

static inline u8 model_kind(s32 primary, s32 secondary, s32 variant, s32 side)
{
    if (D_80187C59[primary][0] == secondary)
        return ((u16 *)D_8019A790)[primary * 4 + variant * 2 + side] >> 12;
    return ((u16 *)D_8019A790)[secondary * 4 + variant * 2 + side] >> 12;
}

Model6E *func_0006fe44(Model6E *model, s32 primary, s32 secondary, s32 variant, s32 side, s32 palette)
{
    u32 *handles;
    u32 *layout;
    u32 pointer_bytes, index_bytes, size;
    u8 *next;

    model->id = model_selector(primary, secondary, variant, side) & 0xFFF;
    if (!model->id) return 0;
    handles = resource_alloc(resource_read_header_size(0x3B6CD0));
    resource_dma_read(handles, 0x3B6CD0);
    model->handle = handles[model->id - 1];
    model->p08 = resource_alloc(resource_read_header_size(model->handle));
    if (!model->p08) {
        resource_free(handles);
        return 0;
    }
    resource_dma_read(model->p08, model->handle);
    resource_free(handles);
    model->p44 = resource_load_decompressed(model->p08[0]);
    model->p40 = resource_load_decompressed(model->p08[1]);
    layout = resource_load_decompressed(model->p08[2]);
    model->p50 = resource_load_decompressed(model->p08[3]);
    model->kind = model_kind(primary, secondary, variant, side);
    model->unk10 = ((u8 *)D_8019A794)[palette];
    model->unk14 = (u8)equipment_get_element((u16)palette);
    model->count = layout[0];
    model->unk1C = layout[1];
    model->unk20 = layout[2];
    model->unk24 = layout[3];
    index_bytes = (model->count + 7) & ~7U;
    pointer_bytes = (model->count * sizeof(void *) + 7) & ~7U;
    size = pointer_bytes + index_bytes + index_bytes + index_bytes + index_bytes;
    model->p28 = resource_alloc(size);
    model->p2C = model->p28 + size;
    next = model->p28;
    model->parts = (void **)next;
    next += pointer_bytes;
    model->p48 = next;
    next += index_bytes;
    model->p3C = next;
    next += index_bytes;
    model->p4C = next;
    next += index_bytes;
    model->p38 = next;
    bzero(model->parts, pointer_bytes);
    bzero(model->p3C, index_bytes);
    bzero(model->p38, index_bytes);
    bcopy(layout + 8, model->p48, model->count);
    bcopy((u8 *)layout + layout[7], model->p4C, model->count);
    resource_free(layout);
    return model;
}
