#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0.h"

extern u8 D_8018FAE0;
extern void func_0024B3C4(void);
extern void func_00247E28(void);

void func_00248088(void)
{
    if (D_8018FAE0 == 3) {
        func_0024B3C4();
    } else {
        func_00247E28();
    }
}
