#include "common/os_message_queue.h"

extern MessageQueue __osPiAccessQueue;
extern void *D_800C3550[];
extern int __osPiAccessQueueEnabled;

/* The callable initializer is also embedded in the access acquisition body. */
__inline__ void func_0001c670(void)
{
    __osPiAccessQueueEnabled = 1;
    func_00023970(&__osPiAccessQueue, D_800C3550, 1);
    osSendMesg(&__osPiAccessQueue, 0, 0);
}

void func_0001c6c4(void)
{
    void *message;
    if (!__osPiAccessQueueEnabled)
        func_0001c670();
    osRecvMesg(&__osPiAccessQueue, &message, 1);
}

void func_0001c730(void)
{
    osSendMesg(&__osPiAccessQueue, 0, 0);
}
