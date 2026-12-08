#include "game/camera_f63_view.h"
#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"
#include "game/combat_draw_commands.h"

extern unsigned char *g_cutscene_scene_manager;
#define TRANSFORM (*(DispatchTransform **)(g_cutscene_scene_manager + 0x19F0))
extern DispatchMatrix *D_801969B0;
extern CamF63 D_8022A720;
extern const double D_8023EBE0, D_8023EBE8;
extern void func_000228d0(void *, unsigned short *, float, float, float, float, float);
extern void func_000210c0(void *, float, float, float, float, float, float, float, float, float);
extern void guScale(void *, float, float, float);
extern void guTranslate(void *, float, float, float);
extern void func_00028740(void *, void *, void *);

void func_002A8F24(void)
{
    DispatchMatrix scale, translation;
    unsigned short normalize;
    DispatchTransform *transform = TRANSFORM;

    func_000228d0(D_801969B0, &normalize, D_8022A720.fov, 1.33333f, 1.0f, 4000.0f, 1.0f);
    func_000210c0(D_801969B0 + 1, D_8022A720.eye[0], D_8022A720.eye[1], D_8022A720.eye[2],
                  D_8022A720.at[0], D_8022A720.at[1], D_8022A720.at[2], 0.0f, 1.0f, 0.0f);
    guScale(&scale, transform->scale_x, transform->scale_y, 1.0f);
    guTranslate(&translation, transform->offset_x / D_8023EBE0, transform->offset_y / D_8023EBE8, 0.0f);
    func_00028740(&scale, &translation, &translation);
    func_00028740(D_801969B0, &translation, D_801969B0);
    COMBAT_DRAW_PAIR(0xDB0E0000, normalize);
    COMBAT_DRAW_PAIR(0xDA380007, (unsigned int)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380005, (unsigned int)D_801969B0++);
}
