#include "common/task_framebuffer.h"

typedef struct {
    u8 unk00[0x7E];
    u8 step;
} Seq1ED;
extern Seq1ED *D_801BA6D0;
extern NUScTask D_800E7D90[];
extern OSMesgQueue D_800E9BA8;
extern OSMesgQueue D_800E8B4C;
extern u64 D_8009ECB0[];
extern u64 D_8009ED80[];
/* The boot image ends where the task microcode begins. */
extern u64 rspbootTextEnd[], D_8009F540[], D_800AC050[], D_800AC140[];
extern volatile u32 D_800E79A4;
extern u8 D_801B9998[];
unsigned int cpu_set_int_mask(unsigned int mask);
void os_writeback_dcache_all(void);

void func_001ED1D0(s8 mode, void *data, signed short width, signed short height)
{
    int blocks = (width / 16) * (height / 16);
    NUScTask *task = (NUScTask *)D_801BA6D0;
    unsigned int mask;
    task->state = 1;
    task->next = D_800E7D90;
    task->msgQ = &D_800E9BA8;
    task->msg = D_801B9998;
    task->flags = 2;
    task->list.type = 4;
    task->list.flags = 0;
    task->list.ucode_boot = D_8009ECB0;
    task->list.ucode_boot_size = (u32)rspbootTextEnd - (u32)D_8009ECB0;
    task->list.ucode = D_8009ED80;
    task->list.ucode_size = (u32)D_8009F540 - (u32)D_8009ED80;
    task->list.ucode_data = D_800AC050;
    task->list.ucode_data_size = (u32)D_800AC140 - (u32)D_800AC050;
    task->list.dram_stack = 0;
    task->list.dram_stack_size = 0;
    task->list.output_buff = 0;
    task->list.output_buff_size = 0;
    task->list.data_ptr = data;
    task->list.data_size = blocks;
    task->list.yield_data_ptr = 0;
    task->list.yield_data_size = mode;
    task->framebuffer = *(void **)((u8 *)task + 0x64);
    mask = cpu_set_int_mask(1);
    D_800E79A4++;
    cpu_set_int_mask(mask);
    os_writeback_dcache_all();
    D_801BA6D0->step++;
    osSendMesg(&D_800E8B4C, D_801BA6D0, 1);
}
