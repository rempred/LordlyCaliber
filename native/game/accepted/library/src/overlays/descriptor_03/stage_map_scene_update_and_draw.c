/*
 * Update map lighting from the stage clock and advance camera and group curves.
 * Interpret the map draw program, cull bounds against the view frustum
 * and order draw nodes by key and distance.
 */
#include "common/bcopy.h"
#include "game/stage_map_options.h"
#include "game/stage_map_resources.h"
#include "common/matrix_float.h"
#include "common/types.h"
#include "game/boot_command_stream.h"
#include "game/combat_draw_commands.h"
#include "game/ovl03_blk58.h"
#include "game/ovl03_map_callbacks.h"
#include "game/ovl03_map_draw.h"
#include "game/ovl04_window_records.h"
#include "game/texture_load_calls.h"

typedef struct {
    u32 slot;
    Blk58 view;
    u8 pad05C[0x88];
    s32 groupCount;
    u8 pad0E8[0x10];
    u8 cameraEnabled, curvesEnabled;
    u8 pad0FA[10];
    s32 frame, doubleFrame;
    float phase;
    u8 pad110[0x1C];
    float dayAngle;
    u8 pad130[9], paused, pad13A[2];
    s32 time, previousTime;
    u8 pad144[13], baseColor, color[3], farColor, nearColor, halfColor[3], alpha;
} SceneUpdate;

typedef struct { float m[4][4]; } Matrix;

typedef struct { float scale[3], rotation[3], translation[3], opacity; } Transform;

typedef struct {
    u32 slot;
    Camera view[2];
    void *vertices, *images;
    u32 *program;
    Matrix *matrices;
    float *bounds;
    u8 padC8[0x24];
    Transform *transforms;
    u8 padF0[8], cameraEnabled, padF9[11];
    u32 frame;
    s32 doubleFrame;
    float phase;
    void *effectList;
    u8 pad114[16];
    u16 *indices;
    float *opacities;
    float angle, fogX, fogZ;
    u8 fogVisible, pad139[11];
    u8 environment[4], pad148[10], fade[5], pad157[5];
    float opacity;
} SceneDraw;

typedef float f32;

typedef union {
    SceneUpdate update;
    SceneDraw draw;
} MapScene;

extern void *D_801ABA58;
#define D_801ABA58 ((MapScene *)D_801ABA58)
extern s32 D_8018F54C;
extern u8 D_8018F53F;
extern u8 D_800E7AB8[];
extern u8 D_800E7ABA;
extern u8 D_800E7ABB;
extern u16 g_stage_clock_hour;
extern u8 g_stage_clock_minute;
extern u8 D_80196A2F;
extern u8 D_8018F550;
extern u8 D_8018F551;
extern u8 D_8018F552;
extern u8 D_8018F557;
extern u8 D_8018F558;
extern u8 D_8018F559;
extern DynE *g_active_frame_buffers;
extern Scene D_800E7A30;
extern u8 D_800C4808;
extern s16 D_800E7A36[];
extern s16 D_800E7A38;
extern s16 D_800E7A3A;
extern s16 D_800E7A3C;
extern u32 D_8018F530;
extern u32 D_8018F534;
extern u32 D_8018F538;
extern u8 D_8018F55A;
#include "game/ovl03_map_data.h"
extern Ovl03Lights D_801ABA40;
extern CombatDrawCommand D_801AB9B8[];
extern float D_801ABA6C;
extern Matrix D_800C4AE0;
extern Matrix D_800E7AD8;
extern Matrix D_800E7B18[];
extern s32 D_800A88D0;
extern u16 gCardMatrixCount;
extern const double D_801AD140;
extern const double D_801AD148;
extern const double D_801AD150;
extern const double D_801AD158;
extern const double D_801AD160;
extern const double D_801AD168;
extern const double D_801AD170;
extern const double D_801AD178;
extern const double D_801AD180;
extern const double D_801AD188;
extern const double D_801AD190;
extern const double D_801AD198;
extern const double D_801AD208;
extern const double D_801AD210;
extern const double D_801AD218;

void func_000f6064(void);
void func_000f4f04(void);
void func_000f51a8(void);
void func_000f6104(void);
void func_000f5450(void);
void func_000f6198(void);
void func_000F55CC(void);
void func_000F57C4(void);
void func_000f61f0(void);
void func_000F59BC(void);
void func_000F6258(void);
void func_000f5bc4(s32);
void func_000f5dcc(s32);
void func_000F62D0(void);

static void (*D_801AC6A8[])(void) = {
    func_000f6064, func_000f4f04, func_000f51a8, func_000f6104,
    func_000f5450, func_000f6198, func_000F55CC, func_000F57C4,
    func_000f61f0, func_000F59BC, func_000F6258,
};
static void (*D_801AC6D4[])(s32) = { func_000f5bc4, func_000f5dcc };
static void (*D_801AC6DC[])(void) = { func_000F62D0 };

extern CombatDrawCommand *gTitleCardDisplayListCursor;
extern Point gOvl03ClipTransform[4];
extern float D_801AD550;
extern float D_801AD554;
extern float D_801AD558;
extern float D_801AD55C;
extern float D_801AD560;
extern float D_801AD564;
extern float D_801AD568;
extern float D_801AD56C;
extern float D_801AD570;
extern float D_801AD574;
extern float D_801AD578;
extern float D_801AD57C;

extern int rand(void);
extern float __builtin_sqrtf(float x);
extern void func_0000377C(void);
extern void func_000F26DC(void);
extern void func_000F286C(void);
extern void func_000F1354(void);
extern void func_000F1798(void);
extern void func_000F0E60(s32 frame, s32 count);
extern void func_000F0C08(s32 frame);
extern void *resource_alloc(u32 size);
extern void *resource_free(void *ptr);
extern void boot_display_list_color_rect_packet_emit(u16, s16, s16, s16, s16);
extern void boot_display_list_transform_record_emit(Camera *);
extern void func_00008A74(s16, s16, s16, s16);
extern float sinf(float);
extern void func_000224a0(float m[4][4], float, float, float, float, float, float, float);
extern void func_00022e90(float m[4][4], float, float, float);
extern void guMtxCatF(float a[4][4], float b[4][4], float out[4][4]);
extern void guMtxF2L(float m[4][4], void *out);
extern void guScaleF(float m[4][4], float, float, float);
extern void guTranslateF(float m[4][4], float, float, float);
extern void guScale(void *m, float, float, float);
extern void func_000F1A40(void);
extern void func_000F2C98(s32);
extern void func_000f6340(void);
extern void func_000f6474(void);
extern void func_000f66dc(void);
extern void func_000f65a8(void);
extern void func_000F0F64(u8, u8, u8, u8, u8, u16, u16, u16, u16);
void func_00019e10(void);
extern void func_000287c0(void *matrix, float x, float y, float z,
                          float *outX, float *outY, float *outZ);
f32 *D_80080040(f32 *out, f32 *a, f32 *b);
f32 *D_8007FEE0(f32 *out, f32 *a, f32 *b);
void func_000f6810(f32 a, f32 b, f32 *p, f32 *q, f32 *axis, f32 c, FrustumF63 *d);

static Tree0E *func_000f058c(Tree0E *root, Tree0E *n);
static void func_000F07BC(Tree0E *n);
static void func_000F07FC(FrustumF63 *frustum, Camera *view);
static s32 func_000F08AC(f32 *cam, f32 (*pts)[3]);

#define RANDOM_WORD() ((((u32)rand() << 18) & 0x0C000000) | ((u32)rand() << 15) | (u32)rand())
#define MAP_FLAGS (D_8018F810[D_800E7AB8[0]].flags)
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define MAX(a,b) ((a) >= (b) ? (a) : (b))
#define CLAMP(v,lo,hi) MAX(lo,MIN(hi,v))
#define LIGHT_COMPONENT(channel,scale) ((u8)__builtin_sqrtf((channel) * (scale)) + (channel) / 3)

static inline void update_channels(s32 scale)
{
    D_8018F557 = LIGHT_COMPONENT(D_8018F550, scale);
    D_8018F558 = LIGHT_COMPONENT(D_8018F551, scale);
    D_8018F559 = LIGHT_COMPONENT(D_8018F552, scale);
}

void func_000ee094(int slot)
{
    s32 nearColor, farColor;
    func_0000377C();
    D_801ABA58->update.frame++;
    D_801ABA58->update.doubleFrame = D_801ABA58->update.frame * 2;
    if (D_8018F564) D_8018F560++;
    if (D_8018F56C) D_8018F568++;
    if (!(D_800E7ABB & 1)) {
        D_801ABA58->update.dayAngle = (g_stage_clock_hour * 60 + g_stage_clock_minute) / 1440.0f * 360.0f + 270.0f;
        if (D_801ABA58->update.dayAngle > 360.0f) D_801ABA58->update.dayAngle -= 360.0f;
        if (D_801ABA58->update.dayAngle >= 270.0f && D_801ABA58->update.dayAngle < 272.0f)
            D_8018F53F = (RANDOM_WORD() >> 8) & 3;
        if (MAP_FLAGS & 0x200000) {
            while ((D_8018F53F == 0) | (D_8018F53F == 2)) D_8018F53F = (RANDOM_WORD() >> 8) & 3;
        }
    } else {
        D_801ABA58->update.dayAngle = 75.0f;
        D_8018F53F = 0;
    }
    D_801ABA58->update.time = g_stage_clock_hour * 3600 + g_stage_clock_minute * 60 + D_80196A2F;
    if (D_801ABA58->update.paused == 255 || D_801ABA58->update.time == D_801ABA58->update.previousTime) D_801ABA58->update.paused = 1;
    else D_801ABA58->update.paused = 0;
    D_801ABA58->update.previousTime = D_801ABA58->update.time;
    {
        u8 *slotIndex = D_800E7AB8;
        if (D_8018F810[*slotIndex].flags & 0x8000) func_000F26DC();
        if ((D_8018F810[*slotIndex].flags & 0x2000) || (D_8018F810[*slotIndex].flags & 0x1000)) func_000F286C();
    }
    D_801ABA58->update.phase += 1.5f;
    while (D_801ABA58->update.phase > 360.0f) D_801ABA58->update.phase -= 360.0f;
    if (!(D_800E7ABB & 1)) {
        if ((MAP_FLAGS & 4) && (g_state_slot_records[D_800E7ABA].flags & 0x8000))
            func_000ec7b8(D_800E7ABA, &D_801ABA58->update.view);
        D_801ABA58->update.color[0] = D_8018F550;
        D_801ABA58->update.color[1] = D_8018F551;
        D_801ABA58->update.color[2] = D_8018F552;
        nearColor = D_801ABA58->update.baseColor + D_8018F54C;
        D_801ABA58->update.nearColor = CLAMP(nearColor,0,210);
        farColor = D_801ABA58->update.baseColor - (D_8018F550 + D_8018F551 + D_8018F552) + 370;
        if (farColor < D_801ABA58->update.nearColor + 10) farColor = D_801ABA58->update.nearColor + 10;
        D_801ABA58->update.farColor = CLAMP(farColor,110,230);
        if (!(MAP_FLAGS & 0x1000)) {
            update_channels(255);
        }
        func_000F1354();
        func_000F1798();
        D_801ABA58->update.halfColor[0] = D_8018F550 >> 1;
        D_801ABA58->update.halfColor[1] = D_8018F551 >> 1;
        D_801ABA58->update.halfColor[2] = D_8018F552 >> 1;
        D_801ABA58->update.alpha = (D_8018F550 + D_8018F551 + D_8018F552 - 140) * 255 / 120;
    }
    if ((MAP_FLAGS & 0x40) && D_801ABA58->update.curvesEnabled && D_8018F56D)
        func_000F0E60(D_8018F568, D_801ABA58->update.groupCount);
    if ((MAP_FLAGS & 0x20) && D_801ABA58->update.cameraEnabled && D_8018F565) func_000F0C08(D_8018F560);
}

#undef RANDOM_WORD
#undef MAP_FLAGS
#undef MIN
#undef MAX
#undef CLAMP
#undef LIGHT_COMPONENT

#define FLAGS (D_8018F810[*D_800E7AB8].flags)
#define SYNC() COMBAT_DRAW_PAIR(0xE7000000, 0)
#define PHYSICAL(p) ((u32)(p) - 0x80000000U)
#define POOL_MATRIX(i) (&g_active_frame_buffers->mtx[(i)])
#define LIGHTS() { \
    COMBAT_DRAW_PAIR(0xDB020000, 24); \
    COMBAT_DRAW_PAIR(0xDC08060A, (u32)D_801ABA40.col); \
    COMBAT_DRAW_PAIR(0xDC08090A, (u32)D_801ABA40.acol); \
}
#define OPTION(bit) ((MAP_OPTIONS[(bit) >> 3] >> ((bit) & 7)) & 1)
#define COMMAND(i) (D_801ABA58->draw.program[(i)])
#define CLAMP_COLOR(x) ({ u8 component = (x); if (component < 32) component = 32; component; })
#define FADE(r,g,b,a,bottomAlpha) func_000F0F64(r,g,b,a,bottomAlpha,(u16)D_800E7A36[0],(u16)D_800E7A38,(u16)D_800E7A3A,(u16)D_800E7A3C)

/* KMC loads a separate unsigned-conversion bias at each of these sites. */
static inline float unsigned_float(u32 value, const double *bias)
{
    double converted = (s32)value;
    if ((s32)value < 0) converted += *bias;
    return (float)converted;
}

static inline u8 sky_component(u32 intensity, const double *bias, const double *turn, const double *degrees)
{
    float scaled = unsigned_float(intensity, bias);
    float phase = D_801ABA58->draw.angle;
    float radians;
    if (phase < 20.0f) goto fallback;
    if (phase > 160.0f) goto fallback;
    radians = (float)(phase * *turn / *degrees);
    goto shade;
fallback:
    radians = 0.34906584f;
shade:
    return (u32)(scaled * sinf(radians)) >> 16;
}

static inline s32 bounds_float_offset(s32 box)
{
    /* Each box contains eight corners with three floats per corner. */
    s32 corners = box << 3;
    s32 twoComponents = box << 4;
    return twoComponents + corners;
}

void func_000ee8d8(int slot)
{
    FrustumF63 frustum;
    Camera camera;
    Tree0E *root = 0;
    u8 *visible = 0;
    s32 i, op, index;
    u32 red, green, alpha;
    u32 fill;
    float savedFov;
    if (D_800E7ABB & 4) return;
    D_801ABA58->draw.indices = 0;
    D_801ABA58->draw.opacities = 0;
    D_800C4808 = 1;
    if ((FLAGS & 0x20) && D_801ABA58->draw.cameraEnabled && D_8018F565) {
        camera = D_801ABA58->draw.view[1];
        camera.eye[1] += D_801ABA6C;
    } else {
        camera = D_801ABA58->draw.view[0];
    }
    SYNC();
    SYNC();
    COMBAT_DRAW_PAIR(0xDB060008, PHYSICAL(D_801ABA58->draw.vertices));
    SYNC();
    SYNC();
    COMBAT_DRAW_PAIR(0xDB06000C, PHYSICAL(D_801ABA58->draw.images));
    SYNC();
    func_00008A74(D_800E7A36[0], D_800E7A36[1], D_800E7A36[2], D_800E7A36[3]);
    if (D_8018F810[D_800E7A30.unk88].flags & 0x100) {
        SYNC();
        COMBAT_DRAW_PAIR(0xED000048, 0x004FC308);
        SYNC();
    }
    if ((FLAGS & 0x2000) || (FLAGS & 0x1000)) {
        red = sky_component(D_8018F530 * 72, &D_801AD140, &D_801AD148, &D_801AD150) < 32 ?
            0x2000 : ((sky_component(D_8018F530 * 72, &D_801AD158, &D_801AD160, &D_801AD168) & 0xF8) << 8);
        green = sky_component(D_8018F530 * 88, &D_801AD170, &D_801AD178, &D_801AD180) < 32 ?
            ((u16)red | 0x101) : ((u16)red | ((sky_component(D_8018F530 * 88, &D_801AD188, &D_801AD190, &D_801AD198) & 0xF8) << 3) | 1);
        fill = green;
        boot_display_list_color_rect_packet_emit(fill, D_800E7A36[0], D_800E7A38, D_800E7A3A, D_800E7A3C);
    } else {
        boot_display_list_color_rect_packet_emit(0x4AC1, D_800E7A36[0], D_800E7A36[1], D_800E7A36[2], D_800E7A36[3]);
    }
    if (!(D_800E7A30.unk8B & 1)) {
        savedFov = camera.fovy;
        boot_display_list_transform_record_emit(&camera);
        camera.fovy = savedFov;
    } else {
        float *box = D_800E7A30.slotsB[D_800E7A30.unk95];
        func_000224a0(D_800C4AE0.m, box[0], box[1], box[5], box[4], box[2] - 1.0f, box[3] + 1.0f, 64.0f);
        func_00028900(D_800E7AD8.m, -90, 1, 0, 0);
        guMtxCatF(D_800E7AD8.m, D_800C4AE0.m, D_800C4AE0.m);
        guMtxF2L(D_800C4AE0.m, POOL_MATRIX(gCardMatrixCount));
        COMBAT_DRAW_PAIR(0xDA380007, PHYSICAL(POOL_MATRIX(gCardMatrixCount++)));
    }
    if ((FLAGS & 0x400) && !(D_800E7ABB & 1)) func_000F1A40();
    if (FLAGS & 0x80) {
        func_000F2C98(D_801ABA58->draw.doubleFrame);
        COMBAT_DRAW_PAIR(0xFB000000, (u32)D_801ABA58->draw.environment[0] << 24 |
            D_801ABA58->draw.environment[1] << 16 | D_801ABA58->draw.environment[2] << 8 | D_801ABA58->draw.environment[3]);
    }
    if (FLAGS & 0x4000) func_000F1D54(g_active_frame_buffers);
    if (FLAGS & 0x2000) func_000F1EE4(g_active_frame_buffers);
    if ((FLAGS & 0x8000) && D_801ABA58->draw.fogVisible && !(D_8018F53F & 1) &&
        ((FLAGS & 0x4000) || (FLAGS & 0x2000)) && !(D_800E7ABB & 1))
        func_000F2478(g_active_frame_buffers, D_801ABA58->draw.fogX, D_801ABA58->draw.fogZ);
    if (FLAGS & 0x20000) func_000f6340();
    if (FLAGS & 0x10000) {
        LIGHTS();
        func_000f6474();
    }
    if ((FLAGS & 0x40000) && !(D_800E7ABB & 1)) func_000f66dc();
    if ((FLAGS & 0x80000) && !(D_800E7ABB & 1)) func_000f65a8();
    if ((FLAGS & 0x1000) && !(D_800E7ABB & 1)) { LIGHTS(); }
    SYNC();
    i = 0;
    for (;;) {
        op = COMMAND(i++);
        if (op == 0) {
            func_000F07BC(root);
            resource_free(D_801ABA58->draw.indices);
            resource_free(D_801ABA58->draw.opacities);
            resource_free(visible);
            break;
        }
        switch (op) {
        case 1:
            COMBAT_DRAW_PAIR(0xDE000000, COMMAND(i++));
            break;
        case 2:
            D_801AC6A8[COMMAND(i++)]();
            break;
        case 3:
            index = COMMAND(i++);
            D_801ABA58->draw.opacity = D_801ABA58->draw.opacities[index];
            COMBAT_DRAW_PAIR(0xDA380003, PHYSICAL(POOL_MATRIX(D_801ABA58->draw.indices[index])));
            break;
        case 4:
            D_801AC6DC[COMMAND(i++)]();
            break;
        case 5:
            guMtxCatF(D_801ABA58->draw.matrices[COMMAND(i++)].m, D_800C4AE0.m, D_800C4AE0.m);
            break;
        case 6:
            D_800C4AE0 = D_801ABA58->draw.matrices[COMMAND(i++)];
            break;
        case 7:
            index = COMMAND(i++);
            D_801ABA58->draw.indices[index] = gCardMatrixCount;
            guMtxF2L(D_800C4AE0.m, POOL_MATRIX(gCardMatrixCount++));
            D_801ABA58->draw.opacities[index] = D_801ABA58->draw.opacity;
            break;
        case 8: D_800E7B18[D_800A88D0++] = D_800C4AE0; break;
        case 9: D_800C4AE0 = D_800E7B18[--D_800A88D0]; break;
        case 10: case 11:
            root = func_000f03e8(root, op, COMMAND(i), COMMAND(i+1), COMMAND(i+2), &camera);
            i += 3;
            break;
        case 12:
            func_000f0614((DrawNode0E *)root, COMMAND(i++));
            break;
        case 13:
            index = COMMAND(i++);
            D_801ABA58->draw.indices = resource_alloc(index * sizeof(u16));
            D_801ABA58->draw.opacities = resource_alloc(index * sizeof(float));
            break;
        case 14:
            func_000F07FC(&frustum, &camera);
            break;
        case 15:
            index = COMMAND(i++);
            visible[index] = func_000F094C(&frustum, (Point *)(D_801ABA58->draw.bounds + bounds_float_offset(index)), D_800C4AE0.m);
            break;
        case 16:
            index = COMMAND(i++);
            visible[index] = func_000F08AC(frustum.eye, (Point *)(D_801ABA58->draw.bounds + bounds_float_offset(index)));
            break;
        case 17:
            visible = resource_alloc(COMMAND(i++));
            break;
        case 18:
            if (visible[COMMAND(i+1)] || (D_800E7ABB & 1)) {
                COMBAT_DRAW_PAIR(0xDE000000, COMMAND(i));
            }
            i += 2;
            break;
        case 19:
            if (OPTION(COMMAND(i+1))) {
                COMBAT_DRAW_PAIR(0xDE000000, COMMAND(i));
            }
            i += 2;
            break;
        case 20:
            if (visible[COMMAND(i+1)] && OPTION(COMMAND(i+2))) {
                COMBAT_DRAW_PAIR(0xDE000000, COMMAND(i));
            }
            i += 3;
            break;
        case 21:
            index = COMMAND(i++);
            guTranslateF(D_800E7AD8.m, D_801ABA58->draw.transforms[index].translation[0], D_801ABA58->draw.transforms[index].translation[1], D_801ABA58->draw.transforms[index].translation[2]);
            guMtxCatF(D_800E7AD8.m, D_800C4AE0.m, D_800C4AE0.m);
            func_00022e90(D_800E7AD8.m, D_801ABA58->draw.transforms[index].rotation[0], D_801ABA58->draw.transforms[index].rotation[1], D_801ABA58->draw.transforms[index].rotation[2]);
            guMtxCatF(D_800E7AD8.m, D_800C4AE0.m, D_800C4AE0.m);
            guScaleF(D_800E7AD8.m, D_801ABA58->draw.transforms[index].scale[0], D_801ABA58->draw.transforms[index].scale[1], D_801ABA58->draw.transforms[index].scale[2]);
            guMtxCatF(D_800E7AD8.m, D_800C4AE0.m, D_800C4AE0.m);
            D_801ABA58->draw.opacity = D_801ABA58->draw.transforms[index].opacity;
            break;
        case 22:
            if ((D_801ABA58->draw.opacity != 0.0f && visible[COMMAND(i+1)]) || (D_800E7ABB & 1)) {
                COMBAT_DRAW_PAIR(0xDE000000, COMMAND(i));
            }
            i += 2;
            break;
        case 23:
            if (D_801ABA58->draw.opacity != 0.0f && OPTION(COMMAND(i+1))) {
                COMBAT_DRAW_PAIR(0xDE000000, COMMAND(i));
            }
            i += 2;
            break;
        case 24:
            if (D_801ABA58->draw.opacity != 0.0f && visible[COMMAND(i+1)] && OPTION(COMMAND(i+2))) {
                COMBAT_DRAW_PAIR(0xDE000000, COMMAND(i));
            }
            i += 3;
            break;
        case 25:
            D_801AC6D4[COMMAND(i)](COMMAND(i+1));
            i += 2;
            break;
        }
    }
    SYNC();
    if ((FLAGS & 0x800) && !(D_800E7ABB & 1)) {
        alpha = (u8)((D_8018F55A * D_8018F538) >> 16);
        if (alpha != 0) {
            s32 texS, texT;
            guScale(POOL_MATRIX(gCardMatrixCount), .01f, .01f, .01f);
            COMBAT_DRAW_PAIR(0xDA380003, PHYSICAL(POOL_MATRIX(gCardMatrixCount++)));
            func_000E4C54(0x02093576, 1, 0);
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801AB9B8);
            if (alpha != 255) {
                SYNC();
                SYNC();
                COMBAT_DRAW_PAIR(0xE3000A01, 0x00100000);
                SYNC();
                COMBAT_DRAW_PAIR(0xFCFF99FF, 0xFF0DFE3F);
                COMBAT_DRAW_PAIR(0xE200001C, 0x0C184340);
            }
            COMBAT_DRAW_PAIR(0xFA000000, ((u32)CLAMP_COLOR((D_8018F557 * D_8018F530) >> 16) << 24)
                | (CLAMP_COLOR((D_8018F558 * D_8018F530) >> 16) << 16)
                | (CLAMP_COLOR((D_8018F559 * D_8018F530) >> 16) << 8) | alpha);
            texS = sinf(unsigned_float(D_801ABA58->draw.frame % 1700, &D_801AD208) / 1700.0f * D_801AD210) * 16384.0f + 32768.0f;
            texT = sinf(unsigned_float(D_801ABA58->draw.frame % 2000, &D_801AD218) / 2000.0f * D_801AD210) * 16384.0f + 32768.0f;
            COMBAT_DRAW_PAIR(0xD7000002, ((u32)texS << 16) | (texT & 0xFFFF));
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801ABA58->draw.effectList);
        }
    }
    if ((FLAGS & 0x200) && !(D_800E7ABB & 1)) {
        FADE(D_801ABA58->draw.fade[0], D_801ABA58->draw.fade[1], D_801ABA58->draw.fade[2], D_801ABA58->draw.fade[3], D_801ABA58->draw.fade[4]);
    } else if (D_800E7ABB & 1) {
        FADE(10, 0, 0, 10, 10);
    }
    if ((FLAGS & 0x100000) && D_8018F530 < 0x10000U) {
        FADE(0, 0, 0, (((0x10000 - D_8018F530) * 3) >> 10), (((0x10000 - D_8018F530) * 3) >> 10));
    }
    if (D_8018F534 < 0x10000U) {
        FADE(255, 255, 255, (((0x10000 - D_8018F534) * 9) >> 12), (((0x10000 - D_8018F534) * 9) >> 12));
    }
}

#undef FLAGS
#undef SYNC
#undef PHYSICAL
#undef POOL_MATRIX
#undef LIGHTS
#undef OPTION
#undef COMMAND
#undef CLAMP_COLOR
#undef FADE

void func_000f039c(int slot)
{
    func_00019e10();
    boot_command_stream_resource_node_dispatch(0x1E39DCE, -0x11);
    boot_command_stream_resource_node_dispatch(0x203C53E, -0x11);
    boot_command_stream_resource_node_dispatch(0x2092506, -0x11);
}

Tree0E *func_000f03e8(Tree0E *root, u16 kind, u32 value, u16 order,
                      u16 matrix, Camera *view)
{
    float origin[3];
    float x, y, z;
    DrawNode0E *node = resource_alloc(sizeof(DrawNode0E));
    if (kind == 10) {
        node->frame = 0;
        mtx_apply_vec3(D_801ABA58->draw.matrices[matrix].m, 0, 0, 0,
                       &origin[0], &origin[1], &origin[2]);
    } else {
        node->frame = 1;
        func_000287c0(&g_active_frame_buffers->mtx[D_801ABA58->draw.indices[matrix]], 0, 0, 0,
                      &origin[0], &origin[1], &origin[2]);
    }
    x = view->eye[0] - origin[0];
    y = view->eye[1] - origin[1];
    z = view->eye[2] - origin[2];
    node->dist = __builtin_sqrtf(x*x + y*y + z*z);
    node->c = value;
    node->key = order;
    node->m = matrix;
    node->link.left = 0;
    node->link.right = 0;
    return func_000f058c(root, &node->link);
}

static Tree0E *func_000f058c(Tree0E *root, Tree0E *n)
{
    if (root != 0) {
        DrawNode0E *node = (DrawNode0E *)n;
        DrawNode0E *parent = (DrawNode0E *)root;

        if (node->key == parent->key ? node->dist > parent->dist : node->key < parent->key) {
            root->left = func_000f058c(root->left, n);
        } else {
            root->right = func_000f058c(root->right, n);
        }
    } else {
        root = n;
    }
    return root;
}

void func_000f0614(DrawNode0E *n, u16 k)
{
    if (n != 0) {
        gTitleCardDisplayListCursor->first = 0xE7000000;
        gTitleCardDisplayListCursor->second = 0;
        gTitleCardDisplayListCursor++;
        if (k != n->key) {
            if (k < n->key) {
                func_000f0614((DrawNode0E *)n->link.left, k);
            } else {
                func_000f0614((DrawNode0E *)n->link.right, k);
            }
        } else {
            func_000f0614((DrawNode0E *)n->link.left, k);
            if (n->frame == 0) {
                guMtxF2L(D_801ABA58->draw.matrices[n->m].m, &g_active_frame_buffers->mtx[gCardMatrixCount]);
                gTitleCardDisplayListCursor->first = 0xDA380003;
                gTitleCardDisplayListCursor++->second = (u32)&g_active_frame_buffers->mtx[gCardMatrixCount++] - 0x80000000;
            } else {
                gTitleCardDisplayListCursor->first = 0xDA380003;
                gTitleCardDisplayListCursor->second = (u32)&g_active_frame_buffers->mtx[D_801ABA58->draw.indices[n->m]] - 0x80000000;
                gTitleCardDisplayListCursor++;
            }
            gTitleCardDisplayListCursor->first = 0xDE000000;
            gTitleCardDisplayListCursor->second = n->c;
            gTitleCardDisplayListCursor++;
            func_000f0614((DrawNode0E *)n->link.right, k);
        }
    }
}

static void func_000F07BC(Tree0E *n)
{
    if (n != 0) {
        func_000F07BC(n->left);
        func_000F07BC(n->right);
        resource_free(n);
    }
}

static void func_000F07FC(FrustumF63 *frustum, Camera *view)
{
    f32 d[3];
    f32 c[3];
    f32 n[3];
    D_80080040(d, view->at, view->eye);
    D_8007FEE0(c, view->up, d);
    D_8007FEE0(n, d, c);
    func_000f6810(view->fovy, view->aspect, view->eye, view->at, n, view->far, frustum);
}

static s32 func_000F08AC(f32 *cam, f32 (*pts)[3])
{
    f32 x = cam[0];
    f32 y = cam[1];
    f32 z = cam[2];
    s32 k;
    s32 i;
    for (k = 0; k < 4; k++) {
        f32 nx = cam[k * 3 + 18];
        f32 ny = cam[k * 3 + 19];
        f32 nz = cam[k * 3 + 20];
        for (i = 0; i < 8; i++) {
            if ((pts[i][0] - x) * nx + (pts[i][1] - y) * ny + (pts[i][2] - z) * nz >= 0.0f) {
                break;
            }
        }
        if (i == 8) {
            return 0;
        }
    }
    return 1;
}

s32 func_000F094C(FrustumF63 *planes, Point points[8], float transform[4][4])
{
    s32 plane, corner;
    float x, y, z, offsetX, offsetY, offsetZ;
    bcopy(transform, gOvl03ClipTransform, sizeof(gOvl03ClipTransform));
    for (corner = 0; corner < 8; corner++) {
        float *point = points[corner];
        x = point[0];
        y = point[1];
        z = point[2];
    }
    offsetX = -planes->eye[0];
    offsetY = -planes->eye[1];
    offsetZ = -planes->eye[2];
    for (plane = 0; plane < 4; plane++) {
        float nx = planes->plane[plane][0], ny = planes->plane[plane][1], nz = planes->plane[plane][2];
        for (corner = 0; corner < 8; corner++) {
            float *point = points[corner];
            x = D_801AD550 * point[0] + D_801AD55C * point[1];
            x += D_801AD568 * point[2];
            x += D_801AD574;
            y = D_801AD554 * point[0] + D_801AD560 * point[1] + D_801AD56C * point[2] + D_801AD578;
            z = D_801AD558 * point[0] + D_801AD564 * point[1] + D_801AD570 * point[2] + D_801AD57C;
            if ((x + offsetX) * nx
                + (y + offsetY) * ny
                + (z + offsetZ) * nz >= 0.0f) {
                break;
            }
        }
        if (corner == 8) return 0;
    }
    return 1;
}
