#include "common/types.h"
#include "common/os_message_queue.h"
#include "game/nu_si_message.h"

typedef struct {
    u16 button;
    s8 stick_x, stick_y;
    u8 errno;
} OSContPad;

extern MessageQueue D_800C4A00;
extern OSContPad D_800C4BF0[4];
extern void (*D_800A9FE0)(u32);
s32 func_0001a7a4(OSContPad *pad, u32 lockflag);

s32 func_0001a928(NUSiCommonMesg *message)
{
    s32 result;
    osRecvMesg(&D_800C4A00, 0, 0);
    result = func_0001a7a4(D_800C4BF0, 0);
    if (result != 0) {
        return result;
    }
    if (D_800A9FE0) {
        D_800A9FE0(message->mesg);
    }
    return 0;
}
