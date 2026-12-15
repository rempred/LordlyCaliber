#include "common/task_framebuffer.h"
#include "game/nu_si_message.h"

typedef struct {
    u64 *ucode;
    u64 *ucode_data;
} NUUcode;

extern volatile u32 D_800E79A4;

OSMesg D_800BBE40[8];

extern OSMesgQueue D_800E9BA8;
extern NUScTaskCallback D_800A9E84;
extern NUScTaskCallback D_800A9E88;
extern NUScTaskCallback D_800A9E8C;
extern u32 D_800C4BD8;
extern NUScTask D_800E7D90[10];

static NUScTask *D_800B9C80;
static NUScMsg D_800B9C84;
static NUScMsg D_800B9C86;
static Thread D_800B9C88;

extern u64 D_8009ECB0[];
extern u64 D_8009ED80[];
extern u64 D_800E8710[];
extern u64 D_800C7970[];
extern u64 D_800C6D70[];
extern NUUcode *D_800C4CE0;
extern void *D_800E8210;
extern void **D_800E8290;
extern u32 D_800C4BC4;
extern u32 D_800A9E80;
extern u32 D_800A9E70;
extern u16 D_800A9E90;
extern OSMesgQueue D_800E8B4C;
extern void (*D_800AA090)(u32);

u32 cpu_set_int_mask(u32 mask);
void func_00019fe4(u8 active);
void func_00019fc0(void);
void osWritebackDCacheAll(void);
void func_00019e10(void);

void func_00019940(void *unused)
{
    OSMesg taskMessage;
    NUScTask *gfxTask;
    s16 *message_type;
    u32 mask;
    func_00023970(&D_800E9BA8, D_800BBE40, 8);
    /* A structured loop makes KMC hoist the message constants into saved registers. */
receive_task:
    osRecvMesg(&D_800E9BA8, &taskMessage, 1);
    gfxTask = taskMessage;
    message_type = (s16 *)gfxTask->msg;
    switch (*message_type) {
        case 4:
            if (D_800A9E84 != 0) {
                D_800A9E84(gfxTask);
            }
            if (D_800C4BD8 & 0x80) {
                func_00019fe4(0);
                D_800C4BD8 = 1;
            }
            break;
        case 8:
            if (D_800A9E88 != 0) {
                D_800A9E88(gfxTask);
            }
            break;
        case 0x10:
            if (D_800A9E8C != 0) {
                D_800A9E8C(gfxTask);
            }
            break;
        default:
            goto receive_task;
    }
    mask = cpu_set_int_mask(1);
    D_800E79A4--;
    cpu_set_int_mask(mask);
    goto receive_task;
}

void func_00019a60(void)
{
    u32 index;
    D_800B9C84 = 8;
    D_800B9C86 = 4;
    D_800E79A4 = 0;
    func_00019fc0();
    func_00024C60(&D_800B9C88, 5, func_00019940, 0, D_800BBE40, 60);
    func_00024e20(&D_800B9C88);
    for (index = 0; index < 10; index++) {
        D_800E7D90[index].next = &D_800E7D90[index + 1];
        D_800E7D90[index].msgQ = &D_800E9BA8;
        D_800E7D90[index].list.type = 1;
        D_800E7D90[index].list.flags = 0;
        D_800E7D90[index].list.ucode_boot = D_8009ECB0;
        D_800E7D90[index].list.ucode_boot_size = (s32)D_8009ED80 - (s32)D_8009ECB0;
        D_800E7D90[index].list.ucode_size = 0x1000;
        D_800E7D90[index].list.ucode_data_size = 0x800;
        D_800E7D90[index].list.dram_stack = D_800E8710;
        D_800E7D90[index].list.dram_stack_size = 0x400;
        D_800E7D90[index].list.output_buff = D_800C7970;
        D_800E7D90[index].list.yield_data_ptr = D_800C6D70;
        D_800E7D90[index].list.yield_data_size = 0xC00;
        D_800E7D90[index].msgQ = &D_800E9BA8;
    }
    D_800E7D90[9].next = &D_800E7D90[0];
    D_800B9C80 = &D_800E7D90[0];
}

void func_00019c04(void *gfx_list, u32 gfx_list_size, u32 ucode, u32 flag)
{
    u32 mask;
    D_800B9C80->list.data_ptr = gfx_list;
    D_800B9C80->list.data_size = gfx_list_size;
    D_800B9C80->list.flags = flag >> 16;
    D_800B9C80->list.ucode = D_800C4CE0[ucode].ucode;
    D_800B9C80->list.ucode_data = D_800C4CE0[ucode].ucode_data;
    D_800B9C80->flags = flag & 0xFFFF;
    D_800B9C80->framebuffer = D_800E8210;
    D_800B9C80->list.output_buff_size = (u64 *)(D_800A9E70 + (u32)D_800C7970);
    if (D_800A9E90 & 4) {
        D_800A9E90 ^= 4;
        D_800B9C80->list.flags |= 2;
    }
    D_800A9E90 = flag;
    if (flag & 1) {
        D_800B9C80->msg = &D_800B9C86;
        D_800C4BC4 = (D_800C4BC4 + 1) % D_800A9E80;
        D_800E8210 = D_800E8290[D_800C4BC4];
    } else {
        D_800B9C80->msg = &D_800B9C84;
    }
    mask = cpu_set_int_mask(1);
    D_800E79A4++;
    cpu_set_int_mask(mask);
    osWritebackDCacheAll();
    osSendMesg(&D_800E8B4C, D_800B9C80, 1);
    D_800B9C80 = D_800B9C80->next;
}

void func_00019d90(void *func)
{
    u32 mask;
    func_00019e10();
    mask = cpu_set_int_mask(1);
    D_800AA090 = (void (*)(u32))func;
    cpu_set_int_mask(mask);
}
