#include "common/bcopy.h"
#include "common/types.h"

typedef struct {
    u16 button;
    s8 stick_x;
    s8 stick_y;
    u8 errno;
} OSContPad;

typedef s16 NUScMsg;

extern OSContPad D_800C4BF0[4];
extern void (*D_800A9FE0)(u32);

void func_0001a754(void);
void func_0001a77c(void);
s32 func_0001a0f8(NUScMsg mesg, void *dataPtr);
u32 cpu_set_int_mask(u32 mask);

void func_0001aa00(OSContPad *contdata) {
    func_0001a754();
    bcopy(D_800C4BF0, contdata, sizeof(D_800C4BF0));
    func_0001a77c();
}

void func_0001aa40(void) {
    func_0001a0f8(0x103, 0);
}

void func_0001aa60(void (*callback)(u32)) {
    u32 previous_mask;
    previous_mask = cpu_set_int_mask(1);
    D_800A9FE0 = callback;
    cpu_set_int_mask(previous_mask);
}
