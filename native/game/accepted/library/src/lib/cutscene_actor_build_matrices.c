#include "game/loader_scene.h"
#include "game/resource_dispatcher.h"
#include "game/cutscene_scene.h"

typedef struct {
    u8 pad00[0x20];
    int fixed[3][16];
    u8 padE0[4];
    int slot;
    u8 padE8[0x1C];
    float scale[3], rotation[3], x, y, z, alternate_y, angle, height_scale;
    u8 pad134[0x11];
    u8 flags;
} ProjectedActor;
typedef float Matrix[4][4];
extern float D_801D0768, D_801D0814, D_801D0718, D_801D06F0, D_801D0764, D_801D0740;
extern const double D_8023EC10, D_8023EC18, D_8023EC20, D_8023EC28;
extern float func_0002d3b0(float);
extern float func_001FF7EC(s16, s16);
extern void guScaleF(Matrix, float, float, float), guTranslateF(Matrix, float, float, float);
extern void func_00022e90(Matrix, float, float, float);
extern void guMtxCatF(Matrix, Matrix, Matrix), guMtxF2L(Matrix, void *);

static inline float angle_to(ProjectedActor *actor, float x, float z, double degrees, double pi)
{
    float angle;
    if (actor->z < z) {
        angle = func_0002d3b0((actor->x - x) / (actor->z - z)) * degrees / pi;
    } else if (actor->z > z) {
        angle = func_0002d3b0((actor->x - x) / (actor->z - z)) * degrees / pi + degrees;
    } else {
        angle = actor->x < x ? 90.0f : -90.0f;
    }
    if (angle < 0.0f) angle += 360.0f;
    return angle;
}

static inline float height_scale(float height)
{
    float result;
    if (height < 0.0f) result = 1.0f;
    else if (height > 100.0f) result = 0.5f;
    else result = (100.0f - height) * D_8023EC20 + D_8023EC28;
    return result;
}

void cutscene_actor_build_matrices(Matrix rotation, Matrix scale, u8 *record)
{
    ProjectedActor *actor = (ProjectedActor *)record;
    Matrix out, local, temp, base;
    short *offset = (short *)(&g_cutscene_scene_manager->actors[28])[actor->slot];
    short depth_offset = 0;
    float y, angle, height, unit_scale;
    short index;
    if (offset != 0) {
        depth_offset = *offset;
    }
    guScaleF(out, actor->scale[0], actor->scale[1], actor->scale[2]);
    if (actor->flags & 1) {
        y = func_001FF7EC((short)(int)actor->x, (short)(int)actor->z);
    } else if (actor->flags & 4) {
        y = actor->alternate_y + actor->y;
    } else if (actor->flags & 2) {
        y = actor->alternate_y;
    } else {
        y = actor->y;
    }
    guTranslateF(local, actor->x, y, actor->z + depth_offset);
    guMtxCatF(out, local, base);
    guTranslateF(local, actor->x, actor->y, actor->z + depth_offset);
    guMtxCatF(out, local, out);
    func_00022e90(local, actor->rotation[0], actor->rotation[1], actor->rotation[2]);
    guMtxCatF(base, local, base);
    guMtxCatF(out, local, out);
    guMtxCatF(base, scale, base);
    guMtxCatF(out, scale, temp);
    guMtxCatF(rotation, temp, out);
    guMtxF2L(out, actor->fixed[2]);
    if (*(float *)&g_cutscene_scene_manager->field_0008 == 0.0f && actor->angle == 0.0f && actor->height_scale == 1.0f) {
        double degrees = D_8023EC10;
        double pi = D_8023EC18;
        for (index = 0; index < 2; index++) {
            if (index == 0) {
                angle = angle_to(actor, D_801D0768, D_801D0814, degrees, pi);
                height = height_scale(D_801D0718);
            } else {
                angle = angle_to(actor, D_801D06F0, D_801D0764, degrees, pi);
                height = height_scale(D_801D0740);
            }
            if ((150.0f <= angle) & (angle < 330.0f)) {
                guScaleF(out, -1.0f, height, 1.0f);
            } else {
                unit_scale = 1.0f;
                guScaleF(out, unit_scale, height, unit_scale);
            }
            func_00022e90(local, -90.0f, angle, 0.0f);
            guMtxCatF(out, local, out);
            guMtxCatF(out, base, out);
            guMtxF2L(out, actor->fixed[index]);
        }
    } else {
        if (actor->angle != 0.0f || actor->height_scale != 1.0f) {
            angle = actor->angle;
            height = actor->height_scale;
        } else {
            angle = func_0029D158((u8 *)actor, (float *)&g_cutscene_scene_manager->field_0004);
            height = func_0029D1B8((u8 *)actor, (float *)&g_cutscene_scene_manager->field_0004);
        }
        if ((150.0f <= angle) & (angle < 330.0f)) {
            guScaleF(out, -1.0f, height, 1.0f);
        } else {
            unit_scale = 1.0f;
            guScaleF(out, unit_scale, height, unit_scale);
        }
        func_00022e90(local, -90.0f, angle, 0.0f);
        guMtxCatF(out, local, out);
        guMtxCatF(out, base, out);
        guMtxF2L(out, actor->fixed[0]);
        guMtxF2L(out, actor->fixed[1]);
    }
}
