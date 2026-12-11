#include "common/mus_config.h"
#include "common/task_framebuffer.h"

extern u8 D_800A9890, D_800A9898[];
extern unsigned long long D_8009ECB0[], rspbootTextEnd[];
extern MessageQueue D_800C49E8;
extern NUScTask D_800C4B50;
void func_0001243c(int value);

void func_000111c0(MusConfig *config)
{
    u8 *start;
    u8 *end;
    start = (u8 *)D_8009ECB0;
    D_800A9890 = 1;
    D_800C4B50.msgQ = &D_800C49E8;
    D_800C4B50.list.type = 2;
    end = (u8 *)rspbootTextEnd;
    D_800C4B50.list.ucode_boot_size = (u32)end - (u32)start;
    D_800C4B50.msg = 0;
    D_800C4B50.list.ucode_boot = (u64 *)start;
    D_800C4B50.list.ucode_data_size = 0x800;
    D_800C4B50.list.dram_stack = 0;
    D_800C4B50.list.dram_stack_size = 0;
    D_800C4B50.list.output_buff = 0;
    D_800C4B50.list.output_buff_size = 0;
    D_800C4B50.list.yield_data_ptr = 0;
    D_800C4B50.list.yield_data_size = 0;
    func_0001243c((s32)D_800A9898);
    func_0001163c(config);
}
