#include "game/ovl03_map_draw.h"
#include "common/types.h"
#include "common/matrix_float.h"
#include "game/combat_draw_commands.h"
#include "game/ovl03_map_callbacks.h"
#include "game/texture_load_calls.h"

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
extern SceneDraw *D_801ABA58;
extern DynE *g_active_frame_buffers;
#include "game/ovl04_window_records.h"
extern Scene D_800E7A30;
extern u8 D_800E7AB8[], D_800E7ABB, D_800C4808;
extern s16 D_800E7A36[], D_800E7A38, D_800E7A3A, D_800E7A3C;
extern u32 D_8018F818[][3], D_8018F530, D_8018F534, D_8018F538;
extern u8 D_8018F565, D_8018F53F, D_8018F520[], D_8018F557, D_8018F558, D_8018F559, D_8018F55A;
extern u8 D_801ABA40[], D_801AB9B8[];
extern float D_801ABA6C;
extern Matrix D_800C4AE0, D_800E7AD8, D_800E7B18[];
extern s32 D_800A88D0;
extern u16 gCardMatrixCount;
extern const double D_801AD140, D_801AD148, D_801AD150, D_801AD158, D_801AD160, D_801AD168;
extern const double D_801AD170, D_801AD178, D_801AD180, D_801AD188, D_801AD190, D_801AD198;
extern const double D_801AD208, D_801AD210, D_801AD218;
extern void (*D_801AC6A8[])(void), (*D_801AC6DC[])(void), (*D_801AC6D4[])(s32);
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
extern void func_000F1A40(void), func_000F2C98(s32);
extern void func_000f6340(void), func_000f6474(void), func_000f66dc(void), func_000f65a8(void);
extern void func_000F07BC(Tree0E *);
extern void func_000F07FC(FrustumF63 *, u8 *);
extern s32 func_000F08AC(float *, Point *);
extern void func_000F0F64(u8, u8, u8, u8, u8, u16, u16, u16, u16);

#define FLAGS (D_8018F818[*D_800E7AB8][0])
#define SYNC() COMBAT_DRAW_PAIR(0xE7000000, 0)
#define PHYSICAL(p) ((u32)(p) - 0x80000000U)
#define POOL_MATRIX(i) (&g_active_frame_buffers->mtx[(i)])
#define LIGHTS() { \
    COMBAT_DRAW_PAIR(0xDB020000, 24); \
    COMBAT_DRAW_PAIR(0xDC08060A, (u32)(D_801ABA40 + 8)); \
    COMBAT_DRAW_PAIR(0xDC08090A, (u32)D_801ABA40); \
}
#define OPTION(bit) ((D_8018F520[(bit) >> 3] >> ((bit) & 7)) & 1)
#define COMMAND(i) (D_801ABA58->program[(i)])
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
    float phase = D_801ABA58->angle;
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
    D_801ABA58->indices = 0;
    D_801ABA58->opacities = 0;
    D_800C4808 = 1;
    if ((FLAGS & 0x20) && D_801ABA58->cameraEnabled && D_8018F565) {
        camera = D_801ABA58->view[1];
        camera.eye[1] += D_801ABA6C;
    } else {
        camera = D_801ABA58->view[0];
    }
    SYNC();
    SYNC();
    COMBAT_DRAW_PAIR(0xDB060008, PHYSICAL(D_801ABA58->vertices));
    SYNC();
    SYNC();
    COMBAT_DRAW_PAIR(0xDB06000C, PHYSICAL(D_801ABA58->images));
    SYNC();
    func_00008A74(D_800E7A36[0], D_800E7A36[1], D_800E7A36[2], D_800E7A36[3]);
    if (D_8018F818[D_800E7A30.unk88][0] & 0x100) {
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
        func_000F2C98(D_801ABA58->doubleFrame);
        COMBAT_DRAW_PAIR(0xFB000000, (u32)D_801ABA58->environment[0] << 24 |
            D_801ABA58->environment[1] << 16 | D_801ABA58->environment[2] << 8 | D_801ABA58->environment[3]);
    }
    if (FLAGS & 0x4000) func_000F1D54(g_active_frame_buffers);
    if (FLAGS & 0x2000) func_000F1EE4(g_active_frame_buffers);
    if ((FLAGS & 0x8000) && D_801ABA58->fogVisible && !(D_8018F53F & 1) &&
        ((FLAGS & 0x4000) || (FLAGS & 0x2000)) && !(D_800E7ABB & 1))
        func_000F2478(g_active_frame_buffers, D_801ABA58->fogX, D_801ABA58->fogZ);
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
            resource_free(D_801ABA58->indices);
            resource_free(D_801ABA58->opacities);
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
            D_801ABA58->opacity = D_801ABA58->opacities[index];
            COMBAT_DRAW_PAIR(0xDA380003, PHYSICAL(POOL_MATRIX(D_801ABA58->indices[index])));
            break;
        case 4:
            D_801AC6DC[COMMAND(i++)]();
            break;
        case 5:
            guMtxCatF(D_801ABA58->matrices[COMMAND(i++)].m, D_800C4AE0.m, D_800C4AE0.m);
            break;
        case 6:
            D_800C4AE0 = D_801ABA58->matrices[COMMAND(i++)];
            break;
        case 7:
            index = COMMAND(i++);
            D_801ABA58->indices[index] = gCardMatrixCount;
            guMtxF2L(D_800C4AE0.m, POOL_MATRIX(gCardMatrixCount++));
            D_801ABA58->opacities[index] = D_801ABA58->opacity;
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
            D_801ABA58->indices = resource_alloc(index * sizeof(u16));
            D_801ABA58->opacities = resource_alloc(index * sizeof(float));
            break;
        case 14:
            func_000F07FC(&frustum, (u8 *)&camera);
            break;
        case 15:
            index = COMMAND(i++);
            visible[index] = func_000F094C(&frustum, (Point *)(D_801ABA58->bounds + bounds_float_offset(index)), D_800C4AE0.m);
            break;
        case 16:
            index = COMMAND(i++);
            visible[index] = func_000F08AC(frustum.eye, (Point *)(D_801ABA58->bounds + bounds_float_offset(index)));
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
            guTranslateF(D_800E7AD8.m, D_801ABA58->transforms[index].translation[0], D_801ABA58->transforms[index].translation[1], D_801ABA58->transforms[index].translation[2]);
            guMtxCatF(D_800E7AD8.m, D_800C4AE0.m, D_800C4AE0.m);
            func_00022e90(D_800E7AD8.m, D_801ABA58->transforms[index].rotation[0], D_801ABA58->transforms[index].rotation[1], D_801ABA58->transforms[index].rotation[2]);
            guMtxCatF(D_800E7AD8.m, D_800C4AE0.m, D_800C4AE0.m);
            guScaleF(D_800E7AD8.m, D_801ABA58->transforms[index].scale[0], D_801ABA58->transforms[index].scale[1], D_801ABA58->transforms[index].scale[2]);
            guMtxCatF(D_800E7AD8.m, D_800C4AE0.m, D_800C4AE0.m);
            D_801ABA58->opacity = D_801ABA58->transforms[index].opacity;
            break;
        case 22:
            if ((D_801ABA58->opacity != 0.0f && visible[COMMAND(i+1)]) || (D_800E7ABB & 1)) {
                COMBAT_DRAW_PAIR(0xDE000000, COMMAND(i));
            }
            i += 2;
            break;
        case 23:
            if (D_801ABA58->opacity != 0.0f && OPTION(COMMAND(i+1))) {
                COMBAT_DRAW_PAIR(0xDE000000, COMMAND(i));
            }
            i += 2;
            break;
        case 24:
            if (D_801ABA58->opacity != 0.0f && visible[COMMAND(i+1)] && OPTION(COMMAND(i+2))) {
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
            texS = sinf(unsigned_float(D_801ABA58->frame % 1700, &D_801AD208) / 1700.0f * D_801AD210) * 16384.0f + 32768.0f;
            texT = sinf(unsigned_float(D_801ABA58->frame % 2000, &D_801AD218) / 2000.0f * D_801AD210) * 16384.0f + 32768.0f;
            COMBAT_DRAW_PAIR(0xD7000002, ((u32)texS << 16) | (texT & 0xFFFF));
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801ABA58->effectList);
        }
    }
    if ((FLAGS & 0x200) && !(D_800E7ABB & 1)) {
        FADE(D_801ABA58->fade[0], D_801ABA58->fade[1], D_801ABA58->fade[2], D_801ABA58->fade[3], D_801ABA58->fade[4]);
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
