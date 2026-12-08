#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"

extern unsigned char *g_cutscene_scene_manager;
extern void *resource_alloc(unsigned int);

void func_002ADA80(void)
{
    DispatchCounter *counter = resource_alloc(sizeof(*counter));

    *(DispatchCounter **)(g_cutscene_scene_manager + 0x1CAC) = counter;
    counter->duration = 60;
    counter->elapsed = 0;
}
