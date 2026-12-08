#include "game/scenario_1b_sprite.h"

extern u8 D_80187C59[][72];
extern u8 *D_8021C9E0, *D_8021C9E4;
s32 equipment_get_element(s32);
void *resource_load_decompressed(u32);
void *resource_free(void *);

static inline u32 model_kind(s32 primary, s32 secondary, s32 variant, s32 side)
{
    if (D_80187C59[primary][0] == secondary)
        return ((u16 *)D_8021C9E0)[primary * 4 + variant * 2 + side] >> 12;
    return ((u16 *)D_8021C9E0)[secondary * 4 + variant * 2 + side] >> 12;
}

static inline float part_scale(u16 value) { return (value >> 10) + (value & 0x3FF) / 1024.0f; }

SprFrame *func_001B8730(SprFrame *entry, SprRec *model, s32 primary, s32 secondary, s32 variant,
                        s32 side, s32 palette, u32 index)
{
    u32 *offsets = model->res44;
    u16 *record;
    u32 i;
    u32 page = 0;

    if (index >= offsets[0] / 4)
        return 0;
    entry->idx = index;
    record = (u16 *)((u8 *)offsets + offsets[index]);
    entry->n = *record++;
    for (i = 0; i < entry->n; i++) {
        u32 id = record[0];
        u8 *descriptor;
        u8 *frame;
        u16 *colors;

        entry->part[i].cell = id;
        entry->part[i].x = (s16)record[1];
        entry->part[i].y = (s16)record[2];
        entry->part[i].w = record[3];
        entry->part[i].h = record[4];
        entry->part[i].z = record[5];
        entry->part[i].u = part_scale(record[6]);
        entry->part[i].v = part_scale(record[7]);
        record += 8;
        switch (model->bytes48[id]) {
        case 0:
            page = model_kind(primary, secondary, variant, side);
            break;
        case 1:
            page = ((u8 *)D_8021C9E4)[palette];
            break;
        case 2:
            page = (u8)equipment_get_element((u16)palette);
            break;
        }
        descriptor = resource_load_decompressed(model->chunks[id + 4]);
        colors = (u16 *)model->res50 + model->bytes4C[id] * 256;
        if (page >= descriptor[2])
            page = 0;
        frame = func_001B81D8(descriptor, page, colors, 0);
        entry->img[i] = frame;
        resource_free(descriptor);
    }
    return entry;
}
