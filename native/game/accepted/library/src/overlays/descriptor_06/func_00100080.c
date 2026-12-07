#include "game/ovl06_ribbon.h"

void *resource_alloc(u32 bytes);
void memset_00023780(void *destination, int bytes);

Ribbon *func_00100080(float *x, float *y, s32 count, s32 percent, s32 style,
                      s32 start_extended, s32 shade, s16 step, s16 *color)
{
    Ribbon *ribbon = resource_alloc(sizeof(Ribbon));
    u32 channel;

    memset_00023780(ribbon, sizeof(Ribbon));
    ribbon->first_x = x[0];
    ribbon->first_y = y[0];
    ribbon->last_x = x[count-1];
    ribbon->last_y = y[count-1];
    ribbon->style = style;
    ribbon->selected = -1;
    ribbon->shade = shade;
    ribbon->percent = percent;
    ribbon->growing = 1;
    ribbon->step = step;
    ribbon->elapsed = ribbon->duration = 0;
    for (channel = 0; channel < 4; channel++) {
        ribbon->color[channel] = color[channel];
        ribbon->end_color[channel] = color[channel];
    }
    func_000ff018(x, y, count, ribbon, style + 3, 1);
    if (start_extended == 0) {
        ribbon->visible = 5;
    } else {
        s32 total = ribbon->pairs * 2 - 2;
        RibbonTipSizes tip = D_801B4C78;
        s32 limit = total;
        limit = limit * ribbon->percent / 100;
        ribbon->visible = 0;
        for (;;) {
            if ((ribbon->visible + tip.count[style - 1]) * 2 < limit)
                ribbon->visible += 2;
            else
                break;
        }
        ribbon->growing = 0;
    }
    return ribbon;
}
