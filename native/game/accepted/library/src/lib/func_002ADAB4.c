#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"

extern unsigned char *D_8022A974;

void func_002ADAB4(void)
{
    DispatchCounter *counter;
    if (D_8022A974 != 0) {
        counter = *(DispatchCounter **)(D_8022A974 + 0x1CAC);
        if (counter != 0 && counter->elapsed < counter->duration) {
            ++counter->elapsed;
        }
    }
}
