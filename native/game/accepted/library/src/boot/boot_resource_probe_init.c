#include "common/types.h"
#include "common/syncprintf.h"

extern u8 *D_800A83B8;
extern u8 D_800A83BC;
extern u8 D_800AEFD0[];
extern const char D_800ADE78[], D_800ADEA4[], D_800ADEC8[], D_800ADEE8[];
s32 boot_resource_probe_global_buffer_signature_check(void);
void boot_resource_probe_id_materialize(s32 id);
s32 func_00005760(s32 id);
void boot_resource_probe_global_cleanup(u32 key);

u8 *boot_resource_probe_init(void)
{
    s32 count = 0;
    s32 id;
    u8 empty = 0xFF;
    u8 *slots = D_800AEFD0;

    D_800A83B8 = 0;
    D_800A83BC = 0;
    id = 2;
    do {
        slots[id] = empty;
    } while (--id >= 0);
    if (boot_resource_probe_global_buffer_signature_check()) {
        func_00023940(D_800ADE78);
        for (id = 0; id < 2; id++) {
            boot_resource_probe_id_materialize(id);
        }
        boot_resource_probe_id_materialize(15);
        boot_resource_probe_id_materialize(14);
    } else {
        for (id = 0; id < 2; id++) {
            if (func_00005760(id) == 0) {
                D_800AEFD0[count++] = id;
                func_00023940(D_800ADEA4, id);
            }
        }
        if (func_00005760(15) == 0) {
            D_800AEFD0[count++] = 15;
            func_00023940(D_800ADEC8);
        }
        if (func_00005760(14) == 0) {
            D_800AEFD0[count++] = 14;
            func_00023940(D_800ADEE8);
        }
    }
    boot_resource_probe_global_cleanup(0x37081383);
    return count ? D_800AEFD0 : 0;
}
