#include "game/descriptor_15_texture.h"
#include "common/bcopy.h"

typedef Descriptor10ResourceHeader Header;

void *resource_free(void *pointer);
void *resource_alloc(u32 size);

void *func_001D10A4(Header *input, u32 page, u16 *table, u8 *valueOut)
{
    Header *source = func_001D0694(input, page);
    Header *result;
    Header *secondary;
    u32 width;
    u32 height;
    u8 flags;
    s32 secondaryBytes;
    s32 sourceStride;
    s32 secondaryStride;
    s32 primaryBytes;
    s32 destinationStride;
    u8 *secondaryDestination;
    u16 *destination;
    u8 *indices;
    u8 *primary;
    u8 *auxiliary;
    u32 y;

    if (source == 0) return 0;
    if (valueOut != 0) *valueOut = ((u8 *)source)[12];
    width = source->width;
    height = source->height;
    destinationStride = ((width + 3) >> 2) * 8;
    primaryBytes = destinationStride * (s32)height;
    if (source->flags & 4) {
        sourceStride = ((width + 7) >> 3) * 8;
        if (source->flags & 1) secondaryStride = ((width + 15) >> 4) * 8;
        else secondaryStride = sourceStride;
    } else {
        sourceStride = destinationStride;
        if (source->flags & 1) secondaryStride = ((width + 15) >> 4) * 8;
        else secondaryStride = ((width + 7) >> 3) * 8;
    }
    secondaryBytes = secondaryStride * (s32)height;
    {
        s32 allocationBytes = secondaryBytes + 16;
        result = resource_alloc(primaryBytes + allocationBytes);
    }
    secondary = (Header *)((u8 *)result + (primaryBytes + 8));
    result->magic0 = 0x36;
    result->magic1 = 0x34;
    result->field_02 = 0;
    result->flags = 2;
    result->width = width;
    result->height = height;
    secondary->magic0 = 0x36;
    secondary->magic1 = 0x34;
    secondary->field_02 = 4;
    flags = source->flags;
    secondary->width = width;
    secondary->height = height;
    secondary->flags = (flags ^ 1) & 1;
    destination = (u16 *)(result + 1);
    secondaryDestination = (u8 *)(secondary + 1);
    if (source->flags & 4) {
        indices = primary_data(source, 0);
        memcpy(func_001D04F0((u8 *)source, 0), secondaryDestination, secondaryBytes);
        for (y = 0; y < height; y++) {
            u32 remaining = width;
            u16 *destinationRow = destination;
            u8 *sourceRow = indices;
            if (remaining & 1) {
                *destination++ = table[*indices++];
                remaining--;
            }
            if (remaining & 2) {
                *destination++ = table[*indices++];
                *destination++ = table[*indices++];
                remaining -= 2;
            }
            while (remaining != 0) {
                *destination++ = table[*indices++];
                *destination++ = table[*indices++];
                *destination++ = table[*indices++];
                *destination++ = table[*indices++];
                remaining -= 4;
            }
            destination = (u16 *)((u8 *)destinationRow + destinationStride);
            indices = sourceRow + sourceStride;
        }
    } else {
        primary = primary_data(source, 0);
        auxiliary = func_001D04F0((u8 *)source, 0);
        memcpy(primary, destination, primaryBytes);
        memcpy(auxiliary, secondaryDestination, secondaryBytes);
    }
    resource_free(source);
    return result;
}
