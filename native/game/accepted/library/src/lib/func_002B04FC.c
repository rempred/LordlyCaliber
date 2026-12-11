#include "game/cutscene_scene.h"
#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"
#include "game/combat_draw_commands.h"

typedef struct {
    DispatchMatrix matrix;
    float x, y, rotation_x, rotation_y, z, scale;
} LayerTransform;

extern u8 D_8022A9F0[];
extern u16 D_80220E70[];
extern DispatchMatrix *D_801969B0;
extern void guScale(void *matrix, float x, float y, float z);
extern void func_00028740(void *left, void *right, void *result);
extern void func_0029A930(s16 layer, u8 front);
extern void func_002B616C(s32 layer);
extern void func_002B16E4(u8 *image);
extern void func_002B15E4(u8 *image, s32 x, s32 y);
extern s32 func_002B2868(u8 *image);

#define LAYERS ((LayerTransform **)&g_cutscene_scene_manager->field_1C54)
#define IMAGES ((u8 **)g_cutscene_scene_manager->field_1C04)
#define COLORS ((u8 **)g_cutscene_scene_manager->field_1BB4)
#define PRIMITIVE(r,g,b) (((u32)(r) << 24) | ((g) << 16) | ((b) << 8) | 255)

void func_002B04FC(s32 layer, s32 count)
{
    DispatchMatrix scale;
    LayerTransform *transform = LAYERS[layer];
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A9F0);
    guScale(&scale, transform->scale, transform->scale, transform->scale);
    func_00028740(transform, &scale, D_801969B0);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
    if (LAYERS[layer]->rotation_x != 0.0f || LAYERS[layer]->rotation_y != 0.0f) {
        COMBAT_DRAW_PAIR(0xD9FFFBFF, 0);
    }
    if (IMAGES[layer] != 0) {
        if (COLORS[layer] == 0) {
            COMBAT_DRAW_PAIR(0xFA000000, PRIMITIVE((u8)D_80220E70[0], (u8)D_80220E70[1], (u8)D_80220E70[2]));
        } else {
            COMBAT_DRAW_PAIR(0xFA000000, PRIMITIVE(COLORS[layer][4], COLORS[layer][5], COLORS[layer][6]));
        }
        if (layer == 0) {
            func_002B16E4(IMAGES[0]);
        } else if (IMAGES[layer][0] == '7' && IMAGES[layer][1] == '4') {
            func_002B2868(IMAGES[layer]);
        } else {
            func_002B15E4(IMAGES[layer], 0, 0);
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (LAYERS[layer]->rotation_x != 0.0f || LAYERS[layer]->rotation_y != 0.0f) {
        COMBAT_DRAW_PAIR(0xD9FFFFFF, 0x400);
    }
    func_0029A930(layer, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
    func_002AFC68(layer, count);
    func_00028740(transform, &scale, D_801969B0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
    func_002B616C(layer);
}
