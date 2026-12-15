#include "common/event_message.h"
#include "common/os_message_queue.h"
#include "common/types.h"
#include "game/framebuffer_list.h"
#include "game/nu_sc_client.h"

typedef unsigned long long u64;

typedef void *OSMesg;
typedef MessageQueue OSMesgQueue;
typedef Thread OSThread;
typedef s16 NUScMsg;

typedef struct SpTaskView {
    unsigned int type;
    unsigned int flags;
    void *field_08;
    unsigned int field_0C;
    void *field_10;
    unsigned int field_14;
    void *field_18;
    unsigned int field_1C;
    void *field_20;
    unsigned int field_24;
    void *outputBuffer;
    unsigned long long *outputSize;
    void *field_30;
    unsigned int field_34;
    void *field_38;
    unsigned int field_3C;
} SpTaskView;

typedef struct NUScTask_s {
    struct NUScTask_s *next;
    u32 state;
    u32 flags;
    void *framebuffer;
    SpTaskView list;
    OSMesgQueue *msgQ;
    OSMesg msg;
} NUScTask;

typedef struct {
    NUScMsg retraceMsg;
    NUScMsg prenmiMsg;
    OSMesgQueue audioRequestMQ;
    OSMesg audioRequestBuf[8];
    OSMesgQueue graphicsRequestMQ;
    OSMesg graphicsRequestBuf[8];
    OSMesgQueue retraceMQ;
    OSMesg retraceMsgBuf[8];
    OSMesgQueue rspMQ;
    OSMesg rspMsgBuf[8];
    OSMesgQueue rdpMQ;
    OSMesg rdpMsgBuf[8];
    OSMesgQueue waitMQ;
    OSMesg waitMsgBuf[8];
    OSThread schedulerThread;
    OSThread audioThread;
    OSThread graphicsThread;
    NUScClient *clientList;
    NUScTask *curGraphicsTask;
    NUScTask *curAudioTask;
    NUScTask *graphicsTaskSuspended;
    u32 retraceCount;
    u8 frameRate;
    u8 frameBufferNum;
} NUSched;

typedef float f32;

extern NUSched D_800E8B10;
extern u8 D_800C4800;
static u64 D_800B1A90[0x2000 / sizeof(u64)];
static u64 D_800B3A90[0x2000 / sizeof(u64)];
static u64 D_800B5A90[0x2000 / sizeof(u64)];
static OSThread D_800B7A90;
OSMesgQueue D_800B9C40;
extern OSMesg D_800B9C58[];
extern u8 osViModeTable[];
extern s32 osTvType;
extern u32 D_800C4BCC;
extern void (*D_800A9E60)(void);

void func_00025620(s32 pri);
void func_000259c0(void *mode);
void func_00025960(void *mq, void *msg, u32 retraceCount);
void func_00019fe4(u8 active);
s32 func_00028430(void);
void func_00025b80(f32 scale);
u32 cpu_set_int_mask(u32 mask);
void osWritebackDCacheAll(void);
u32 read_sp_status_reg(void);
void func_00024040(void);
u32 func_00024060(SpTaskView *task);
void func_00023e00(SpTaskView *task);
void func_0002400c(SpTaskView *task);
void *func_000255a0(void);
void *func_000255e0(void);

void func_00019308(void *unused);
static void func_000195a0(NUScMsg *msg);
void func_00019600(void *unused);
void func_00019758(void *unused);
void func_000197c0(void *unused);
static void func_0001989c(NUScTask *task);

void func_00019050(u8 videoMode, u8 numFields) {
    D_800E8B10.curGraphicsTask = 0;
    D_800E8B10.curAudioTask = 0;
    D_800E8B10.graphicsTaskSuspended = 0;
    D_800E8B10.clientList = 0;
    D_800E8B10.retraceMsg = 1;
    D_800E8B10.prenmiMsg = 2;
    D_800E8B10.retraceCount = numFields;
    D_800E8B10.frameBufferNum = 2;
    if (osTvType == 0) {
        D_800E8B10.frameRate = 50;
    } else {
        D_800E8B10.frameRate = 60;
    }
    D_800C4800 = 0;
    func_00023970(&D_800E8B10.retraceMQ, D_800E8B10.retraceMsgBuf, 8);
    func_00023970(&D_800E8B10.rspMQ, D_800E8B10.rspMsgBuf, 8);
    func_00023970(&D_800E8B10.rdpMQ, D_800E8B10.rdpMsgBuf, 8);
    func_00023970(&D_800E8B10.graphicsRequestMQ, D_800E8B10.graphicsRequestBuf, 8);
    func_00023970(&D_800E8B10.audioRequestMQ, D_800E8B10.audioRequestBuf, 8);
    func_00023970(&D_800E8B10.waitMQ, D_800E8B10.waitMsgBuf, 8);
    func_00025620(254);
    func_000259c0(&osViModeTable[videoMode * 0x50]);
    func_00019fe4(1);
    func_00025960(&D_800E8B10.retraceMQ, (OSMesg)666, numFields);
    func_00023d40(4, &D_800E8B10.rspMQ, (OSMesg)667);
    func_00023d40(9, &D_800E8B10.rdpMQ, (OSMesg)668);
    func_00023d40(14, &D_800E8B10.retraceMQ, (OSMesg)669);
    func_00024C60(&D_800E8B10.schedulerThread, 19, func_00019308, &D_800E8B10, D_800B1A90 + 0x2000 / sizeof(u64), 120);
    func_00024e20(&D_800E8B10.schedulerThread);
    func_00024C60(&D_800E8B10.audioThread, 18, func_00019600, &D_800E8B10, D_800B3A90 + 0x2000 / sizeof(u64), 110);
    func_00024e20(&D_800E8B10.audioThread);
    func_00024C60(&D_800E8B10.graphicsThread, 17, func_000197c0, &D_800E8B10, D_800B5A90 + 0x2000 / sizeof(u64), 100);
    func_00024e20(&D_800E8B10.graphicsThread);
    func_00023970(&D_800B9C40, D_800B9C58, 8);
    func_00024C60(&D_800B7A90, 16, func_00019758, 0, (u8 *)D_800B9C58 + 0x1000, 111);
    func_00024e20(&D_800B7A90);
}

OSMesgQueue *func_000192f0(void) {
    return &D_800E8B10.audioRequestMQ;
}

OSMesgQueue *func_000192fc(void) {
    return &D_800E8B10.graphicsRequestMQ;
}

void func_00019308(void *unused) {
    OSMesg msg;
    s32 beforeResetFrame;
    D_800C4BCC = 0;
    while (1) {
        osRecvMesg(&D_800E8B10.retraceMQ, &msg, 1);
        switch ((s32)msg) {
            case 666:
                D_800C4BCC++;
                func_000195a0(&D_800E8B10.retraceMsg);
                if (D_800C4800) {
                    if (beforeResetFrame) {
                        beforeResetFrame--;
                    } else {
                        D_800C4800 |= 2;
                        func_00028430();
                        func_00025b80(1.0f);
                        func_00019fe4(1);
                    }
                }
                break;
            case 669:
                D_800C4800 = 1;
                func_000195a0(&D_800E8B10.prenmiMsg);
                if (D_800A9E60 != 0) {
                    D_800A9E60();
                }
                beforeResetFrame = D_800E8B10.frameRate / 2 / D_800E8B10.retraceCount - 3;
                break;
        }
    }
}

void func_00019454(NUScClient *client, OSMesgQueue *mq, NUScMsg msgType) {
    u32 mask = cpu_set_int_mask(1);
    client->msgQ = mq;
    client->next = D_800E8B10.clientList;
    client->msgType = msgType;
    D_800E8B10.clientList = client;
    if ((msgType & 2) && D_800C4800) {
        osSendMesg(mq, &D_800E8B10.prenmiMsg, 0);
    }
    cpu_set_int_mask(mask);
}

void func_000194e4(NUScClient *client, s16 msgType) {
    u32 mask = cpu_set_int_mask(1);
    client->msgType = msgType;
    cpu_set_int_mask(mask);
}

void func_00019524(NUScClient *target) {
    u32 mask;
    NUScClient *client;
    NUScClient *previous;
    mask = cpu_set_int_mask(1);
    client = D_800E8B10.clientList;
    previous = 0;
    while (client != 0) {
        if (client == target) {
            if (previous) {
                previous->next = target->next;
            } else {
                D_800E8B10.clientList = target->next;
            }
            break;
        }
        previous = client;
        client = client->next;
    }
    cpu_set_int_mask(mask);
}

static void func_000195a0(NUScMsg *msg) {
    NUScClient *client;
    for (client = D_800E8B10.clientList; client != 0; client = client->next) {
        if (client->msgType & *msg) {
            osSendMesg(client->msgQ, msg, 0);
        }
    }
}

void func_00019600(void *unused) {
    NUScTask *gfxTask;
    OSMesg audioTask;
    OSMesg msg;
    u32 yieldFlag;
    while (1) {
        osRecvMesg(&D_800E8B10.audioRequestMQ, &audioTask, 1);
        if (!(D_800C4800 & 2)) {
            osWritebackDCacheAll();
            yieldFlag = 0;
            gfxTask = D_800E8B10.curGraphicsTask;
            if ((read_sp_status_reg() & 0x202) != 0x202 && gfxTask) {
                func_00024040();
                yieldFlag = 2;
                osRecvMesg(&D_800E8B10.rspMQ, &msg, 1);
                if (func_00024060(&gfxTask->list)) {
                    yieldFlag = 1;
                }
            }
            D_800E8B10.curAudioTask = audioTask;
            func_00023e00(&((NUScTask *)audioTask)->list);
            func_0002400c(&((NUScTask *)audioTask)->list);
            osRecvMesg(&D_800E8B10.rspMQ, &msg, 1);
            D_800E8B10.curAudioTask = 0;
            if (yieldFlag == 1) {
                func_00023e00(&gfxTask->list);
                func_0002400c(&gfxTask->list);
            } else if (yieldFlag == 2) {
                osSendMesg(&D_800E8B10.rspMQ, &msg, 1);
            }
        }
        osSendMesg(((NUScTask *)audioTask)->msgQ, ((NUScTask *)audioTask)->msg, 1);
    }
}

void func_00019758(void *unused) {
    OSMesg task;
    while (1) {
        osRecvMesg(&D_800B9C40, &task, 1);
        while (!(read_sp_status_reg() & 1)) {
        }
        D_800E8B10.curGraphicsTask = task;
        if (task != 0) {
            func_00023e00(&((NUScTask *)task)->list);
            func_0002400c(&((NUScTask *)task)->list);
        }
    }
}

void func_000197c0(void *unused) {
    OSMesg msg;
    OSMesg gfxTask;
    while (1) {
        osRecvMesg(&D_800E8B10.graphicsRequestMQ, &gfxTask, 1);
        if (!(D_800C4800 & 2)) {
            func_0001989c(gfxTask);
            osWritebackDCacheAll();
            osSendMesg(&D_800B9C40, gfxTask, 1);
            osRecvMesg(&D_800E8B10.rspMQ, &msg, 1);
            osSendMesg(&D_800B9C40, 0, 1);
            if (!(((NUScTask *)gfxTask)->flags & 2)) {
                osRecvMesg(&D_800E8B10.rdpMQ, &msg, 1);
            }
        }
        osSendMesg(((NUScTask *)gfxTask)->msgQ, gfxTask, 1);
    }
}

static void func_0001989c(NUScTask *task) {
    NUScClient client;
    void *framebuffer_address = task->framebuffer;
    if (D_800E8B10.frameBufferNum == 1) {
        return;
    }
    while (func_000255a0() == framebuffer_address || func_000255e0() == framebuffer_address) {
        func_00019454(&client, &D_800E8B10.waitMQ, 1);
        osRecvMesg(&D_800E8B10.waitMQ, 0, 1);
        func_00019524(&client);
    }
}

void set_byte_800f918d(unsigned char value)
{
    D_800E8B10.frameBufferNum = value;
}

unsigned char get_byte_800f918c(void)
{
    return D_800E8B10.frameRate;
}
