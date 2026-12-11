#include "common/types.h"
#include "game/ovl14_scene.h"

extern u8 *g_cutscene_fade_state;
void *resource_free(void *pointer);

void func_002827AC(int slot)
{
    u8 *entry = g_cutscene_fade_state;

    if (entry != 0) {
        *(s16 *)entry = 0;
        if (entry[7] == 1) {
            resource_free(entry);
            g_cutscene_fade_state = 0;
        }
    }
}
