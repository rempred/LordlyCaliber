#include "game/scenario_1b_scene.h"

extern u8 D_8021C7CD;
extern const double D_8021C860;
s32 rand(void);
float func_0002d3e0(float, float);
float func_00020bf0(float);
float sinf(float);

void func_001B29CC(void)
{
    s32 index, x, y, orientation, side;
    float angle;
    for (index = 0; index < 3; index++) {
        if (!D_8021CAB0[index].active)
            break;
    }
    D_8021C7CD = (D_8021C7CD + rand() % 5 + 2) & 7;
    switch (D_8021C7CD) {
    case 0:
        x = rand() % 160 + 160;
        y = 0;
        orientation = 1;
        side = 1;
        break;
    case 1:
        x = rand() % 160;
        y = 0;
        orientation = 1;
        side = x >= 86;
        break;
    case 2:
        x = 0;
        y = rand() % 120;
        orientation = 1;
        side = 0;
        break;
    case 3:
        x = 0;
        y = rand() % 120 + 120;
        if (y < 136) {
            orientation = 1;
            side = 0;
        } else {
            orientation = 0;
            side = 1;
        }
        break;
    case 4:
        x = rand() % 160;
        y = 240;
        orientation = 0;
        side = x < 86;
        break;
    case 5:
        x = rand() % 160 + 160;
        y = 240;
        orientation = 0;
        side = 0;
        break;
    case 6:
        x = 320;
        y = rand() % 120 + 120;
        if (y < 136) {
            orientation = 1;
            side = 1;
        } else {
            orientation = 0;
            side = 0;
        }
        break;
    case 7:
        x = 320;
        y = rand() % 120;
        orientation = 1;
        side = 1;
        break;
    default:
        x = y = orientation = side = 0;
        break;
    }
    D_8021CAB0[index].list = 0;
    D_8021CAB0[index].slot = 0;
    D_8021CAB0[index].primary = orientation;
    D_8021CAB0[index].mirror = side;
    D_8021CAB0[index].x = x;
    D_8021CAB0[index].y = y;
    D_8021CAB0[index].active = 1;
    D_8021CAB0[index].timer = 0;
    angle = func_0002d3e0(86 - x, 136 - y) + D_8021C860;
    D_8021CAB0[index].vx = func_00020bf0(angle) * 2.0;
    D_8021CAB0[index].vy = sinf(angle) * 2.0;
}
