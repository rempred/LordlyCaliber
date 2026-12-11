#include "game/mus_task_message.h"

typedef struct { u32 w0, w1; } Acmd;
typedef struct { s16 *ptr; u32 len; } AudioBuffer;
extern MusTaskCallbacks *D_800A9B8C;
extern AudioBuffer *D_800A9B90, *D_800B1A64;
extern Acmd *D_800B1A68;
extern u64 D_8009E050[], D_800ABDA0[];
u32 ai_get_status(void);
u32 ai_get_len(void);
int ai_set_next_buffer(void *buffer, unsigned int bytes);
void func_00015734(void);
s32 func_00016074(u32 samples);
Acmd *func_00018c40(Acmd *commands, s32 *count, s16 *samples, s32 length);
u32 osVirtualToPhysical(void *address);

void func_00015d08(void *arg)
{
    MusTask task;
    int command_count;
    u32 index = 0;
    task.data = (u64 *)D_800B1A68;
    task.ucode = D_8009E050;
    task.ucode_data = D_800ABDA0;
    D_800A9B8C->initialize();
    for (;;) {
        u32 status, length;
        Acmd *end;
        AudioBuffer *output;
        D_800A9B8C->wait();
        status = ai_get_status();
        length = ai_get_len() >> 2;
        if (status & 0x80000000) {
            continue;
        }
        func_00015734();
        /* The previous buffer is null until the first command list has been submitted. */
        if (D_800A9B90 && command_count) {
            ai_set_next_buffer(D_800A9B90->ptr, D_800A9B90->len * 4);
        }
        output = &D_800B1A64[index];
        output->len = func_00016074(length);
        end = func_00018c40(D_800B1A68, &command_count, (s16 *)osVirtualToPhysical(output->ptr), output->len);
        if (command_count) {
            task.size = (end - D_800B1A68) * sizeof(Acmd);
            D_800A9B8C->send(&task);
            D_800A9B90 = output;
        }
        index = (index + 1) % 3;
    }
}
