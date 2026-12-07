#include "common/types.h"
#include "game/stage_map_camera.h"

typedef struct RuntimeUnit RuntimeUnit;
#define UNIT_FIELD(unit, type, offset) (*(type *)((u8 *)(unit) + (offset)))

extern RuntimeUnit *D_801F0CB0[];
extern float D_801F0D98, D_801F0D9C, D_801F0DA0, D_801F0DA4;
extern s32 D_801F0CA8, D_801F0E00;
extern void *D_8018F58C;
extern const double D_80216F60;
void func_00127154(s32 first, s32 second, s32 mode);
float func_0002d3e0(float z, float x);
void func_00126D24(RuntimeUnit *unit);

void func_001A4270(void)
{
    float radius = ((D_801F0DA0 - D_801F0D98) + (D_801F0DA4 - D_801F0D9C)) / 2.0f;
    RuntimeUnit *unit;
    int index;
    radius = radius * 75.0f / 256.0f;
    for (index = 0; index < 30; index++) {
        RuntimeUnit *target;
        unit = D_801F0CB0[index];
        target = D_801F0CB0[30];
        if ((UNIT_FIELD(unit, u32, 0) & 0x1011) == 0x11) {
            float dx = UNIT_FIELD(unit, float, 8) - UNIT_FIELD(target, float, 8);
            float dz = UNIT_FIELD(unit, float, 16) - UNIT_FIELD(target, float, 16);
            if (dx * dx + dz * dz < radius * radius) {
                func_00127154(30, index, 0);
                UNIT_FIELD(unit, float, 0xAC) = func_0002d3e0(UNIT_FIELD(target, float, 16) - UNIT_FIELD(unit, float, 16),
                    UNIT_FIELD(unit, float, 8) - UNIT_FIELD(target, float, 8)) / D_80216F60;
                if (UNIT_FIELD(unit, float, 0xAC) < 0.0f)
                    UNIT_FIELD(unit, float, 0xAC) += 1.0f;
                else if (UNIT_FIELD(unit, float, 0xAC) >= 1.0f)
                    UNIT_FIELD(unit, float, 0xAC) -= 1.0f;
            }
        } else if (UNIT_FIELD(unit, u32, 0) & 0x1000) {
            func_00126D24(unit);
        }
    }
    if (--D_801F0CA8 == 0) {
        unit = D_801F0CB0[D_801F0E00];
        func_0010D484(UNIT_FIELD(unit, float, 8), UNIT_FIELD(unit, float, 12),
                      UNIT_FIELD(unit, float, 16), D_8018F58C, 0x31);
    }
}
