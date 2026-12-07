#include "common/os_message_queue.h"

typedef signed char s8;
typedef unsigned char u8;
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
typedef struct {
    u8 unk00[0x7E];
    u8 step;
} Seq20F;
extern Seq20F *D_801D06E0;
extern NUScTask D_800E7D90[];
extern OSMesgQueue D_800E9BA8;
extern OSMesgQueue D_800E8B4C;
extern u64 D_8009ECB0[];
extern u64 D_8009ED80[];
/* The boot image ends where the task microcode begins. */
extern u64 D_8009ED80_boot_end[], D_8009F540[], D_800AC050[], D_800AC140[];
extern volatile u32 D_800E79A4;
extern u8 D_801CFCE8[];
unsigned int cpu_set_int_mask(unsigned int mask);
void os_writeback_dcache_all(void);

void func_00210970(s8 mode, void *data, signed short width, signed short height)
{
    int blocks = (width / 16) * (height / 16);
    NUScTask *task = (NUScTask *)D_801D06E0;
    unsigned int mask;
    task->state = 1;
    task->next = D_800E7D90;
    task->msgQ = &D_800E9BA8;
    task->msg = D_801CFCE8;
    task->flags = 2;
    task->list.t.type = 4;
    task->list.t.flags = 0;
    task->list.t.ucode_boot = D_8009ECB0;
    task->list.t.ucode_boot_size = (u32)D_8009ED80_boot_end - (u32)D_8009ECB0;
    task->list.t.ucode = D_8009ED80;
    task->list.t.ucode_size = (u32)D_8009F540 - (u32)D_8009ED80;
    task->list.t.ucode_data = D_800AC050;
    task->list.t.ucode_data_size = (u32)D_800AC140 - (u32)D_800AC050;
    task->list.t.dram_stack = 0;
    task->list.t.dram_stack_size = 0;
    task->list.t.output_buff = 0;
    task->list.t.output_buff_size = 0;
    task->list.t.data_ptr = data;
    task->list.t.data_size = blocks;
    task->list.t.yield_data_ptr = 0;
    task->list.t.yield_data_size = mode;
    task->framebuffer = *(void **)((u8 *)task + 0x64);
    mask = cpu_set_int_mask(1);
    D_800E79A4++;
    cpu_set_int_mask(mask);
    os_writeback_dcache_all();
    D_801D06E0->step++;
    osSendMesg(&D_800E8B4C, D_801D06E0, 1);
}
