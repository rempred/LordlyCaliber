#include "common/controller_status.h"
#include "common/os_message_queue.h"
#include "common/types.h"
#include "game/nu_si_message.h"

typedef struct {
    u16 button;
    s8 stick_x;
    s8 stick_y;
    u8 errno;
} OSContPad;

static void *D_800BE190;
static void *D_800BE194;

MessageQueue D_800C4A00;
ControllerStatus D_800C4B38[4];
MessageQueue D_800E9BF0;

extern NUCallBackList D_800A9FF8;
extern s32 D_800C6D60;
extern MessageQueue D_800E9B88;
extern u32 D_800C4B30;
extern OSContPad D_800C4BF0[4];
extern void (*D_800A9FE0)(u32);

void func_0001a9d0(void);
void func_0001aa40(void);
s32 func_00020690(void *queue);
void func_00020718(OSContPad *pad);
void D_8008A354(void);
s32 func_000205f0(void *queue);
void func_00020670(void *status);

u8 func_0001a660(void)
{
    s32 port;
    u8 controller_mask;
    u8 port_bit;
    func_0001a9d0();
    osCreateMesgQueue(&D_800C4A00, &D_800BE190, 1);
    osCreateMesgQueue(&D_800E9BF0, &D_800BE194, 1);
    func_0001b530(&D_800A9FF8);
    func_0001aa40();
    port_bit = 1;
    controller_mask = 0;
    D_800C6D60 = 0;
    for (port = 0; port < 4; port++) {
        if (D_800C4B38[port].error) {
            continue;
        }
        if ((D_800C4B38[port].type & 0x1F07) == 5) {
            controller_mask |= port_bit;
            D_800C6D60++;
        }
        port_bit <<= 1;
    }
    return controller_mask;
}

void func_0001a734(void)
{
    func_0001b5d0(&D_800A9FF8);
}

void func_0001a754(void)
{
    func_00023C10(&D_800E9BF0, 0, 1);
}

void func_0001a77c(void)
{
    func_00023AE0(&D_800E9BF0, 0, 1);
}

static s32 func_0001a7a4(OSContPad *pad, u32 lock_flag)
{
    s32 result;
    result = func_00020690(&D_800E9B88);
    if (result) {
        return result;
    }
    func_00023AE0(&D_800E9B88, 0, 1);
    if (lock_flag & D_800C4B30) {
        return result;
    }
    D_8008A354();
    func_00020718(pad);
    func_0001a77c();
    return result;
}

s32 func_0001a82c(NUSiCommonMesg *message)
{
    s32 result;
    result = func_000205f0(&D_800E9B88);
    if (result) {
        return result;
    }
    func_00023AE0(&D_800E9B88, 0, 1);
    func_00020670(D_800C4B38);
    return result;
}

s32 func_0001a87c(NUSiCommonMesg *message)
{
    if (D_800C4B30) {
        return 0;
    }
    func_00023AE0(&D_800C4A00, 0, 0);
    func_0001a7a4(D_800C4BF0, 1);
    if (D_800A9FE0) {
        D_800A9FE0(message->mesg);
    }
    func_00023C10(&D_800C4A00, 0, 0);
    return 0;
}

s32 func_0001a908(NUSiCommonMesg *message)
{
    return func_0001a7a4(message->dataPtr, 0);
}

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
