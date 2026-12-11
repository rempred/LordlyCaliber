#include "common/bcopy.h"
#include "game/battle_scene.h"

#define LIST_B ((void **)((u8 *)g_battle_scene_context + 0x51E4))
#define COUNT_B (*(s32 *)((u8 *)g_battle_scene_context + 0x52BC))

void func_001F1050(void *v) {
    s32 i;
    for (i = 0; i < COUNT_B; i++) {
        if (LIST_B[i] == v) {
            bcopy(&LIST_B[i + 1], &LIST_B[i], (COUNT_B - i - 1) * 4);
            COUNT_B--;
            LIST_B[COUNT_B] = 0;
            return;
        }
    }
}
