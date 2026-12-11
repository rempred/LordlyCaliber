#ifndef OB64_DISPATCH_VIEW_H
#define OB64_DISPATCH_VIEW_H

#include "game/resource_dispatcher_types.h"
#include "game/combat_draw_commands.h"

extern DispatchMatrix *D_801969B0;
extern void func_000228d0(void *, u16 *, float, float, float, float, float);
extern void func_000210c0(void *, float, float, float, float, float, float, float, float, float);

typedef struct {
    float fovy;
    float aspect;
    float near;
    float far;
    float scale;
    float eye[3];
    float at[3];
    float up[3];
} DispatchView;
extern DispatchView D_8022A720;
static __inline__ void dispatch_emit_view(DispatchView *view)
{
    u16 normalization;
    func_000228d0(D_801969B0, &normalization, view->fovy, view->aspect, view->near, view->far, view->scale);
    {
        CombatDrawCommand *command = g_display_list_cursor++;
        command->first = 0xDB0E0000;
        command->second = normalization;
    }
    {
        CombatDrawCommand *command = g_display_list_cursor++;
        command->first = 0xDA380007;
        command->second = (u32)D_801969B0++;
    }
    func_000210c0(D_801969B0, view->eye[0], view->eye[1], view->eye[2],
                 view->at[0], view->at[1], view->at[2], view->up[0], view->up[1], view->up[2]);
    {
        CombatDrawCommand *command = g_display_list_cursor++;
        command->first = 0xDA380005;
        command->second = (u32)D_801969B0++;
    }
}

#endif
