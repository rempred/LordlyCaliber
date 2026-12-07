#include "common/types.h"
#include "game/ovl14_scene.h"

extern u8 *D_8018FC10;
void *resource_free(void *pointer);

void func_002827AC(int slot)
{
    u8 *entry = D_8018FC10;

    if (entry != 0) {
        *(s16 *)entry = 0;
        if (entry[7] == 1) {
            resource_free(entry);
            D_8018FC10 = 0;
        }
    }
}
