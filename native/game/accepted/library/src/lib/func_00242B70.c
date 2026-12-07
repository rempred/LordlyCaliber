#include "common/os_message_queue.h"
void osWritebackDCacheAll(void);
unsigned int osSetIntMask(unsigned int);
typedef signed char s8;
typedef unsigned char u8;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef void *OSMesg;
typedef MessageQueue OSMesgQueue;
typedef struct {
    u32 type;
    u32 flags;
    u64 *ucode_boot;
    u32 ucode_boot_size;
    u64 *ucode;
    u32 ucode_size;
    u64 *ucode_data;
    u32 ucode_data_size;
    u64 *dram_stack;
    u32 dram_stack_size;
    u64 *output_buff;
    u64 *output_buff_size;
    u64 *data_ptr;
    u32 data_size;
    u64 *yield_data_ptr;
    u32 yield_data_size;
} OSTask_t;
typedef union {
    OSTask_t t;
    long long force_structure_alignment;
} OSTask;
typedef struct NUScTask_s {
    struct NUScTask_s *next;
    u32 state;
    u32 flags;
    void *framebuffer;
    OSTask list;
    OSMesgQueue *msgQ;
    OSMesg msg;
} NUScTask;
extern u64 D_8009ECB0[];
extern NUScTask D_800E7D90[];
extern OSMesgQueue D_800E9BA8;
extern u8 D_801F0468[];
extern u64 D_8009ED80[];
extern volatile u32 D_800E79A4;
extern OSMesgQueue D_800E8B4C;
typedef struct {
    u8 unk00[0x7E];
    u8 step;
} Seq20F;
extern Seq20F *D_801F0550;
extern u64 rspbootTextEnd[];
extern u64 D_8009F540[], D_800AC050[], D_800AC140[];

void func_00242B70(s8 mode, void *data_ptr, signed short width, signed short height)
{
    s32 blocks = (width / 16) * (height / 16);
    NUScTask *task = (NUScTask *)D_801F0550;
    u32 mask;
    task->framebuffer = *(void **)((u8 *)task + 0x64);
    task->state = 1;
    task->next = D_800E7D90;
    task->msgQ = &D_800E9BA8;
    task->msg = D_801F0468;
    task->flags = 2;
    task->list.t.type = 4;
    task->list.t.flags = 0;
    task->list.t.ucode_boot = D_8009ECB0;
    task->list.t.ucode_boot_size = (u32)rspbootTextEnd - (u32)D_8009ECB0;
    task->list.t.ucode = D_8009ED80;
    task->list.t.ucode_size = (s32)D_8009F540 - (s32)D_8009ED80;
    task->list.t.ucode_data = D_800AC050;
    task->list.t.ucode_data_size = (s32)D_800AC140 - (s32)D_800AC050;
    task->list.t.dram_stack = 0;
    task->list.t.dram_stack_size = 0;
    task->list.t.output_buff = 0;
    task->list.t.output_buff_size = 0;
    task->list.t.data_ptr = data_ptr;
    task->list.t.data_size = blocks;
    task->list.t.yield_data_ptr = 0;
    task->list.t.yield_data_size = mode;
    mask = osSetIntMask(1);
    D_800E79A4++;
    osSetIntMask(mask);
    osWritebackDCacheAll();
    D_801F0550->step++;
    func_00023C10(&D_800E8B4C, D_801F0550, 1);
}
