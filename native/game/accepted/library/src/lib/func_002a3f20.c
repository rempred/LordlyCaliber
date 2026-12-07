#include "common/types.h"

extern u8 *D_80197AF0;
void func_00019e10(void);
void *func_000255a0(void);
void memcpy_aligned(void *dst, const void *src, s32 count);

void *func_002a3f20(void)
{
    u8 *source;
    u8 *destination;
    func_00019e10();
    if (D_80197AF0) {
        memcpy_aligned(D_80197AF0, func_000255a0(), 0x12C00);
        source = func_000255a0();
        source += 0x12C00;
        destination = (u8 *)D_80197AF0;
        destination += 0x12C00;
        memcpy_aligned(destination, source, 0x12C00);
    }
    return D_80197AF0;
}
