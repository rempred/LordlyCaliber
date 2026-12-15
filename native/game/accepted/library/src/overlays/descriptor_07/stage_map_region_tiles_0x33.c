/*
 * Apply stage 0x33's region flags to the coarse and fine movement grids.
 * Update the region mask bits and write terrain 1 to the selected
 * cells and terrain 3 to their fine tile rectangles.
 */
typedef unsigned char u8;
typedef signed int s32;
extern u8 g_scenario_resource_containers[];
extern u8 D_8018F520;
extern u8 D_8018F521;
s32 func_0005c110(s32 flag);
void func_0013BC5C(void) {
    u8 *cells = (u8 *)((s32 *)g_scenario_resource_containers)[g_scenario_resource_containers[0x33]];
    u8 *tiles = (u8 *)((s32 *)g_scenario_resource_containers)[g_scenario_resource_containers[0x32]];
    s32 y;
    s32 x;
    if (func_0005c110(0xB)) {
        {
            u8 *f = &D_8018F520;
            *f &= 0xDF;
        }
        cells[0x5DA] = 1;
        for (y = 0x5D; y < 0x60; y++) {
            for (x = 0x6B; x < 0x6D; x++) {
                tiles[(y << 8) + x] = 3;
            }
        }
    } else {
        u8 *f = &D_8018F520;
        *f |= 0x20;
    }
    if (func_0005c110(0xC)) {
        {
            u8 *f = &D_8018F520;
            *f &= 0x7F;
        }
        cells[0x5E5] = 1;
        for (y = 0x5D; y < 0x60; y++) {
            for (x = 0x93; x < 0x95; x++) {
                tiles[(y << 8) + x] = 3;
            }
        }
    } else {
        u8 *f = &D_8018F520;
        *f |= 0x80;
    }
    if (func_0005c110(0xD)) {
        {
            u8 *f = &D_8018F521;
            *f &= 0xFD;
        }
        cells[0xC1F] = 1;
        cells[0xC20] = 1;
        for (y = 0xC3; y < 0xC5; y++) {
            for (x = 0x7E; x < 0x82; x++) {
                tiles[(y << 8) + x] = 3;
            }
        }
    } else {
        u8 *f = &D_8018F521;
        *f |= 2;
    }
}
