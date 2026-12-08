#include "game/ovl01_sprite.h"

extern u8 D_80187C59[][72];
extern void *D_8019A790, *D_8019A794;
s32 equipment_get_element(s32);
void *resource_load_decompressed(u32);
void *resource_free(void *);
u32 func_0006f47c(u32);

static inline u32 model_kind(s32 primary, s32 secondary, s32 variant, s32 side)
{
    if (D_80187C59[primary][0] == secondary)
        return ((u16 *)D_8019A790)[primary * 4 + variant * 2 + side] >> 12;
    return ((u16 *)D_8019A790)[secondary * 4 + variant * 2 + side] >> 12;
}

static inline float part_scale(u16 value)
{
    return (value >> 10) + (value & 0x3FF) / 1024.0f;
}

static inline u32 frame_pitch(u32 format, u32 width)
{
    if (format == 3) return ((width + 3U) >> 2) << 4;
    else if (format == 2) return ((width + 3U) >> 2) << 3;
    else if (format == 1) return ((width + 7U) >> 3) << 3;
    else return ((width + 15U) >> 4) << 3;
}

static inline void tint_frame(u8 *frame)
{
    u32 width = *(u16 *)(frame + 4);
    u32 height = *(u16 *)(frame + 6);
    u32 x, y;
    u32 pitch;
    u8 *row;

    pitch = frame_pitch(frame[3], width);
    row = frame + 8;
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) ((u32 *)row)[x] = func_0006f47c(((u32 *)row)[x]);
        row += pitch;
    }
}

SpriteEntry *func_0006fa94(SpriteEntry *entry, Model6E *model, s32 primary, s32 secondary,
                           s32 variant, s32 side, s32 palette, u32 index, s32 tint)
{
    u32 *offsets = model->p44;
    u16 *record;
    u32 i;
    u32 page = 0;

    if (index >= offsets[0] / 4) return 0;
    record = (u16 *)((u8 *)offsets + offsets[index]);
    entry->count = *record++;
    for (i = 0; i < entry->count; i++) {
        u32 id = record[0];
        u8 *descriptor;
        u8 *frame;
        u16 *colors;

        entry->parts[i].part_index = id;
        entry->parts[i].x = (s16)record[1];
        entry->parts[i].y = (s16)record[2];
        entry->parts[i].width = record[3];
        entry->parts[i].height = record[4];
        entry->parts[i].parameter = record[5];
        entry->parts[i].scale_x = part_scale(record[6]);
        entry->parts[i].scale_y = part_scale(record[7]);
        record += 8;
        switch (model->p48[id]) {
        case 0:
            page = model_kind(primary, secondary, variant, side);
            break;
        case 1: page = ((u8 *)D_8019A794)[palette]; break;
        case 2: page = (u8)equipment_get_element((u16)palette); break;
        }
        descriptor = resource_load_decompressed(model->p08[id + 4]);
        colors = (u16 *)model->p50 + model->p4C[id] * 256;
        if (page >= descriptor[2]) page = 0;
        frame = func_0006f53c(descriptor, page, colors, 0);
        entry->frames[i] = frame;
        if (tint) tint_frame(entry->frames[i]);
        resource_free(descriptor);
    }
    return entry;
}
