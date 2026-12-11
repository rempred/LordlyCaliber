#include "game/ovl03_map_callbacks.h"
#include "game/ovl03_blk58.h"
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

extern SceneUpdate *D_801ABA58;
extern s32 D_8018F560, D_8018F568, D_8018F54C;
extern u8 D_8018F564, D_8018F565, D_8018F56C, D_8018F56D, D_8018F53F;
extern u8 D_800E7AB8, D_800E7ABA, D_800E7ABB;
extern u16 g_stage_clock_hour;
extern u8 g_stage_clock_minute, D_80196A2F;
extern u32 D_8018F818[][3];
extern u16 D_800E82C8[][0x54];
extern u8 D_8018F550, D_8018F551, D_8018F552;
extern u8 D_8018F557, D_8018F558, D_8018F559;
extern int rand(void);
extern float __builtin_sqrtf(float x);
extern void func_0000377C(void);
extern void func_000F26DC(void), func_000F286C(void), func_000F1354(void), func_000F1798(void);
extern void func_000F0E60(s32 frame, s32 count), func_000F0C08(s32 frame);

#define RANDOM_WORD() ((((u32)rand() << 18) & 0x0C000000) | ((u32)rand() << 15) | (u32)rand())
#define MAP_FLAGS (D_8018F818[D_800E7AB8][0])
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
    D_801ABA58->frame++;
    D_801ABA58->doubleFrame = D_801ABA58->frame * 2;
    if (D_8018F564) D_8018F560++;
    if (D_8018F56C) D_8018F568++;
    if (!(D_800E7ABB & 1)) {
        D_801ABA58->dayAngle = (g_stage_clock_hour * 60 + g_stage_clock_minute) / 1440.0f * 360.0f + 270.0f;
        if (D_801ABA58->dayAngle > 360.0f) D_801ABA58->dayAngle -= 360.0f;
        if (D_801ABA58->dayAngle >= 270.0f && D_801ABA58->dayAngle < 272.0f)
            D_8018F53F = (RANDOM_WORD() >> 8) & 3;
        if (MAP_FLAGS & 0x200000) {
            while ((D_8018F53F == 0) | (D_8018F53F == 2)) D_8018F53F = (RANDOM_WORD() >> 8) & 3;
        }
    } else {
        D_801ABA58->dayAngle = 75.0f;
        D_8018F53F = 0;
    }
    D_801ABA58->time = g_stage_clock_hour * 3600 + g_stage_clock_minute * 60 + D_80196A2F;
    if (D_801ABA58->paused == 255 || D_801ABA58->time == D_801ABA58->previousTime) D_801ABA58->paused = 1;
    else D_801ABA58->paused = 0;
    D_801ABA58->previousTime = D_801ABA58->time;
    {
        u8 *slotIndex = &D_800E7AB8;
        if (D_8018F818[*slotIndex][0] & 0x8000) func_000F26DC();
        if ((D_8018F818[*slotIndex][0] & 0x2000) || (D_8018F818[*slotIndex][0] & 0x1000)) func_000F286C();
    }
    D_801ABA58->phase += 1.5f;
    while (D_801ABA58->phase > 360.0f) D_801ABA58->phase -= 360.0f;
    if (!(D_800E7ABB & 1)) {
        if ((MAP_FLAGS & 4) && (D_800E82C8[D_800E7ABA][0] & 0x8000)) func_000ec7b8(D_800E7ABA, &D_801ABA58->view);
        D_801ABA58->color[0] = D_8018F550;
        D_801ABA58->color[1] = D_8018F551;
        D_801ABA58->color[2] = D_8018F552;
        nearColor = D_801ABA58->baseColor + D_8018F54C;
        D_801ABA58->nearColor = CLAMP(nearColor,0,210);
        farColor = D_801ABA58->baseColor - (D_8018F550 + D_8018F551 + D_8018F552) + 370;
        if (farColor < D_801ABA58->nearColor + 10) farColor = D_801ABA58->nearColor + 10;
        D_801ABA58->farColor = CLAMP(farColor,110,230);
        if (!(MAP_FLAGS & 0x1000)) {
            update_channels(255);
        }
        func_000F1354();
        func_000F1798();
        D_801ABA58->halfColor[0] = D_8018F550 >> 1;
        D_801ABA58->halfColor[1] = D_8018F551 >> 1;
        D_801ABA58->halfColor[2] = D_8018F552 >> 1;
        D_801ABA58->alpha = (D_8018F550 + D_8018F551 + D_8018F552 - 140) * 255 / 120;
    }
    if ((MAP_FLAGS & 0x40) && D_801ABA58->curvesEnabled && D_8018F56D)
        func_000F0E60(D_8018F568, D_801ABA58->groupCount);
    if ((MAP_FLAGS & 0x20) && D_801ABA58->cameraEnabled && D_8018F565) func_000F0C08(D_8018F560);
}
