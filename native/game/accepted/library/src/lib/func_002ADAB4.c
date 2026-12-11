#include "game/cutscene_scene.h"
#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"

void func_002ADAB4(void)
{
    DispatchCounter *counter;
    if (g_cutscene_scene_manager != 0) {
        counter = (DispatchCounter *)g_cutscene_scene_manager->field_1CAC;
        if (counter != 0 && counter->elapsed < counter->duration) {
            ++counter->elapsed;
        }
    }
}
