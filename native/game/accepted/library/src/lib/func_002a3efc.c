#include "game/loader_scene.h"
#include "common/types.h"

typedef struct {
    u8 pad00[0x2B8];
    void *slots[1];
} SceneSlots;

extern SceneSlots *D_8022A974;

s32 func_002a3efc(s32 index)
{
    return D_8022A974->slots[index] != 0;
}
