#include "game/ovl00_image.h"
void func_00089A10(void);
int func_00068fb0(void);

void *func_0006947c(void)
{
    int result;
    do {
        func_00089A10();
        result = func_00068fb0();
    } while (result == 0);
    return (void *)result;
}
