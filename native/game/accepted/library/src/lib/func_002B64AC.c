#include "common/types.h"

typedef struct {
    s32 current, limit;
    s16 bounds[4];
    s16 field10, field12;
    u8 mode, index;
    u8 pad[2];
} DispatchBounds;

extern u8 *g_cutscene_scene_manager;
extern u8 D_8022A997;
extern void *resource_alloc(u32 bytes);
extern void func_002B3D30(void);
extern void func_002B461C(void);
extern void func_002B3F08(void);

void func_002B64AC(s32 left, s32 top, s32 right, s32 bottom, s32 field10, s32 field12,
                   s32 limit, s32 mode, s32 unused)
{
    DispatchBounds *bounds;
    if (*(DispatchBounds **)(g_cutscene_scene_manager + 0x1A44) == 0) {
        bounds = resource_alloc(sizeof(*bounds));
        *(DispatchBounds **)(g_cutscene_scene_manager + 0x1A44) = bounds;
    } else {
        bounds = *(DispatchBounds **)(g_cutscene_scene_manager + 0x1A44);
    }
    bounds->bounds[0] = left;
    bounds->bounds[1] = top;
    bounds->bounds[2] = right;
    bounds->bounds[3] = bottom;
    if (mode == 0) {
        bounds->current = 0;
        bounds->limit = limit;
    } else {
        bounds->current = limit;
        bounds->limit = limit;
    }
    bounds->mode = mode;
    bounds->field10 = field10;
    bounds->field12 = field12;
    bounds->index = D_8022A997 - 2;
    if (mode == 0) {
        func_002B3D30();
        func_002B461C();
    }
    if (mode == 1) func_002B3F08();
}
