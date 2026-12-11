#include "game/resource_dispatcher.h"
#include "game/cutscene_scene.h"

extern u8 D_8018FC19;
extern s8 D_801CFC70;

void func_00283664(void);
int func_00284288(void);
void func_0029C404(void);
void func_002B151C(void);
void func_002B38D0(void);
void func_002AF5F4(void);
void func_002B4FB4(void);
void func_002B6410(void);
void func_002B529C(void);
void func_002AB53C(void);
void func_0029A6B4(void);
void func_002A0EF0(void);
void func_0029C790(void);
void cutscene_actor_update_all(void);
void func_002071F4(void);
void cutscene_camera_update_transform(void);
void func_002AD224(void);
void func_002A0390(void);
void cutscene_actor_update_paths(void);
int func_002a3fa0(void);
void func_0004ed30(void);

void func_002A0680(void)
{
    int mode;
    if (g_cutscene_scene_manager->field_1CB1 != 0) {
        func_00283664();
        func_00284288();
        return;
    }

    func_0029C404();
    mode = D_8018FC19;
    if (mode == 0) {
        func_002B151C();
        func_002B38D0();
        func_002AF5F4();
        func_002B4FB4();
        func_002B6410();
        func_002B529C();
        mode = D_8018FC19;
    }
    if (mode == 2) {
        func_002AB53C();
    }

    func_00283664();
    func_0029A6B4();
    func_002A0EF0();
    func_0029C790();
    cutscene_actor_update_all();

    mode = D_8018FC19;
    if (mode == 2) {
        func_002ADAB4();
        func_002071F4();
        cutscene_camera_update_transform();
        func_002AD224();
    }

    func_00284288();
    func_002A0390();
    cutscene_actor_update_paths();
    func_002a3fa0();

    if (D_801CFC70 == 0) {
        D_801CFC70 = 10;
    }
    if (D_801CFC70 >= 10) {
        D_801CFC70++;
        if (D_801CFC70 >= 41) {
            func_0004ed30();
            D_801CFC70 = -1;
        }
    }
}
