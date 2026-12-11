#include "common/types.h"
#include "common/os_message_queue.h"

extern MessageQueue D_800E79C8;
extern void (*D_800A9894)(s16 command, s32 value);
extern u8 D_800A9891;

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
