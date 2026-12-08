#include "game/resource_dispatcher.h"
#include "common/types.h"

typedef struct {
    u8 pad_0000[0x1CB1];
    u8 alternate_scheduler;
} Func002A0680Scene;

extern Func002A0680Scene *g_cutscene_scene_manager;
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
void func_002A0804(void);
void func_002071F4(void);
void func_002A9258(void);
void func_002AD224(void);
void func_002A0390(void);
void func_002a3e10(void);
int func_002a3fa0(void);
void func_0004ed30(void);

void func_002A0680(void)
{
    int mode;
    if (g_cutscene_scene_manager->alternate_scheduler != 0) {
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
    func_002A0804();

    mode = D_8018FC19;
    if (mode == 2) {
        func_002ADAB4();
        func_002071F4();
        func_002A9258();
        func_002AD224();
    }

    func_00284288();
    func_002A0390();
    func_002a3e10();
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
