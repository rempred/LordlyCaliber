#include "game/battle_scene.h"
#include "game/cutscene_scene.h"
#include "game/loader_scene.h"
#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"
#include "game/combat_draw_commands.h"

extern DispatchMatrix *D_801969B0;
extern float D_801D06FC;
extern u8 D_8022AB18[];
extern void guScale(void *, float, float, float);
#include "game/boot_memory_copy.h"
extern void func_002ADF9C(u8 *actor);
#define ACTOR(index) ((DispatchActor *)g_cutscene_scene_manager->actors[index])
extern void guTranslate(void *, float, float, float);
extern void func_00028740(void *, void *, void *);

static inline void emit_transform(void)
{
    DispatchMatrix scale, translation;
    DispatchTransform *transform = (DispatchTransform *)g_cutscene_scene_manager->transform;
    guScale(&scale, transform->scale_x, transform->scale_y, 1.0f);
    guTranslate(&translation, transform->offset_x, transform->offset_y, -100.0f);
    func_00028740(&scale, &translation, &scale);
    memcpy_aligned(D_801969B0, &scale, sizeof(scale));
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
}
typedef struct { int x, y, z, depth; short kind, index; } DrawEntry;
typedef struct DrawObject { void (*draw)(struct DrawObject *); } DrawObject;
extern u8 D_8022AA90[], D_801D0770[];
extern s8 D_801CFC70;
extern s16 D_801D071C, D_801D0820;
extern void func_8007337C(void), func_0025FCB4(void), func_001FFE80(void);
extern void func_002AA3B0(void), func_001FC3BC(u8 *);
extern short func_0029D634(void);
extern void func_0029B87C(u8 *);

static inline void emit_scale(void)
{
    guScale(D_801969B0, D_801D06FC, D_801D06FC, D_801D06FC);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
}

void func_002AA62C(void)
{
    int index;
    int count;
    DrawEntry *entry;
    DispatchActor *actor;
    DrawObject *object;

    if (!g_cutscene_scene_manager->field_1CB1) {
        if (D_801CFC70 >= 0) {
            func_8007337C();
            func_0025FCB4();
        }
        func_001FFE80();
    }
    cutscene_camera_emit_view();
    func_002AA3B0();
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022AA90);
    count = func_0029D634();
    for (index = 0; index < count; index++) {
        entry = &((DrawEntry *)&g_cutscene_scene_manager->field_0248[0x38])[index];
        if (entry->kind == 1) {
            actor = ACTOR(entry->index);
            if (actor != 0 && actor->flags < 2) {
                memcpy_aligned(D_801969B0, &actor->transforms[0], sizeof(DispatchMatrix));
                COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
                if (D_801D071C != 0) actor->draw(actor, (u8)D_801D071C, 1);
                COMBAT_DRAW_PAIR(0xD8380002, 0x40);
                memcpy_aligned(D_801969B0, &actor->transforms[1], sizeof(DispatchMatrix));
                COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
                if (D_801D0820 != 0) actor->draw(actor, (u8)D_801D0820, 1);
                COMBAT_DRAW_PAIR(0xD8380002, 0x40);
            }
        }
    }
    emit_scale();
    for (index = 0; index < count; index++) {
        entry = &((DrawEntry *)&g_cutscene_scene_manager->field_0248[0x38])[index];
        if (entry->kind == 0) {
            object = ((DrawObject **)g_battle_scene_context->field_52C0)[entry->index];
            object->draw(object);
        } else if (entry->kind == 2) {
            object = ((DrawObject **)g_battle_scene_context->field_52C0)[entry->index];
            object->draw(object);
            cutscene_camera_emit_view();
            emit_scale();
        } else if (entry->kind == 3) {
            func_001FC3BC(D_801D0770);
            emit_transform();
            object = ((DrawObject **)g_battle_scene_context->field_52C0)[entry->index];
            object->draw(object);
            cutscene_camera_emit_view();
            emit_scale();
        } else if (entry->kind == 1) {
            actor = ACTOR(entry->index);
            if (!(actor->flags & 1)) {
                COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022AB18);
                memcpy_aligned(D_801969B0, &actor->transforms[2], sizeof(DispatchMatrix));
                COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
                func_0029BBD8((u8 *)actor);
                func_0029B87C((u8 *)actor);
                func_002ADF9C((u8 *)actor);
                actor->draw(actor, 255, 0);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xD8380002, 0x40);
            }
        }
    }
}
