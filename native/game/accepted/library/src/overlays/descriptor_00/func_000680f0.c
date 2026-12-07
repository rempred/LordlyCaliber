#include "game/ovl00_image.h"
#include "common/task_framebuffer.h"

extern u8 *D_8019A660;
extern NUScTask D_800E7D90[];
extern OSMesgQueue D_800E9BA8, D_800E8B4C;
extern u8 D_8019A388[];
extern volatile u32 D_800E79A4;
extern u64 D_8009ECB0[], rspbootTextEnd[], D_8009ED80[], D_8009F540[];
extern u64 D_800AC050[], D_800AC140[];

void osWritebackDCacheAll(void);
u32 osSetIntMask(u32 mask);

void func_000680f0(s8 mode, s32 data, s16 width, s16 height)
{
    NUScTask *task;
    s32 tile_count = (width / 16) * (height / 16);
    u32 mask;

    for (;;) {
        if (D_800E79A4 != 0) {
            continue;
        }
        task = (NUScTask *)D_8019A660;
        task->framebuffer = *(void **)(D_8019A660 + 0x64);
        task->state = 1;
        task->next = D_800E7D90;
        task->msgQ = &D_800E9BA8;
        task->msg = D_8019A388;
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
        task->list.data_ptr = (u64 *)data;
        task->list.data_size = tile_count;
        task->list.yield_data_ptr = 0;
        task->list.yield_data_size = mode;
        osWritebackDCacheAll();
        mask = osSetIntMask(1);
        D_800E79A4++;
        osSetIntMask(mask);
        D_8019A660[0x7E]++;
        osSendMesg(&D_800E8B4C, D_8019A660, 1);
        break;
    }
}
