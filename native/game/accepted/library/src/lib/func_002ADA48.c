#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"
extern DispatchScissor *D_8022A978;
extern void *resource_free(void *);

void func_002ADA48(void)
{
    resource_free(D_8022A978);
    D_8022A978 = 0;
}
