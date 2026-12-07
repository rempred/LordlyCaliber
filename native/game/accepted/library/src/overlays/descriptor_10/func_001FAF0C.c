#include "game/descriptor_10_resource_header.h"

typedef struct ImageRecord {
    Descriptor10ResourceHeader header;
    u32 field08;
    struct ImageRecord *next;
} ImageRecord;

u32 func_00201E38(int format, u32 width);
void *resource_alloc(u32 bytes);
void *resource_free(void *data);
void memcpy_aligned(void *destination, void *source, int length);

/* Keep the width loads in each format branch for the retail call schedule. */
#define MEASURE_RECORD(out, type, item) { \
    if ((type) == 1) { \
        (out) = (int)func_00201E38(2, (item)->header.width) * (item)->header.height; \
    } else if ((type) == 3) { \
        (out) = (int)func_00201E38(3, (item)->header.width) * (item)->header.height; \
    } else { \
        (out) = (int)(func_00201E38(2, (item)->header.width) + \
                      func_00201E38(1, (item)->header.width)) * (item)->header.height; \
    } \
}

void *func_001FAF0C(void *input)
{
    Descriptor10ResourceHeader *header = input;
    ImageRecord *record, **link;
    int payload, bytes;
    unsigned int index;
    void *copy;

    if (*(u16 *)header == 0x4235) {
        record = (ImageRecord *)(header + 1);
        MEASURE_RECORD(payload, header->field_02, record);
        bytes = payload + 24;
        copy = resource_alloc(bytes);
        memcpy_aligned(copy, header, bytes);
        link = &((ImageRecord *)((u8 *)copy + 8))->next;
        *link = 0;
        for (index = 1; index < header->flags; index++) {
            record = (ImageRecord *)((u8 *)record + (payload + 16));
            MEASURE_RECORD(payload, header->field_02, record);
            bytes = payload + 16;
            *link = resource_alloc(bytes);
            memcpy_aligned(*link, record, bytes);
            link = &(*link)->next;
            *link = 0;
        }
        resource_free(header);
        return copy;
    }
    {
        Descriptor10ResourceHeader *image = input;
        void *single;
        payload = 8 + (int)func_00201E38(image->flags, image->width) * image->height;
        single = resource_alloc(payload);
        memcpy_aligned(single, input, payload);
        resource_free(input);
        return single;
    }
}
