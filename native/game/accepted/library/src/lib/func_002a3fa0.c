#include "game/cutscene_scene.h"

void func_002A4680(void);
s32 func_002a3fa0(void) {
    u8 *e = (u8 *)g_cutscene_scene_manager->field_1CA4;
    if (e == ((void *)0)) {
        return 0;
    }
    if (e[0] < 2) {
        return 0;
    }
    switch (e[0]) {
        case 2:
        case 3:
            if (++*(u16 *)(e + 2) == *(u16 *)(e + 4)) {
                func_002A4680();
            }
            break;
        case 4:
            if (*(u16 *)(e + 2) != *(u16 *)(e + 4)) {
                (*(u16 *)(e + 2))++;
            }
            break;
    }
    return 1;
}
void func_002A4680(void);
