#include "game/descriptor_10_resource_header.h"
#include "game/boot_archive_record.h"

extern ResourceArchiveTemplate D_80243C78;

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
static __inline__ s32 measure_record(u8 type, ImageRecord *item) {
    s32 payload;
    if (type & 1) {
        payload = (int)func_00201E38(2, item->header.width) * item->header.height;
    } else if ((type & 3) == 3) {
        payload = (int)func_00201E38(3, item->header.width) * item->header.height;
    } else {
        payload = (int)(func_00201E38(2, item->header.width) +
                      func_00201E38(1, item->header.width)) * item->header.height;
    }
    return payload;
}

void *func_002B0884(void *input)
{
    Descriptor10ResourceHeader *header = input;
    ImageRecord *record, **link;
    int payload = 0, bytes;
    unsigned int index;
    void *copy;

    if (*(u16 *)header == 0x4235) {
        record = (ImageRecord *)(header + 1);
        if (header->field_02 & 4) {
            ResourceArchiveInput archive = D_80243C78.input;
            ResourceArchiveRequest request = D_80243C78.request;
            archive.buffer = (u8 *)(record + 1);
            archive.size = record->field08;
            boot_resource_archive_load_many(&archive, &request, 1);
            copy = request.buffer;
        } else {
            payload = measure_record(header->field_02, record);
            bytes = payload + 24;
            copy = resource_alloc(bytes);
            memcpy_aligned(copy, header, bytes);
        }
        link = &((ImageRecord *)((u8 *)copy + 8))->next;
        *link = 0;
        for (index = 1; index < header->flags; index++) {
            if (header->field_02 & 4) {
                ResourceArchiveInput archive = D_80243C78.input;
                ResourceArchiveRequest request = D_80243C78.request;
                record = (ImageRecord *)((u8 *)record + (record->field08 + 16));
                archive.buffer = (u8 *)(record + 1);
                archive.size = record->field08;
                boot_resource_archive_load_many(&archive, &request, 1);
                *link = (ImageRecord *)request.buffer;
            } else {
                record = (ImageRecord *)((u8 *)record + (payload + 16));
                payload = measure_record(header->field_02, record);
                bytes = payload + 16;
                *link = resource_alloc(bytes);
                memcpy_aligned(*link, record, bytes);
            }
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
