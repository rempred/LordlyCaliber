#include "common/types.h"

void func_0000539C(s32 id);
void boot_resource_probe_global_cleanup(u32 key);

void boot_resource_probe_finalize(s32 id)
{
    func_0000539C(id);
    boot_resource_probe_global_cleanup(0x37081383);
}
