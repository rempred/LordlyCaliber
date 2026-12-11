#include "common/types.h"

typedef void (*ProbeCallback)(void *);
extern u8 D_800A8254[], D_800A8258[], D_800A8260[], D_800A8264[];
void *resource_alloc(u32 bytes);
void *resource_free(void *record);
void bzero(void *destination, int length);
void func_00005D9C(s32 id, void *record);
void boot_resource_probe_large_record_copy_flag(const void *source);

void boot_resource_probe_dual_callback_materialize(void)
{
    u8 *record = resource_alloc(0x4AE8);
    s32 index;
    s32 offset;
    ProbeCallback callback;

    bzero(record, 0x4AE8);
    for (index = 0, offset = 0; index < 13; index++, offset += 0x1C) {
        callback = *(ProbeCallback *)(D_800A8254 + offset);
        if (callback != 0) {
            callback(record + (*(s32 *)(D_800A8258 + offset) + 0xC));
        }
    }
    for (index = 0, offset = 0; index < 13; index++, offset += 0x1C) {
        callback = *(ProbeCallback *)(D_800A8260 + offset);
        if (callback != 0) {
            callback(record + (*(s32 *)(D_800A8264 + offset) + 0x1850));
        }
    }
    func_00005D9C(15, record);
    boot_resource_probe_large_record_copy_flag(record);
    resource_free(record);
}
