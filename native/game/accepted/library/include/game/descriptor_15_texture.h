#ifndef OB64_DESCRIPTOR_15_TEXTURE_H
#define OB64_DESCRIPTOR_15_TEXTURE_H

#include "game/descriptor_10_resource_header.h"

u8 *func_001D03CC(u8 *image, u32 page);
u8 *func_001D04F0(u8 *image, u32 page);
u8 *func_001D059C(u8 *image, u32 page);
Descriptor10ResourceHeader *func_001D0694(Descriptor10ResourceHeader *image, u32 page);
void *func_001D10A4(Descriptor10ResourceHeader *image, u32 page, u16 *palette, u8 *attribute);

static inline u8 *primary_data(Descriptor10ResourceHeader *image, u32 page)
{
    Descriptor10ResourceHeader *record = (Descriptor10ResourceHeader *)func_001D03CC((u8 *)image, page);
    if (record == 0) return 0;
    if (record->flags & 1) return (u8 *)(record + 1);
    return 0;
}

#endif
