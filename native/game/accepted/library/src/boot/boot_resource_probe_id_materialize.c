#include "common/bcopy.h"
#include "game/resource_probe_bits.h"
#include "game/boot_resource_dma.h"

typedef void (*ProbeCallback)(void *);
extern u8 D_800A8240[], D_800A824C[], D_800A8258[];
extern u8 *D_800A83B8;
extern u8 D_800A83BC;
void *resource_alloc(u32 bytes);
void *resource_free(void *record);
void bzero(void *destination, int length);
void func_00042c90(Bits42 *bits);
void func_00005D9C(s32 id, void *record);
void boot_resource_probe_small_record_copy_flag(const void *source);
void boot_resource_probe_indexed_record_copy_flag(s32 id, const void *source);

static inline void copy_header(void *record, u32 bytes)
{
    s32 offset;
    if (D_800A83B8 == 0) {
        D_800A83B8 = resource_alloc(0x8000);
        for (offset = 0; offset < 0x8000; offset += 0x100) {
            func_0001A4F0(offset, D_800A83B8 + offset, 0x100, 0);
        }
    }
    bcopy(record, D_800A83B8 + 0x30B0, bytes);
    D_800A83BC = 1;
}

void boot_resource_probe_id_materialize(s32 id)
{
    u32 header[3];
    s32 index, offset;
    u8 *record;
    ProbeCallback callback;

    if (id == 14) {
        ProbeBitsRecord *small = resource_alloc(sizeof(*small));
        bzero(small, sizeof(*small));
        func_00042c90(&small->bits);
        func_00005D9C(14, small);
        boot_resource_probe_small_record_copy_flag(small);
        resource_free(small);
    } else if (id == 15) {
        bzero(header, sizeof(header));
        bcopy(D_800A8240, header + 1, 8);
        copy_header(header, sizeof(header));
    } else {
        record = resource_alloc(0x1850);
        bzero(record, 0x1850);
        for (index = 0, offset = 0; index < 13; index++, offset += 0x1C) {
            callback = *(ProbeCallback *)(D_800A824C + offset);
            if (callback != 0) {
                callback(record + (*(s32 *)(D_800A8258 + offset) + 0xC));
            }
        }
        func_00005D9C(id, record);
        boot_resource_probe_indexed_record_copy_flag(id, record);
        resource_free(record);
    }
}
