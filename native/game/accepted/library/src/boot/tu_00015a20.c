#include "common/os_message_queue.h"
#include "common/task_framebuffer.h"
#include "game/mus_task_message.h"

typedef struct Client {
    struct Client *next;
    MessageQueue *queue;
} OSScClient;

typedef struct {
    OSScClient client;
    OSMesgQueue msgQ;
    OSMesg msgbuf[4];
    OSMesgQueue taskQ;
    OSMesg taskbuf[4];
} MusSchedData;

typedef struct Scheduler Scheduler;

typedef struct {
    s16 type;
    s8 misc[30];
} OSScMsg;

typedef struct OSScTask_s {
    struct OSScTask_s *next;
    u32 state;
    u32 flags;
    void *framebuffer;
    OSTask list;
    OSMesgQueue *msgQ;
    OSMesg msg;
    u64 startTime;
    u64 totalTime;
} OSScTask;

static Scheduler *D_800B18A0;
static MusSchedData *D_800B18A4;

extern u64 D_8009ECB0[];
extern u64 D_8009ED80[];

void *func_00015edc(s32 size);
void func_000241f8(Scheduler *sc, OSScClient *c, MessageQueue *queue);
MessageQueue *func_000242e0(Scheduler *scheduler);

void func_00015a20(void *scheduler)
{
    *(void **)0x800B18A0 = scheduler;
}

void func_00015a2c(void)
{
    D_800B18A4 = func_00015edc(sizeof(MusSchedData));
    osCreateMesgQueue(&D_800B18A4->msgQ, D_800B18A4->msgbuf, 4);
    osCreateMesgQueue(&D_800B18A4->taskQ, D_800B18A4->taskbuf, 4);
    func_000241f8(D_800B18A0, &D_800B18A4->client, &D_800B18A4->msgQ);
}

void func_00015a90(void)
{
    OSMesg msg;

    do {
        func_00023AE0(&D_800B18A4->msgQ, &msg, 1);
        func_00023AE0(&D_800B18A4->msgQ, 0, 0);
    } while (((OSScMsg *)msg)->type != 1);
}

void func_00015af0(MusTask *task)
{
    OSScTask scheduler_task;
    OSScMsg msg;

    scheduler_task.next = 0;
    scheduler_task.msgQ = &D_800B18A4->taskQ;
    scheduler_task.msg = &msg;
    scheduler_task.flags = 2;
    scheduler_task.list.data_ptr = task->data;
    scheduler_task.list.data_size = task->size;
    scheduler_task.list.type = 2;
    scheduler_task.list.ucode_boot = D_8009ECB0;
    scheduler_task.list.ucode_boot_size = (u8 *)D_8009ED80 - (u8 *)D_8009ECB0;
    scheduler_task.list.flags = 0;
    scheduler_task.list.ucode = task->ucode;
    scheduler_task.list.ucode_data = task->ucode_data;
    scheduler_task.list.ucode_size = 0x1000;
    scheduler_task.list.ucode_data_size = 0x800;
    scheduler_task.list.dram_stack = 0;
    scheduler_task.list.dram_stack_size = 0;
    scheduler_task.list.output_buff = 0;
    scheduler_task.list.output_buff_size = 0;
    scheduler_task.list.yield_data_ptr = 0;
    scheduler_task.list.yield_data_size = 0;
    func_00023C10(func_000242e0(D_800B18A0), &scheduler_task, 1);
    func_00023AE0(&D_800B18A4->taskQ, 0, 1);
}
