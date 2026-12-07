#include "common/types.h"

extern s32 func_0005c110(s32 flag);
extern void func_001BAC6C(void);

void func_001C3300(void)
{
    if (!func_0005c110(0x21)) {
        func_001BAC6C();
    }
}
