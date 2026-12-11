#include "common/bcopy.h"
#include "game/boot_resource_dma.h"

extern u8 *D_800A83B8;
extern u8 D_800A8240[];
void *resource_alloc(u32 bytes);
s32 func_00023350(const void *first, const void *second, u32 bytes);

static inline void read_probe(s32 offset, void *signature, u32 bytes)
{
    s32 position;
    if (D_800A83B8 == 0) {
        D_800A83B8 = resource_alloc(0x8000);
        for (position = 0; position < 0x8000; position += 0x100) {
            func_0001A4F0(position, D_800A83B8 + position, 0x100, 0);
        }
    }
    bcopy(D_800A83B8 + offset, signature, bytes);
}

s32 boot_resource_probe_global_buffer_signature_check(void)
{
    u32 signature[2];
    s32 limit = 2;
    s32 index = 0;
    u32 *sample = signature;
    s32 offset = 0x14;

    do {
        read_probe(offset, sample, sizeof(signature));
        if (func_00023350(D_800A8240, signature, sizeof(signature)) == 0) {
            return 0;
        }
        offset += 0x1850;
        index++;
    } while (index < limit);
    read_probe(0x30B4, signature, sizeof(signature));
    if (func_00023350(D_800A8240, signature, sizeof(signature)) == 0) {
        return 0;
    }
    read_probe(4, signature, sizeof(signature));
    return func_00023350(D_800A8240, signature, sizeof(signature)) != 0;
}
