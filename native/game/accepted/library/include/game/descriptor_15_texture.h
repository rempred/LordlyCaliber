#ifndef OB64_DESCRIPTOR_15_TEXTURE_H
#define OB64_DESCRIPTOR_15_TEXTURE_H

#include "game/descriptor_10_resource_header.h"

u8 *campaign_get_image_page_record(u8 *image, u32 page);
u8 *campaign_get_image_page_alpha(u8 *image, u32 page);
u8 *campaign_get_image_page_palette(u8 *image, u32 page);
Descriptor10ResourceHeader *func_001D0694(Descriptor10ResourceHeader *image, u32 page);
void *campaign_decode_sprite_page_and_alpha(Descriptor10ResourceHeader *image, u32 page, u16 *palette, u8 *attribute);

static inline u8 *primary_data(Descriptor10ResourceHeader *image, u32 page)
{
    Descriptor10ResourceHeader *record = (Descriptor10ResourceHeader *)campaign_get_image_page_record((u8 *)image, page);
    if (record == 0) return 0;
    if (record->flags & 1) return (u8 *)(record + 1);
    return 0;
}

#endif
