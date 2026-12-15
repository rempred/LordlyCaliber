#include "common/controller_status.h"
#include "common/os_message_queue.h"

extern void func_00024bc4(void);
extern void func_00024c30(void);
extern int osi_raw_start_dma(int direction, void *buffer);
extern void func_00020ac0(unsigned char command);
extern unsigned char __osContLastCmd;
extern unsigned char __osContPifRam[64];

int func_000205f0(void *queue)
{
    int result;
    func_00024bc4();
    if (__osContLastCmd != 0) {
        func_00020ac0(0);
        osi_raw_start_dma(1, __osContPifRam);
        osRecvMesg(queue, 0, 1);
    }
    result = osi_raw_start_dma(0, __osContPifRam);
    __osContLastCmd = 0;
    func_00024c30();
    return result;
}

void func_00020670(void *status)
{
    unsigned char bits;
    func_00020a0c(&bits, status);
}
