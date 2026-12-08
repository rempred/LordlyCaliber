#include "game/dispatch_ribbon.h"

extern u8 *g_cutscene_scene_manager;
extern RibbonTipSizes D_80243D00;
extern void *resource_alloc_tree_scan(u32 bytes);
extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *data);
extern void memset_00023780(void *dest, s32 bytes);
extern void func_00019e10(void);

void func_002B5AA8(s32 slot, s32 group, s32 entry, s32 percent, s32 selected,
                   s32 tip, s32 color, s32 extended, s32 shade)
{
    struct {float *x, *y;} points;
    DispatchRibbon *ribbon;
    s32 count, limit;
    points.x = resource_alloc_tree_scan(80);
    points.y = resource_alloc_tree_scan(80);
    if (((DispatchRibbon **)(g_cutscene_scene_manager + 0x19F4))[slot]) {
        ribbon = ((DispatchRibbon **)(g_cutscene_scene_manager + 0x19F4))[slot];
        func_00019e10();
        resource_free(ribbon->vertices[0]);
        resource_free(ribbon->vertices[1]);
        resource_free(ribbon->base);
        resource_free(ribbon);
    }
    ribbon = resource_alloc(sizeof(*ribbon));
    ((DispatchRibbon **)(g_cutscene_scene_manager + 0x19F4))[slot] = ribbon;
    memset_00023780(ribbon, sizeof(*ribbon));
    count = func_002B58E0(&points.x, &points.y, group, entry);
    ribbon->first_x = points.x[0]; ribbon->first_y = points.y[0];
    ribbon->last_x = points.x[count - 1]; ribbon->last_y = points.y[count - 1];
    ribbon->tip_style = tip; ribbon->color_style = color;
    ribbon->shade = shade;
    ribbon->percent = percent; ribbon->selected = selected;
    ribbon->growing = 1;
    func_002B7424(points.x, points.y, count, ribbon, tip + 3, 0);
    if (!extended) {
        ribbon->visible = 5;
    } else {
        RibbonTipSizes sizes;
        limit = ribbon->pairs * 2 - 2;
        sizes = D_80243D00;
        ribbon->visible = 0;
        if (ribbon->selected != -1)
            limit = ribbon->point_index[ribbon->selected] * 2 - 2;
        else if (ribbon->percent != -1)
            limit = limit * ribbon->percent / 100;
        while (1) {
            s32 end = (ribbon->visible + sizes.count[tip - 1]) * 2;
            if (end < limit) { ribbon->visible += 2; continue; }
            break;
        }
        ribbon->growing = 0;
    }
    resource_free(points.x); resource_free(points.y);
}
