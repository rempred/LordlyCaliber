/*
 * Set up and tear down the cutscene manager, project actors and sort
 * the draw list by depth. Interpret actor and sprite pose commands for
 * frames, motion, channel levels and sound cues.
 */
#include "common/bcopy.h"
#include "game/cutscene_panels.h"
#include "game/story_scene_request.h"
#include "game/sound_channel.h"
#include "common/types.h"
#include "game/battle_clash.h"
#include "game/battle_scene.h"
#include "game/boot_command_stream.h"
#include "game/cold_boot_task.h"
#include "game/cutscene_scene.h"
#include "game/loader_actor_point_slope.h"
#include "game/loader_scene.h"
#include "game/ovl04_window.h"
#include "game/ovl14_scene.h"
#include "game/scene_projection.h"

typedef struct {
    s32 m[16];
} Mtx29;

typedef struct {
    double pi, fullTurn, aspect, centerX;
} ProjectionConstants;

typedef float Matrix[4][4];

typedef struct Vec3f { float x, y, z; } Vec3f;

typedef int (*Comparator)(const void *, const void *);

typedef struct {
    int x, y, z, depth;
    short kind, index;
} DrawEntry;

typedef struct SceneActor SceneActor;

typedef struct {
    int field0, x, y, z, field10;
    unsigned char kind;
} SceneObject;

typedef int (*DrawActor)(SceneActor *, u8, u8);

struct SceneActor {
    u8 channels[16], deltas[16], pad20[0xC0];
    DrawActor draw;
    int slot, sourceArt, ownerContext, record, delay, frame;
    u8 padFC[8];
    float scale[3], rotation[3], x, y, z;
    int field128, field12C;
    float field130;
    s16 state, previousState, animation, field13A;
    u8 opacity, alternate, field13E, facing, nextFacing, field141;
    u8 color[3], flags, selector, unitIndex;
};

typedef struct PoseSource {
    u8 pad00[0x44];
    u8 state;
} PoseSource;

typedef struct PoseActor {
    u8 channels[16];
    s8 deltas[16];
    u8 pad020[0x80];
    u8 transform[0x48];
    s32 sourceArt;
    s32 ownerContext;
    s32 record;
    s32 delay;
    s32 field0F8;
    u8 pad0FC[0x20];
    f32 x, y, z;
    u8 pad128[0xC];
    s16 sequence;
    s16 previousSequence;
    u8 pad138[2];
    s16 field13A;
    u8 pad13C;
    u8 alternate;
    u8 pad13E[8];
    u8 selector;
    u8 unitIndex;
    u8 pad148;
    u8 sourceIndex;
} PoseActor;

typedef struct {
    u8 channels[16], deltas[16];
    void *callback;
    s32 x, y, slot, sourceArt, record, delay, frame;
    s16 field40, sequence, field44, field46;
    u16 field48;
    u8 layer, field4B, selector;
} SpriteCommand;

extern s16 *D_8022A97C;
extern s16 D_8022A994;
extern u8 D_8018FC19;
extern u8 D_8022A997;
static u8 s_pad_80238A84[12] = { 0 };
s32 *D_80238A90 = 0;
static u8 s_pad_80238A94[12] = { 0 };

extern const ProjectionConstants D_802391B0;
extern const ProjectionConstants D_802391E0;
extern const ProjectionConstants D_80239200;
extern float D_801D0710;
extern float D_801D0720;
extern float D_801D072C;
extern float D_801D0704;
extern float D_801D0730;
extern float D_801D083C;
extern float D_801D0700;
extern const Vec3f D_802391D0;
extern CamF63 D_8022A720;
extern const double D_80239220;
extern const double D_80239228;
extern const double D_80239230;
extern const double D_80239238;
extern float D_8022A734;
extern float D_8022A73C;
extern float D_8022A740;
extern float D_8022A748;
extern float D_8022A78C;
extern float D_8022A794;
extern float D_8022A798;
extern float D_8022A7A0;
extern s32 D_801CE8FC;
extern u8 D_8022A980;
extern SoundChannel D_800EB290;
extern SoundChannel D_800EB240;
extern const u16 D_801CEF10;
extern const u16 D_801CEF12;
extern const u16 D_801CF3F0;
extern const u16 D_801CF3F2;
extern const u16 D_801CF3F4[];
extern u8 D_80193BD4[];
extern u8 D_80195574[];
extern const struct {
    u8 prefix[0xC0];
    Vec3f position;
} float_002a89b0;

void *resource_free(void *p);
void *resource_alloc(u32 size);
u32 resource_read_header_size(u32 id);
void *resource_dma_read(void *dst, u32 id);
u32 func_0000ABE0(const u8 *p);
u32 boot_lzss_decompress(u8 *dst, const u8 *src);
void func_002A21E0(void);
void cutscene_script_load(s32 selector, s32 continuation);
void cutscene_camera_init_transform(void);
void func_002AF78C(void);
void cutscene_init_views_and_run_script(void);
void guMtxL2F(Matrix model, void *fixed);
void func_00020d40(Matrix, float, float, float, float, float, float, float, float, float);
void guMtxCatF(Matrix, Matrix, Matrix);
void func_002a3310(float, float, float, void *, void *);
float sinf(float);
float func_00020bf0(float);
float func_0002d3e0(float, float);
float func_0029EAB0(float);
void func_0020FEEC(void *base, int size, int count, Comparator compare);
int func_002A17E0(const void *, const void *);
u8 func_0029E218(PoseActor *actor);
void panel_destroy_all(void);
void func_002A4680(void);
void func_002A2210(s32 a);
void func_0029B82C(void);
void cutscene_script_free_all(void);
void func_0004ef58(void);
void func_0004ef18(void);
void func_002AE510(void);
void func_0029C530(void);
void func_002B2118(void);
void func_002AF93C(void);
void func_002B3704(void);
void func_002AF854(void);
void func_002B56A8(s32 a, s32 b);
void func_002AF5C4(void);
void cutscene_panel_free_slot(s32 a);
void func_002A5CA0(void);
void func_0029B60C(void);
void func_0029AC44(s32 a);
void func_002ADA48(void);
unsigned char cutscene_get_dispatch_state_byte(void);
void func_0028364C(void);
int func_0029EAFC(SceneActor *, u8, u8);
int func_002A13EC(int, int, int, int);
float func_001FF7EC(short, short);
float func_002B1F78(float, float);
void *func_0002CD70(void *, int, unsigned int);
void func_0020C4B8(s32 x, s32 y, s32 z, s32 *sx, s32 *sy);
unsigned char class_get_body_code(int, int);
s32 battle_actor_is_side_zero(void *u);
s32 func_002a3198(s32, s32, s32, s32, u8 *, u8 *, u8 *);
u32 func_00204F34(s32, s32, s32, s32, u32, u32, u8 *, u8 *, u8 *);
void func_00208DC8(void *, s32);

static void func_0029DC0C(void **record, int sourceArt, int animation, int facing,
                   float x, float y, float z, int field141Arg, int selectorArg,
                   int keepScaleArg, int slotArg, int flagsArg);

void func_0029C950(void)
{
    u8 *tmp;
    if (D_8022A97C != 0) {
        resource_free(D_8022A97C);
    }
    tmp = resource_alloc(resource_read_header_size(0x109EEB0));
    resource_dma_read(tmp, 0x109EEB0);
    D_8022A97C = resource_alloc(func_0000ABE0(tmp));
    boot_lzss_decompress((u8 *)D_8022A97C, tmp);
    resource_free(tmp);
    func_002A21E0();
}

void func_0029C9DC(void)
{
    void *raw;
    g_cutscene_scene_manager = resource_alloc(0x1CB8);
    bzero(g_cutscene_scene_manager, 0x1CB8);
    cutscene_script_load(D_8022A994, 0);
    if (D_8018FC19 == 2) {
        cutscene_camera_init_transform();
    } else if (D_8018FC19 == 0) {
        D_8022A997 = 0;
        func_002AF78C();
    }
    if (D_8022A97C != 0) {
        resource_free(D_8022A97C);
    }
    raw = resource_alloc(resource_read_header_size(0x109EEB0));
    resource_dma_read(raw, 0x109EEB0);
    D_8022A97C = resource_alloc(func_0000ABE0(raw));
    boot_lzss_decompress((u8 *)D_8022A97C, raw);
    resource_free(raw);
    func_002A21E0();
    cutscene_init_views_and_run_script();
}

void func_0029CAD8(Mtx29 m, s32 *x, s32 *y)
{
    f32 mf[4][4];
    f32 out[3];
    guMtxL2F(mf, &m);
    *x = 0;
    *y = 0;
    func_002a3310(0.0f, 0.0f, 0.0f, out, mf);
    if (out[0] < 2147483008.0f && -2147483008.0f < out[0]) {
        *x = out[0];
    }
    if (out[2] < 2147483008.0f && -2147483008.0f < out[2]) {
        *y = out[2];
    }
}

void cutscene_camera_project_point(float *screen, SceneVec3f *point, Matrix model, SceneVec3f *at,
                   SceneVec3f *eye, SceneVec3f *up, float angle)
{
    Matrix view;
    SceneVec3f cameraPoint;
    float projection, sineDepth;

    func_00020d40(view, eye->x, eye->y, eye->z, at->x, at->y, at->z, up->x, up->y, up->z);
    guMtxCatF(model, view, view);
    func_002a3310(point->x, point->y, point->z, &cameraPoint, view);
    projection = (double)angle * D_802391B0.pi / D_802391B0.fullTurn;
    sineDepth = cameraPoint.z * sinf(projection);
    projection = sineDepth / func_00020bf0(projection);
    if (projection != 0.0f) {
        screen[0] = D_802391B0.centerX - (cameraPoint.x * 160.0f) / (projection * D_802391B0.aspect);
        screen[1] = 120.0f - (cameraPoint.y * 120.0f) / projection;
    } else {
        screen[0] = cameraPoint.x;
        screen[1] = cameraPoint.y;
    }
}

static __inline__ void project_point(float *screen, Vec3f *point, Matrix model, Vec3f *at,
                   Vec3f *eye, Vec3f *up, float angle, const ProjectionConstants *constants)
{
    Matrix view;
    Vec3f cameraPoint;
    float projection, sineDepth;

    func_00020d40(view, eye->x, eye->y, eye->z, at->x, at->y, at->z, up->x, up->y, up->z);
    guMtxCatF(model, view, view);
    func_002a3310(point->x, point->y, point->z, &cameraPoint, view);
    projection = (double)angle * constants->pi / constants->fullTurn;
    sineDepth = cameraPoint.z * sinf(projection);
    projection = sineDepth / func_00020bf0(projection);
    if (projection != 0.0f) {
        screen[0] = constants->centerX - (cameraPoint.x * 160.0f) / (projection * constants->aspect);
        screen[1] = 120.0f - (cameraPoint.y * 120.0f) / projection;
    } else {
        screen[0] = cameraPoint.x;
        screen[1] = cameraPoint.y;
    }
}

void func_0029CD64(Vec3f *position, float *out, void *transform)
{
    Matrix model;
    float screen[2];
    guMtxL2F(model, transform);
    if (D_8018FC19 == 2) {
        Vec3f eye = { D_801D0720, D_801D072C, D_801D0704 };
        Vec3f at = { D_801D0730, D_801D083C, D_801D0700 };
        Vec3f up = D_802391D0;
        project_point(screen, position, model, &at, &eye, &up, D_801D0710, &D_802391E0);
        out[0] = screen[0] + *(float *)((unsigned char *)g_cutscene_scene_manager->transform + 0x30);
        out[1] = (240.0f - screen[1]) - *(float *)((unsigned char *)g_cutscene_scene_manager->transform + 0x34);
    } else {
        project_point(screen, position, model, (Vec3f *)D_8022A720.at, (Vec3f *)D_8022A720.eye,
                      (Vec3f *)D_8022A720.up, D_8022A720.fov, &D_80239200);
        out[0] = screen[0];
        out[1] = 240.0f - screen[1];
    }
}

float func_0029D158(u8 *actor, float *point)
{
    float angle = func_0002d3e0(*(float *)(actor + 0x11C) - point[0],
                                point[2] - *(float *)(actor + 0x124));
    return func_0029EAB0((float)(angle * D_80239220 / D_80239228) + 180.0f);
}

float func_0029D1B8(u8 *actor, float *point)
{
    return point_slope(actor, point);
}

static inline float point_angle(u8 *actor, float *point)
{
    float angle = func_0002d3e0(((struct BodyActor *)actor)->x - point[0],
                                point[2] - ((struct BodyActor *)actor)->z);
    return func_0029EAB0((float)(angle * D_80239230 / D_80239238) + 180.0f);
}

void func_0029D2B4(void)
{
    u32 slot;
    if (*(float *)&g_cutscene_scene_manager->field_0008 != 0.0f) {
        for (slot = 0; slot < 28; slot++) {
            u8 *actor = g_cutscene_scene_manager->actors[slot];
            if (actor) {
                float *point = (float *)&g_cutscene_scene_manager->field_0004;
                float angle = point_angle(actor, point);
                point = (float *)&g_cutscene_scene_manager->field_0004;
                *(float *)(actor + 0x12C) = angle;
                *(float *)(actor + 0x130) = point_slope(actor, point);
            }
        }
    }
}

void func_0029D468(u16 *p, s16 a, s16 b, s32 c)
{
    bzero(p, 0x10);
    p[0] = a;
    p[1] = b;
    ((u8 *)p)[0xC] = 0;
    ((u8 *)p)[0xD] = 0;
    ((u8 *)p)[0xE] = 0;
    ((u8 *)p)[0xF] = c;
}

void func_0029D4CC(void *base, int count, int size, Comparator compare)
{
    func_0020FEEC(base, size, count, compare);
}

static int func_0029D4F0(int count)
{
    int i;
    float view[4][4];
    if (D_8018FC19) {
        const float *eyeX = &D_8022A734;
        const float *eyeZ = &D_8022A73C;
        float atX = D_8022A740;
        float atZ = D_8022A748;
        func_00020d40(view, *eyeX, 0.0f, *eyeZ,
                      atX, 0.0f, atZ, 0.0f, 1.0f, 0.0f);
    } else {
        const float *eyeX = &D_8022A78C;
        const float *eyeZ = &D_8022A794;
        float atX = D_8022A798;
        float atZ = D_8022A7A0;
        func_00020d40(view, *eyeX, 0.0f, *eyeZ,
                      atX, 0.0f, atZ, 0.0f, 1.0f, 0.0f);
    }
    for (i = 0; i < count; i++) {
        DrawEntry *entry = &((DrawEntry *)&g_cutscene_scene_manager->field_0248[0x38])[i];
        entry->depth = view[0][2] * entry->x + view[1][2] * entry->y
                     + view[2][2] * entry->z + view[3][2];
    }
    if (count >= 2) {
        func_0020FEEC(&g_cutscene_scene_manager->field_0248[0x38], sizeof(DrawEntry), count, func_002A17E0);
    }
    return count;
}

short func_0029D634(void)
{
    int i, count = 0;
    DrawEntry *entry;
    for (i = 0; i < (u32)g_battle_scene_context->field_56C0; i++) {
        SceneObject *object = ((SceneObject **)g_battle_scene_context->field_52C0)[i];
        if (object && ((object->kind > 0) & (object->kind < 4))) {
            entry = &((DrawEntry *)&g_cutscene_scene_manager->field_0248[0x38])[count];
            entry->x = object->x;
            entry->y = object->y;
            entry->z = object->z;
            if (object->kind == 1) {
                entry->kind = 0;
            } else {
                entry->kind = object->kind;
            }
            entry->index = i;
            count++;
        }
    }
    for (i = 0; i < 28; i++) {
        SceneActor *actor = (SceneActor *)g_cutscene_scene_manager->actors[i];
        if (actor) {
            entry = &((DrawEntry *)&g_cutscene_scene_manager->field_0248[0x38])[count];
            entry->x = actor->x * 30.0f;
            entry->y = actor->y * 30.0f;
            entry->z = actor->z * 30.0f;
            entry->kind = 1;
            entry->index = i;
            count++;
        }
    }
    func_0029D4F0(count);
    return count;
}

void func_0029D790(s32 slot, s32 sourceArt, s32 animation, s32 facing,
                   f32 x, f32 y, f32 z, u8 field141, u8 selector)
{
    void *record;
    if (g_cutscene_scene_manager->actors[slot] == 0) {
        g_cutscene_scene_manager->actors[slot] = resource_alloc(0x150);
    }
    record = g_cutscene_scene_manager->actors[slot];
    bzero(record, 0x150);
    *((s8 *)record + 0x13C) = D_801CE8FC;
    func_0029DC0C(&record, sourceArt, animation, facing, x, y, z,
                  field141, selector, 0, slot & 0xFF, 1);
    func_0029E218(record);
}

static void func_0029D8BC(void)
{
    u8 i;
    for (i = 0; i < 0x1C; i++) {
        resource_free(g_cutscene_scene_manager->actors[i]);
        resource_free(g_cutscene_scene_manager->motions[i]);
        resource_free(g_cutscene_scene_manager->field_0168[i]);
        resource_free(g_cutscene_scene_manager->field_0248[i]);
        resource_free((&g_cutscene_scene_manager->field_0248[28])[i]);
        resource_free(g_cutscene_scene_manager->drifts[i]);
        resource_free((&g_cutscene_scene_manager->field_0168[28])[i]);
        resource_free((&g_cutscene_scene_manager->actors[28])[i]);
    }
    bzero(g_cutscene_scene_manager->actors, 0x70);
    bzero(g_cutscene_scene_manager->motions, 0x70);
    bzero(g_cutscene_scene_manager->field_0168, 0x70);
    bzero(g_cutscene_scene_manager->field_0248, 0x70);
    bzero(&g_cutscene_scene_manager->field_0168[28], 0x70);
    bzero(&g_cutscene_scene_manager->field_0248[28], 0x70);
    bzero(g_cutscene_scene_manager->drifts, 0x70);
    bzero(&g_cutscene_scene_manager->actors[28], 0x70);
    func_000fa56c();
}

void func_0029DA44(int unused)
{
    panel_destroy_all();
    func_002A4680();
    func_0029D8BC();
    func_002A2210(0);
    func_0029B82C();
    cutscene_script_free_all();
    resource_free(D_80238A90);
    D_80238A90 = 0;
    if (D_8018FC19 != 2) {
        if (g_cutscene_scene_manager->field_1B38[30] != 0) {
            resource_free(((void **)g_cutscene_scene_manager->field_1B38[30])[1]);
            resource_free(g_cutscene_scene_manager->field_1B38[30]);
        }
    }
    resource_free(D_8022A97C);
    D_8022A97C = 0;
    boot_command_stream_resource_node_dispatch(0x02093576, 0, -0x11);
    boot_command_stream_resource_node_dispatch(-0x11);
    func_0004ef58();
    func_0004ef18();
    if (D_8018FC19 != 2) {
        func_002AE510();
    }
    func_0029C530();
    if (D_8018FC19 == 0) {
        func_002B2118();
        func_002AF93C();
        func_002B3704();
        func_002AF854();
        func_002B56A8(-1, 0);
        func_002AF5C4();
    }
    cutscene_panel_free_slot(-1);
    func_002A5CA0();
    func_0029B60C();
    func_0029AC44(-1);
    if (D_8018FC19 == 2) {
        func_002ADA48();
    }
    if ((u8)cutscene_get_dispatch_state_byte() == 0xD7) {
        D_8022A980 = 0xFE;
    }
    func_0028364C();
    resource_free(g_cutscene_scene_manager);
    g_cutscene_scene_manager = 0;
    g_panel_list->fieldD2 = 0;
    D_8018F1A0 = 0;
}

static void func_0029DC0C(void **record, int sourceArt, int animation, int facing,
                   float x, float y, float z, int field141Arg, int selectorArg,
                   int keepScaleArg, int slotArg, int flagsArg)
{
    SceneActor *actor = *record;
    u8 axis;
    u8 slot = slotArg;
    u8 field141 = field141Arg;
    s16 selector = selectorArg;
    u8 keepScale = keepScaleArg;
    u8 flags = flagsArg;
    actor->slot = slot;
    if (sourceArt != -1) actor->sourceArt = sourceArt;
    if (animation != -1) actor->animation = animation;
    actor->state = func_002A13EC(actor->sourceArt, actor->animation, facing, 0);
    actor->record = -1;
    actor->delay = 0;
    actor->frame = 0;
    actor->field12C = 0;
    actor->field130 = 1.0f;
    for (axis = 0; axis < 3; axis++) {
        if (!keepScale) actor->scale[axis] = 1.0f;
        actor->color[axis] = 255;
        actor->rotation[axis] = 0.0f;
    }
    if (selector != -1) actor->selector = selector;
    /* The retail test checks y again after combining the x and y comparisons. */
    if (((x != -1.0f) | (y != -1.0f)) || y != -1.0f) {
        actor->x = x;
        actor->y = y;
        actor->z = z;
    }
    actor->draw = func_0029EAFC;
    actor->facing = facing;
    actor->nextFacing = facing;
    actor->field141 = field141;
    actor->alternate = 0;
    actor->field13A = 0;
    if (flags != 255) actor->flags = flags;
    if (D_8018FC19 == 2 && (flags & 1)) {
        if (actor->y == -1.0f) actor->y = func_001FF7EC((s16)actor->x, (s16)actor->z);
        else actor->flags &= ~1;
    } else if (D_8018FC19 == 0 && (flags & 1)) {
        if (actor->y == -1.0f) actor->y = func_002B1F78(actor->x, actor->z);
        else actor->flags &= ~1;
    }
    actor->unitIndex = 255;
    func_0002CD70(actor->channels, 255, 16);
    bzero(actor->deltas, 16);
}

void func_0029DEC8(s32 i, f32 v, s32 flag)
{
    SceneActor *u = g_cutscene_scene_manager->actors[i];
    *(f32 *)&u->field128 = v;
    u->flags |= 2;
    if (flag) {
        u->flags = 4;
    } else {
        u->flags = 2;
    }
}

/* The dispatcher consumes a word result. Narrow here, where retail does so. */
int cutscene_actor_get_pose_opcode(int slot)
{
    SceneActor *actor = g_cutscene_scene_manager->actors[slot];
    u8 value0;
    u8 value1;
    u8 value2;

    return (u8)func_002a3198(actor->sourceArt,
                         actor->state,
                         actor->record,
                         actor->selector,
                         &value0, &value1, &value2);
}

#define SOURCE_MOTION(source) (*(TerminalMotionState **)((source) + 0x4C))

static void func_0029DF5C(u8 *a, s32 cls, s32 kind, u8 hi, u8 lo, u8 bank)
{
    s32 sx;
    s32 id;
    SoundChannel *channel;
    s32 g;
    if (SOURCE_MOTION(a) != 0) {
        func_0020C4B8(SOURCE_MOTION(a)->currentX, SOURCE_MOTION(a)->currentY,
                      SOURCE_MOTION(a)->currentZ, &sx, 0);
        if ((u32)(((u16 *)a)[2] - 0x1D) < 2) {
            hi = 0;
            if (kind == 0x33) {
                lo = 6;
            } else if (kind == 0x2F) {
                lo = 0xB;
            } else if ((u32)(kind - 0x4E) < 3) {
                lo = 0xA;
            } else if ((u32)(kind - 0x38) < 13) {
                lo = 8;
            } else {
                switch ((unsigned char)class_get_body_code((unsigned char)(cls),(unsigned char)(kind))) {
                    case 0:
                    case 1:
                    case 4:
                        if (battle_actor_is_side_zero(SOURCE_MOTION(a)->actor)) {
                            g = (u32)g_battle_side0_source.squad_index < 30;
                        } else {
                            g = (u32)g_battle_side1_source.squad_index < 30;
                        }
                        if (g) {
                            g = D_80193BD4[SOURCE_MOTION(a)->actor->member_index * 0x38] != 0;
                        } else {
                            g = D_80195574[SOURCE_MOTION(a)->actor->member_index * 0x34] != 0;
                        }
                        lo = g ? 5 : 4;
                        break;
                    case 2:
                        lo = 9;
                        break;
                    default:
                        lo = 7;
                        break;
                }
            }
        }
        id = (hi << 8) + lo;
        if ((u32)(id - 0x24E) < 0xAB) {
            channel = &D_800EB290;
            if (bank == 0x12) {
                channel = &D_800EB240;
            }
            if (sx >= 0xD5) {
                func_00208DC8(channel, ((const u16 *)(u32)&D_801CF3F0)[id]);
            } else if (sx < 0x6A) {
                func_00208DC8(channel, D_801CF3F4[id]);
            } else {
                func_00208DC8(channel, ((const u16 *)(u32)&D_801CF3F2)[id]);
            }
        } else {
            channel = &D_800EB290;
            if (bank == 0x12) {
                channel = &D_800EB240;
            }
            if (sx >= 0xA0) {
                func_00208DC8(channel, ((const u16 *)(u32)&D_801CEF12)[id * 2]);
            } else {
                func_00208DC8(channel, ((const u16 *)(u32)&D_801CEF10)[id * 2]);
            }
        }
    } else {
        id = (hi << 8) + lo;
        channel = &D_800EB290;
        if (bank == 0x12) {
            channel = &D_800EB240;
        }
        func_00208DC8(channel, ((const u16 *)(u32)&D_801CEF10)[id * 2]);
    }
}

u8 func_0029E218(PoseActor *actor)
{
    /* Keep the three decoder outputs contiguous ahead of the vectors on the KMC stack. */
    struct {
        u8 first, second, third;
    } operands;
    Vec3f position;
    f32 projected[2];
    s32 code;
    s32 positionMatchCommand;
    const u16 *eventTable;
    s16 testArt;
    u8 i;
    s16 sum;

    code = 1;
    if (actor->delay <= 0) {
        /* KMC loads the event table base before the shared command ID. */
        eventTable = &D_801CF3F0;
        positionMatchCommand = 18;
        do {
            ++actor->record;
            if (actor->alternate == 0) {
                code = func_002a3198(actor->sourceArt, actor->sequence,
                                    actor->record, actor->selector,
                                    &operands.first, &operands.second, &operands.third);
            } else {
                /* The explicit shared arm preserves KMC's three comparison branches. */
                testArt = actor->sourceArt;
                if (testArt == 0x87) {
                    goto specialArt;
                }
                if (testArt == 0xA1) {
                    goto specialArt;
                }
                if (testArt == 0x88) {
specialArt:
                    testArt = -1;
                }
                if (testArt == -1) {
                    if (actor->sequence >= 0x32) {
                        actor->sequence = 0x32;
                    } else {
                        actor->sequence = 0;
                    }
                }
                code = func_00204F34(actor->sourceArt, actor->ownerContext,
                                    actor->selector, actor->field13A, actor->sequence,
                                    actor->record, &operands.first,
                                    &operands.second, &operands.third);
            }

            switch (code & 0xFF) {
            case 1: {
                s32 stepValue = operands.first;
                s32 delay = operands.second;
                actor->field0F8 = stepValue;
                actor->delay = delay;
                break;
            }
            case 21: {
                s32 stepValue = operands.first + (operands.second << 8);
                s32 delay = operands.third;
                actor->field0F8 = stepValue;
                actor->delay = delay;
                break;
            }
            case 4:
                actor->record = operands.first - 1;
                break;
            case 5: {
                s16 previous = actor->sequence;
                s16 sequence = operands.first;
                actor->record = -1;
                actor->previousSequence = previous;
                actor->sequence = sequence;
                break;
            }
            case 3:
                actor->delay = operands.first;
                break;
            case 2: {
                f32 x = actor->x - (s8)operands.first;
                f32 z = actor->z - (s8)operands.second;
                actor->x = x;
                actor->z = z;
                break;
            }
            case 12: {
                f32 x = actor->x + (s8)operands.first;
                f32 y = actor->y + (s8)operands.second;
                f32 z = actor->z + (s8)operands.third;
                actor->x = x;
                actor->y = y;
                actor->z = z;
                break;
            }
            case 17:
                func_00208DC8(&D_800EB240,
                              eventTable[(operands.first << 8) + operands.second]);
                break;
            case 19:
                func_00208DC8(&D_800EB290,
                              eventTable[(operands.first << 8) + operands.second]);
                break;
            case 18:
            case 20:
                if (actor->alternate == 0) {
                    void *recipient;
                    s32 index;
                    s32 positionX;
                    s32 value;

                    position = float_002a89b0.position;
                    func_0029CD64(&position, projected, actor->transform);
                    positionX = (s32)position.x;
                    index = (operands.first << 8) + operands.second;
                    if ((u32)(index - 0x24E) < 0xAB) {
                        recipient = &D_800EB290;
                        if ((code & 0xFF) == positionMatchCommand) {
                            recipient = &D_800EB240;
                        }
                        if (positionX >= 213) {
                            value = eventTable[index];
                        } else if (positionX < 106) {
                            value = D_801CF3F4[index];
                        } else {
                            value = ((const u16 *)(u32)&D_801CF3F2)[index];
                        }
                    } else {
                        recipient = &D_800EB290;
                        if ((code & 0xFF) == positionMatchCommand) {
                            recipient = &D_800EB240;
                        }
                        if (positionX < 160) {
                            value = ((const u16 *)(u32)&D_801CEF10)[index * 2];
                        } else {
                            value = ((const u16 *)(u32)&D_801CEF12)[index * 2];
                        }
                    }
                    func_00208DC8(recipient, value);
                } else {
                    BattleRosterRecord *row = &g_battle_scene_context->roster[actor->unitIndex];
                    PoseSource *source = row->primary_children[actor->sourceIndex];
                    if (source != 0) {
                        func_0029DF5C(&source->state, row->primary_class_id.word,
                                      row->secondary_class_id.word,
                                      operands.first, operands.second, code & 0xFF);
                    }
                }
                break;
            case 13:
                if (operands.first == 0xFF) {
                    func_0002CD70(actor->channels, operands.second, 16);
                } else {
                    actor->channels[operands.first] = operands.second;
                }
                break;
            case 16:
                if (operands.first == 0xFF) {
                    func_0002CD70(actor->deltas, operands.second, 16);
                } else {
                    actor->deltas[operands.first] = operands.second;
                }
                break;
            case 0:
                actor->delay = 2;
                break;
            }
        } while (actor->delay <= 0);
    }

    for (i = 0; i < 16; i++) {
        sum = actor->channels[i] + actor->deltas[i];
        if (sum < 0) {
            actor->channels[i] = 0;
        } else if (sum >= 256) {
            actor->channels[i] = 255;
        } else {
            actor->channels[i] = sum;
        }
    }
    actor->delay -= 2;
    return code & 0xFF;
}

s32 func_0029E70C(void *actor)
{
    SceneActor *entry = actor;
    u8 operands[3];
    u8 opcode;
    entry->delay = 0;
    while (1) {
        entry->record++;
        if (entry->alternate == 0) {
            opcode = func_002a3198(entry->sourceArt, entry->state, entry->record, entry->selector, &operands[0], &operands[1], &operands[2]);
        } else {
            opcode = func_00204F34(entry->sourceArt, entry->ownerContext, entry->selector, entry->field13A, entry->state, entry->record, &operands[0], &operands[1], &operands[2]);
        }
        if (opcode == 4) {
            entry->record -= 2;
            break;
        }
    }
    return 4;
}

u8 func_0029E7E0(u8 *entry)
{
    SpriteCommand *actor = (SpriteCommand *)entry;
    struct { u8 first, second, third; } operands;
    s32 code = 1;
    s32 allChannels;
    s32 positionMatchCommand;
    const u16 *eventTable;
    if (actor->delay <= 0) {
        allChannels = 0xFF;
        eventTable = &D_801CF3F0;
        positionMatchCommand = 18;
        do {
            actor->record++;
            code = func_002a3198(actor->sourceArt, actor->sequence, actor->record, actor->selector,
                                 &operands.first, &operands.second, &operands.third);
            switch (code & 0xFF) {
            case 1: {
                s32 stepValue = operands.first;
                s32 delay = operands.second;
                actor->frame = stepValue;
                actor->delay = delay;
                break;
            }
            case 21: {
                s32 stepValue = operands.first + (operands.second << 8);
                s32 delay = operands.third;
                actor->frame = stepValue;
                actor->delay = delay;
                break;
            }
            case 4:
                actor->record = operands.first - 1;
                break;
            case 5: {
                s16 sequence = operands.first;
                actor->record = -1;
                actor->sequence = sequence;
                break;
            }
            case 3:
                actor->delay = operands.first;
                break;
            case 2: {
                s32 x = actor->x - (s8)operands.first;
                s32 y = actor->y - (s8)operands.second;
                actor->x = x;
                actor->y = y;
                break;
            }
            case 13:
                if (operands.first == allChannels) {
                    func_0002CD70(actor->channels, operands.second, 16);
                } else {
                    actor->channels[operands.first] = operands.second;
                }
                break;
            case 16:
                if (operands.first == allChannels) {
                    func_0002CD70(actor->deltas, operands.second, 16);
                } else {
                    actor->deltas[operands.first] = operands.second;
                }
                break;
            case 0:
                actor->delay = 2;
                break;
            case 17:
                func_00208DC8(&D_800EB240,
                              eventTable[(operands.first << 8) + operands.second]);
                break;
            case 19:
                func_00208DC8(&D_800EB290,
                              eventTable[(operands.first << 8) + operands.second]);
                break;
            case 18:
            case 20: {
                    void *recipient;
                    s32 index;
                    s32 positionX;
                    s32 value;

                    positionX = actor->y;
                    index = (operands.first << 8) + operands.second;
                    if ((u32)(index - 0x24E) < 0xAB) {
                        recipient = &D_800EB290;
                        if ((code & 0xFF) == positionMatchCommand) {
                            recipient = &D_800EB240;
                        }
                        if (positionX >= 213) {
                            value = eventTable[index];
                        } else if (positionX < 106) {
                            value = D_801CF3F4[index];
                        } else {
                            value = ((const u16 *)(u32)&D_801CF3F2)[index];
                        }
                    } else {
                        recipient = &D_800EB290;
                        if ((code & 0xFF) == positionMatchCommand) {
                            recipient = &D_800EB240;
                        }
                        if (positionX < 160) {
                            value = ((const u16 *)(u32)&D_801CEF10)[index * 2];
                        } else {
                            value = ((const u16 *)(u32)&D_801CEF12)[index * 2];
                        }
                    }
                    func_00208DC8(recipient, value);
                break;
            }
            }
        } while (actor->delay <= 0);
    }
    actor->delay -= 2;
    return code & 0xFF;
}
