#include "common/event_message.h"
#include "common/os_pi_handle.h"
#include "common/os_pi_manager.h"

static Thread D_800C2380;
static unsigned char D_800C2530[4096];
static MessageQueue D_800C3530;
static void *D_800C3548[1];

extern MessageQueue __osPiAccessQueue;
extern int __osPiAccessQueueEnabled;

extern void func_0001c670(void);
extern int func_00024D30(Thread *);
extern void func_00024d50(Thread *, int);
extern unsigned int __osDisableInt(void);
extern void __osRestoreInt(unsigned int);
extern void func_0001c2b0(void *);
extern int osEPiRawStartDma(int, unsigned int, void *, unsigned int);
extern unsigned int os_virtual_to_physical(void *address);

void func_0001bcc0(int priority, MessageQueue *queue, void **messages, int count)
{
    int savedPriority;
    int currentPriority;
    unsigned int interruptMask;
    if (D_800AA400.active)
        return;
    func_00023970(queue, messages, count);
    func_00023970(&D_800C3530, D_800C3548, 1);
    if (!__osPiAccessQueueEnabled)
        func_0001c670();
    func_00023d40(8, &D_800C3530, (void *)0x22222222);
    savedPriority = -1;
    currentPriority = func_00024D30(0);
    if (currentPriority < priority) {
        savedPriority = currentPriority;
        func_00024d50(0, priority);
    }
    interruptMask = __osDisableInt();
    D_800AA400.active = 1;
    D_800AA400.thread = &D_800C2380;
    D_800AA400.command_queue = queue;
    D_800AA400.event_queue = &D_800C3530;
    D_800AA400.access_queue = &__osPiAccessQueue;
    D_800AA400.dma = osEPiRawStartDma;
    D_800AA400.epi_dma = func_0001be50;
    func_00024C60(&D_800C2380, 0, func_0001c2b0, &D_800AA400,
                   D_800C2530 + sizeof(D_800C2530), priority);
    func_00024e20(&D_800C2380);
    __osRestoreInt(interruptMask);
    if (savedPriority != -1)
        func_00024d50(0, savedPriority);
}

int func_0001be50(OSPiHandle *handle, int direction, unsigned int deviceAddress,
                  void *dramAddress, unsigned int size)
{
    PiTimingState *timing;
    unsigned int domain;
    while (*(volatile unsigned int *)0xA4600010 & 3) {
    }
    domain = handle->domain;
    if (__osCurrentHandle[domain]->type != handle->type) {
        timing = __osCurrentHandle[domain];
        if (domain == 0) {
            if (timing->latency != handle->latency)
                *(volatile unsigned int *)0xA4600014 = handle->latency;
            if (timing->pageSize != handle->pageSize)
                *(volatile unsigned int *)0xA460001C = handle->pageSize;
            if (timing->releaseDuration != handle->releaseDuration)
                *(volatile unsigned int *)0xA4600020 = handle->releaseDuration;
            if (timing->pulse != handle->pulse)
                *(volatile unsigned int *)0xA4600018 = handle->pulse;
        } else {
            if (timing->latency != handle->latency)
                *(volatile unsigned int *)0xA4600024 = handle->latency;
            if (timing->pageSize != handle->pageSize)
                *(volatile unsigned int *)0xA460002C = handle->pageSize;
            if (timing->releaseDuration != handle->releaseDuration)
                *(volatile unsigned int *)0xA4600030 = handle->releaseDuration;
            if (timing->pulse != handle->pulse)
                *(volatile unsigned int *)0xA4600028 = handle->pulse;
        }
        timing->type = handle->type;
        timing->latency = handle->latency;
        timing->pageSize = handle->pageSize;
        timing->releaseDuration = handle->releaseDuration;
        timing->pulse = handle->pulse;
    }
    *(volatile unsigned int *)0xA4600000 = os_virtual_to_physical(dramAddress);
    *(volatile unsigned int *)0xA4600004 =
        (handle->baseAddress | deviceAddress) & 0x1FFFFFFF;
    switch (direction) {
    case 0:
        *(volatile unsigned int *)0xA460000C = size - 1;
        break;
    case 1:
        *(volatile unsigned int *)0xA4600008 = size - 1;
        break;
    default:
        return -1;
    }
    return 0;
}
