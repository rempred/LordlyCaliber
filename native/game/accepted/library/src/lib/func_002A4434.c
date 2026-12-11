#include "game/loader_scene.h"
#include "game/cutscene_scene.h"

extern u8 D_8018FC19;
extern void *D_80197774;
extern u8 D_8022A960;
void D_801C22E8(s32 a);
void D_801C45E0(void);
void D_801B7E9C(void);
void func_002A2DB0(void);
void func_0029B60C(void);
void func_002A4434(void) {
    u8 i;
    D_801C22E8(1);
    D_801C45E0();
    if (D_8018FC19 == 2) {
        D_80197774 = 0;
        D_801B7E9C();
    } else {
        for (i = 0; i < 20; i++) {
            D_8023AA84((u8 *)g_cutscene_scene_manager->field_1C04[i]);
            g_cutscene_scene_manager->field_1C04[i] = 0;
        }
        D_8023BF30(D_8022A960, 0);
    }
    func_002A2DB0();
    func_0029B60C();
}
