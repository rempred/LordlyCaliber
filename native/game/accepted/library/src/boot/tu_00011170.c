#include "common/mus_config.h"
#include "common/os_message_queue.h"
#include "common/task_framebuffer.h"
#include "common/types.h"
#include "game/dispatch_ribbon.h"
#include "game/mus_task_message.h"
#include "game/nu_sc_client.h"

extern const double D_800AE400;
extern u8 D_800A9890;
extern u8 D_800A9898[];
extern u64 D_8009ECB0[];
extern u64 rspbootTextEnd[];

static void *D_800B17D0[4];
static void *D_800B17E0[1];

MessageQueue D_800C49E8;
NUScTask D_800C4B50;
MessageQueue D_800E79C8;

extern NUScClient D_800E7970;
extern void (*D_800A9894)(s16 command, s32 value);
extern u8 D_800A9891;
extern MessageQueue D_800E8B14;

float func_0002cb50(float value, float *integer);
void func_0001243c(int value);

s32 func_00011170(float value)
{
    float integer;
    s32 result = (s32)value;
    if (func_0002cb50(value, &integer) > D_800AE400) {
        result++;
    }
    return result;
}

void func_000111c0(MusConfig *config)
{
    u64 *boot_start = D_8009ECB0;
    u64 *boot_end;
    D_800A9890 = 1;
    D_800C4B50.msgQ = &D_800C49E8;
    D_800C4B50.list.type = 2;
    boot_end = rspbootTextEnd;
    D_800C4B50.list.ucode_boot_size = (u32)boot_end - (u32)boot_start;
    D_800C4B50.msg = 0;
    D_800C4B50.list.ucode_boot = boot_start;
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

void func_00011284(void)
{
    osCreateMesgQueue(&D_800E79C8, D_800B17D0, 4);
    osCreateMesgQueue(&D_800C49E8, D_800B17E0, 1);
    func_00019454(&D_800E7970, &D_800E79C8, 3);
}

void func_000112e8(void)
{
    void *message;
    for (;;) {
        s16 command;
        osRecvMesg(&D_800E79C8, &message, 1);
        command = *(s16 *)message;
        if (command == 1) {
            return;
        }
        if (command == 2) {
            if (D_800A9894 != 0) {
                D_800A9894(2, D_800A9891);
            }
            D_800A9891++;
        }
    }
}

void func_00011378(MusTask *parts)
{
    if (D_800A9890 == 1) {
        D_800C4B50.list.data_ptr = parts->data;
        D_800C4B50.list.data_size = parts->size;
        D_800C4B50.list.ucode = parts->ucode;
        D_800C4B50.list.ucode_data = parts->ucode_data;
        osSendMesg(&D_800E8B14, &D_800C4B50, 1);
        osRecvMesg(&D_800C49E8, 0, 1);
    }
    if (D_800A9894 && D_800A9891 != 0) {
        D_800A9894(1, D_800A9891);
        D_800A9891++;
    }
}
