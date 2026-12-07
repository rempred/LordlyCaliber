#include "game/loader_scene.h"
#include "common/types.h"

typedef struct {
    u8 pad00[0x168];
    void *slots[1];
} SceneSlots;

extern SceneSlots *D_8022A974;

s32 func_0029C92C(s32 index)
{
    return D_8022A974->slots[index] != 0;
}
