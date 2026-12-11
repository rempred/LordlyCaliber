#include "game/descriptor_15_texture.h"
#include "common/bcopy.h"
#include "game/resource_arena.h"

typedef Descriptor10ResourceHeader Header;

void *resource_free(void *pointer);

static inline u32 subtract_nibbles(u8 previous, u8 delta, u32 highMask)
{
    u32 high = (previous & 0xF0) - (delta & 0xF0);
    u32 low;
    high &= highMask;
    low = (previous & 0x0F) - (delta & 0x0F);
    return (low & 0x0F) | high;
}

static inline u32 subtract_prefix_nibbles(u8 previous, u8 delta)
{
    u32 high;
    u32 low;
    /* KMC barrier: schedules the high-nibble mask before the two-byte prefix. */
    do {
        high = previous & 0xF0;
    } while (0);
    high -= delta & 0xF0;
    low = (previous & 0x0F) - (delta & 0x0F);
    return (low & 0x0F) | high;
}

static inline u32 image_bytes(s32 format, u32 width, s32 height)
{
    u32 stride;
    if (format == 3) {
        stride = ((width + 3) >> 2) << 4;
    } else if (format == 2) {
        stride = ((width + 3) >> 2) << 3;
    } else if (format == 1) {
        stride = ((width + 7) >> 3) << 3;
    } else {
        stride = ((width + 15) >> 4) << 3;
    }
    return stride * height;
}

Header *func_001D0694(Header *header, u32 index)
{
    u32 width = header->width;
    u32 height = header->height;
    s32 primaryStride, alphaStride;
    s32 primaryBytes, alphaBytes;
    Header *record;
    Header *result;
    Header *previous;
    Header *resultRecord;
    if (header->flags & 2) {
        primaryStride = ((width + 3) >> 2) * 16;
        alphaStride = 0;
    } else if (header->flags & 4) {
        primaryStride = ((width + 7) >> 3) * 8;
        if (header->flags & 1) alphaStride = ((width + 15) >> 4) * 8;
        else alphaStride = primaryStride;
    } else {
        primaryStride = ((width + 3) >> 2) * 8;
        if (header->flags & 1) alphaStride = ((width + 15) >> 4) * 8;
        else alphaStride = ((width + 7) >> 3) * 8;
    }
    primaryBytes = primaryStride * (s32)height;
    alphaBytes = alphaStride * (s32)height;
    record = (Header *)func_001D03CC((u8 *)header, index);
    if (index == record->field_02) {
        u32 size = 16;
        if (record->flags & 1) size += primaryBytes;
        if (record->flags & 2) size += alphaBytes;
        if (record->flags & 4) size += 512;
        result = resource_alloc_tree_scan(size);
        memcpy(header, result, 8);
        result->field_02 = 1;
        memcpy(record, result + 1, size - 8);
        ((Header *)(result + 1))->field_02 = 0;
        return result;
    } else {
        u32 size;
        previous = func_001D0694(header, record->field_02);
        size = 16;
        if (record->flags & 1) size += primaryBytes;
        if (record->flags & 2) size += alphaBytes;
        if (record->flags & 4) size += 512;
        result = resource_alloc_tree_scan(size);
        memcpy(header, result, 8);
        resultRecord = result + 1;
        result->field_02 = 1;
        memcpy(record, resultRecord, 8);
        resultRecord->field_02 = 0;
        if (header->flags & 2) {
            u32 *deltaData = (u32 *)primary_data(header, index);
            u32 *previousData = (u32 *)primary_data(previous, 0);
            u32 *outputData = (u32 *)primary_data(result, 0);
            s32 count = (image_bytes(3, width, height)) >> 2;
            while (count--) {
                *outputData++ = *previousData++ ^ *deltaData++;
            }
        } else if (header->flags & 4) {
            u8 *deltaData = primary_data(header, index);
            u8 *deltaAlpha = func_001D04F0((u8 *)header, index);
            u8 *previousData = primary_data(previous, 0);
            u8 *previousAlpha = func_001D04F0((u8 *)previous, 0);
            u8 *outputData = primary_data(result, 0);
            u8 *outputAlpha = func_001D04F0((u8 *)result, 0);
            if (resultRecord->flags & 1) {
                if (resultRecord->flags & 8) {
                    memcpy(deltaData, outputData, image_bytes(1, width, height));
                } else {
                    u32 size = image_bytes(1, width, height);
                    if (size & 1) {
                        u8 deltaValue = *deltaData++;
                        u8 previousValue = *previousData++;
                        size -= 1;
                        *outputData++ = previousValue - deltaValue;
                    }
                    if (size & 2) {
                        {
                            u8 deltaValue = *deltaData++;
                            u8 previousValue = *previousData++;
                            size -= 2;
                            *outputData++ = previousValue - deltaValue;
                        }
                        {
                            u8 previousValue = *previousData;
                            u8 deltaValue = *deltaData++;
                            previousData++;
                            *outputData++ = previousValue - deltaValue;
                        }
                    }
                    while (size) {
                        {
                            u8 deltaValue = *deltaData++;
                            u8 previousValue = *previousData++;
                            size -= 4;
                            *outputData++ = previousValue - deltaValue;
                        }
                        {
                            u8 previousValue = *previousData;
                            u8 deltaValue = *deltaData++;
                            previousData++;
                            *outputData++ = previousValue - deltaValue;
                        }
                        {
                            u8 previousValue = *previousData;
                            u8 deltaValue = *deltaData++;
                            previousData++;
                            *outputData++ = previousValue - deltaValue;
                        }
                        {
                            u8 previousValue = *previousData;
                            u8 deltaValue = *deltaData++;
                            previousData++;
                            *outputData++ = previousValue - deltaValue;
                        }
                    }
                }
            }
            if (resultRecord->flags & 2) {
                if (header->flags & 1) {
                    u32 size = image_bytes(0, width, height);
                    if (size & 1) {
                        u8 deltaValue = *deltaAlpha++;
                        u8 previousValue = *previousAlpha++;
                        size -= 1;
                        *outputAlpha++ = subtract_nibbles(previousValue, deltaValue, ~0U);
                    }
                    if (size & 2) {
                        u32 highMask = ~0x0Fu;
                        {
                            u8 deltaValue = *deltaAlpha++;
                            u8 previousValue = *previousAlpha++;
                            size -= 2;
                            *outputAlpha++ = subtract_prefix_nibbles(previousValue, deltaValue);
                        }
                        {
                            u8 deltaValue = *deltaAlpha++;
                            u8 previousValue = *previousAlpha++;
                            *outputAlpha++ = subtract_nibbles(previousValue, deltaValue, highMask);
                        }
                    }
                    while (size) {
                        u32 highMask = ~0x0Fu;
                        {
                            u8 deltaValue = *deltaAlpha++;
                            u8 previousValue = *previousAlpha++;
                            size -= 4;
                            *outputAlpha++ = subtract_nibbles(previousValue, deltaValue, highMask);
                        }
                        {
                            u8 previousValue = *previousAlpha;
                            u8 deltaValue = *deltaAlpha++;
                            previousAlpha++;
                            *outputAlpha++ = subtract_nibbles(previousValue, deltaValue, highMask);
                        }
                        {
                            u8 previousValue = *previousAlpha;
                            u8 deltaValue = *deltaAlpha++;
                            previousAlpha++;
                            *outputAlpha++ = subtract_nibbles(previousValue, deltaValue, highMask);
                        }
                        {
                            u8 previousValue = *previousAlpha;
                            u8 deltaValue = *deltaAlpha++;
                            previousAlpha++;
                            *outputAlpha++ = subtract_nibbles(previousValue, deltaValue, highMask);
                        }
                    }
                } else {
                    u32 size = image_bytes(1, width, height);
                    if (size & 1) {
                        u8 deltaValue = *deltaAlpha++;
                        u8 previousValue = *previousAlpha++;
                        size -= 1;
                        *outputAlpha++ = previousValue - deltaValue;
                    }
                    if (size & 2) {
                        {
                            u8 deltaValue = *deltaAlpha++;
                            u8 previousValue = *previousAlpha++;
                            size -= 2;
                            *outputAlpha++ = previousValue - deltaValue;
                        }
                        {
                            u8 previousValue = *previousAlpha;
                            u8 deltaValue = *deltaAlpha++;
                            previousAlpha++;
                            *outputAlpha++ = previousValue - deltaValue;
                        }
                    }
                    while (size) {
                        {
                            {
                                u8 deltaValue = *deltaAlpha++;
                                u8 previousValue = *previousAlpha++;
                                size -= 4;
                                *outputAlpha++ = previousValue - deltaValue;
                            }
                            {
                                u8 previousValue = *previousAlpha;
                                u8 deltaValue = *deltaAlpha++;
                                previousAlpha++;
                                *outputAlpha++ = previousValue - deltaValue;
                            }
                        }
                        {
                            u8 previousValue = *previousAlpha;
                            u8 deltaValue = *deltaAlpha++;
                            previousAlpha++;
                            *outputAlpha++ = previousValue - deltaValue;
                        }
                        {
                            u8 previousValue = *previousAlpha;
                            u8 deltaValue = *deltaAlpha++;
                            previousAlpha++;
                            *outputAlpha++ = previousValue - deltaValue;
                        }
                    }
                }
            }
            if (resultRecord->flags & 4) {
                void *palette = func_001D059C((u8 *)header, index);
                void *outputPalette = func_001D059C((u8 *)result, 0);
                memcpy(palette, outputPalette, 512);
            }
        } else if (!(header->flags & 6)) {
            u16 *deltaData = (u16 *)primary_data(header, index);
            u8 *deltaAlpha = func_001D04F0((u8 *)header, index);
            u16 *previousData = (u16 *)primary_data(previous, 0);
            u8 *previousAlpha = func_001D04F0((u8 *)previous, 0);
            u16 *outputData = (u16 *)primary_data(result, 0);
            u8 *outputAlpha = func_001D04F0((u8 *)result, 0);
            if (resultRecord->flags & 1) {
                if (resultRecord->flags & 8) {
                    memcpy(deltaData, outputData, image_bytes(2, width, height));
                } else {
                    s32 count = (image_bytes(2, width, height)) >> 1;
                    while (count--) {
                        *outputData++ = *previousData++ - *deltaData++;
                    }
                }
            }
            if (resultRecord->flags & 2) {
                if (header->flags & 1) {
                    s32 count = image_bytes(0, width, height);
                    while (count--) {
                        u8 previousValue = *previousAlpha++;
                        u8 deltaValue = *deltaAlpha++;
                        *outputAlpha++ = subtract_nibbles(previousValue, deltaValue, ~0x0F);
                    }
                } else {
                    s32 count = image_bytes(1, width, height);
                    while (count--) {
                        *outputAlpha++ = *previousAlpha++ - *deltaAlpha++;
                    }
                }
            }
        }
        resource_free(previous);
        return result;
    }
}
