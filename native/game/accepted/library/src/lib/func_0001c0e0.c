#include "common/pi_handle.h"

extern OSPiHandle *__osPiTable;
extern unsigned int __osDisableInt(void);
extern void __osRestoreInt(unsigned int mask);

int func_0001c0e0(OSPiHandle *link)
{
    unsigned int mask = __osDisableInt();
    link->next = __osPiTable;
    __osPiTable = link;
    __osRestoreInt(mask);
    return 0;
}
