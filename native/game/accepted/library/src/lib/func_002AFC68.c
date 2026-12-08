#include "game/loader_scene.h"
#include "game/resource_dispatcher.h"
#include "game/dispatch_view.h"

typedef struct { s32 matrix[16]; float x, y, rx, ry, z, scale; } LayerTransform;
typedef struct { s32 fields[4]; s16 kind, index; } DrawEntry;
typedef struct DrawObject { void (*draw)(struct DrawObject *object); } DrawObject;
extern u8 *g_cutscene_scene_manager, *g_battle_scene_context;
extern DispatchView D_8022A778;
extern float D_801D06FC;
extern u8 D_8022AA90[], D_8022AAE0[];
extern void memcpy_aligned(void *dst, void *src, s32 bytes);
extern void guTranslate(void *matrix, float x, float y, float z);
extern void guScale(void *matrix, float x, float y, float z);
extern void func_0029B87C(u8 *actor);

#define ACTOR(i) (((DispatchActor **)(g_cutscene_scene_manager + 0x18))[i])
#define ENTRY(i) (((DrawEntry *)(g_cutscene_scene_manager + 0x328))[i])
#define FINISH_DRAW() { COMBAT_DRAW_PAIR(0xE7000000, 0); COMBAT_DRAW_PAIR(0xD8380002, 64); }

void func_002AFC68(u8 layer, s32 count)
{
    s32 index;
    u8 previous = 255;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022AA90);
    for (index = 0; index < count; index++) {
        DrawEntry *entry = &ENTRY(index);
        if (entry->kind == 1) {
            DispatchActor *actor = ACTOR(entry->index);
            if (actor->flags < 2 && ((u8 *)actor)[0x13E] == layer) {
                memcpy_aligned(D_801969B0, &actor->transforms[0], sizeof(DispatchMatrix));
                COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
                actor->draw(actor, 255, 1);
                FINISH_DRAW();
            }
        }
    }
    for (index = 0; index < count; index++) {
        DrawEntry *entry = &ENTRY(index);
        if (entry->kind == 0) {
            DrawObject *object = ((DrawObject **)(g_battle_scene_context + 0x52C0))[entry->index];
            if (g_cutscene_scene_manager[0x1CB0] == layer) {
                if (previous != 0) {
                    LayerTransform *record = *(LayerTransform **)(g_cutscene_scene_manager + 0x1CA0);
                    float scale;
                    previous = 1;
                    dispatch_emit_view(&D_8022A778);
                    scale = D_801D06FC * record->scale;
                    guScale(D_801969B0, scale, scale, scale);
                    COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
                    guTranslate(D_801969B0, record->x, 0.0f, record->y);
                    COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801969B0++);
                }
                object->draw(object);
                FINISH_DRAW();
            }
        } else {
            DispatchActor *actor = ACTOR(entry->index);
            u8 *bytes = (u8 *)actor;
            if (!(actor->flags & 1) && bytes[0x13E] == layer) {
                if (previous != 2) {
                    previous = 2;
                    dispatch_emit_view(&D_8022A720);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xE3000F00, 0);
                }
                COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022AAE0);
                COMBAT_DRAW_PAIR(0xFB000000, 1);
                memcpy_aligned(D_801969B0, &actor->transforms[2], sizeof(DispatchMatrix));
                COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
                COMBAT_DRAW_PAIR(0xFA000000, ((u32)bytes[0x142] << 24) | (bytes[0x143] << 16) | (bytes[0x144] << 8) | 255);
                func_0029BBD8(bytes);
                func_0029B87C(bytes);
                actor->draw(actor, 255, 0);
                FINISH_DRAW();
            }
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    dispatch_emit_view(&D_8022A720);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000F00, 0);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
}
