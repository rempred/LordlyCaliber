/*
 * Run the stage defeat sequence and its lighting and music fades.
 * Use FadeCtx to scale the image strips and restore the saved camera
 * after input or timeout.
 */
#include "common/types.h"
#include "game/stage_map_camera_pointer.h"
#include "game/boot_command_stream.h"
#include "game/boot_display_frame_buffers.h"
#include "game/combat_draw.h"
#include "game/ovl04_window_records.h"
#include "game/scenario_fade.h"
#include "game/sound_channel.h"
#include "game/sound_channel_table.h"

extern void *D_801AB850;
#define D_801AB850 ((u16 *)D_801AB850)

s32 D_80216F74;
s32 D_80216F78;
u8 D_80216F7C;
u8 D_80216F7D;
u8 D_80216F7E;
s32 D_80216F80;
s32 D_80216F84;
s8 D_80216F88;
s8 D_80216F89;
s8 D_80216F8A;
s16 D_80216F8C;

static u8 sFadeImagePadding[12] = { 0 };

static u8 D_802167E0[32][32] = {
    {
        15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
        15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
        15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 14, 14,
        14, 14, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 14, 14, 14, 14, 13,
        13, 13, 14, 14, 14, 14, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 15, 15, 15, 15, 14, 14, 13, 13, 13, 12, 12,
        12, 12, 12, 13, 13, 13, 14, 14, 15, 15, 15, 15, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 15, 15, 15, 14, 13, 13, 12, 11, 11, 10, 10,
        10, 10, 10, 11, 11, 12, 13, 13, 14, 15, 15, 15, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 15, 15, 14, 13, 12, 11, 10,  9,  8,  8,  7,
         7,  7,  8,  8,  9, 10, 11, 12, 13, 14, 15, 15, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 15, 14, 13, 12, 11,  9,  8,  7,  6,  5,  4,
         4,  4,  5,  6,  7,  8,  9, 11, 12, 13, 14, 15, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 14, 13, 12, 11,  9,  7,  5,  4,  3,  2,  2,
         2,  2,  2,  3,  4,  5,  7,  9, 10, 12, 13, 14, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 14, 13, 12, 11,  9,  7,  5,  3,  2,  1,  0,  0,
         0,  0,  0,  1,  2,  3,  5,  7,  9, 11, 12, 13, 14, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 14, 13, 11,  9,  7,  5,  3,  1,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  1,  3,  5,  7,  9, 11, 13, 14, 15, 15, 15,
    },
    {
        15, 15, 15, 14, 13, 12, 10,  8,  5,  3,  1,  0,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  0,  1,  3,  5,  8, 10, 12, 13, 14, 15, 15,
    },
    {
        15, 15, 15, 14, 13, 11,  9,  7,  4,  2,  0,  0,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  0,  0,  2,  4,  7,  9, 11, 13, 14, 15, 15,
    },
    {
        15, 15, 15, 14, 13, 11,  8,  6,  3,  1,  0,  0,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  0,  0,  1,  3,  6,  8, 11, 13, 14, 15, 15,
    },
    {
        15, 15, 14, 14, 12, 10,  8,  5,  2,  0,  0,  0,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  0,  0,  0,  2,  5,  8, 10, 12, 14, 15, 15,
    },
    {
        15, 15, 14, 14, 12, 10,  7,  4,  2,  0,  0,  0,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  0,  0,  0,  2,  4,  7, 10, 12, 13, 15, 15,
    },
    {
        15, 15, 14, 13, 12, 10,  7,  4,  2,  0,  0,  0,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  0,  0,  0,  2,  4,  7, 10, 12, 13, 15, 15,
    },
    {
        15, 15, 14, 13, 12, 10,  7,  4,  2,  0,  0,  0,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  0,  0,  0,  2,  4,  7, 10, 12, 14, 15, 15,
    },
    {
        15, 15, 14, 14, 12, 10,  8,  5,  2,  0,  0,  0,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  0,  0,  0,  2,  5,  8, 10, 12, 14, 15, 15,
    },
    {
        15, 15, 15, 14, 13, 11,  8,  6,  3,  1,  0,  0,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  0,  0,  1,  3,  6,  8, 11, 13, 14, 15, 15,
    },
    {
        15, 15, 15, 14, 13, 11,  9,  7,  4,  2,  0,  0,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  0,  0,  2,  4,  7,  9, 11, 13, 14, 15, 15,
    },
    {
        15, 15, 15, 14, 13, 12, 10,  8,  5,  3,  1,  0,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  0,  1,  3,  5,  8, 10, 12, 13, 14, 15, 15,
    },
    {
        15, 15, 15, 15, 14, 13, 11,  9,  7,  5,  3,  1,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  1,  3,  5,  7,  9, 11, 13, 14, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 14, 13, 12, 11,  9,  7,  5,  3,  2,  1,  0,  0,
         0,  0,  0,  1,  2,  3,  5,  7,  9, 11, 12, 13, 14, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 14, 13, 12, 10,  9,  7,  5,  4,  3,  2,  2,
         2,  2,  2,  3,  4,  5,  7,  9, 11, 12, 13, 14, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 15, 14, 13, 12, 11,  9,  8,  7,  6,  5,  4,
         4,  4,  5,  6,  7,  8,  9, 11, 12, 13, 14, 15, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 15, 15, 14, 13, 12, 11, 10,  9,  8,  8,  7,
         7,  7,  8,  8,  9, 10, 11, 12, 13, 14, 15, 15, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 15, 15, 15, 14, 13, 13, 12, 11, 11, 10, 10,
        10, 10, 10, 11, 11, 12, 13, 13, 14, 15, 15, 15, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 15, 15, 15, 15, 14, 14, 13, 13, 13, 12, 12,
        12, 12, 12, 13, 13, 13, 14, 14, 15, 15, 15, 15, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 14, 14, 14, 14, 13,
        13, 13, 14, 14, 14, 14, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
        15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    },
    {
        15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
        15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    },
};

static FadeCtx *D_80216BE0 = 0;
static u8 D_80216BE4 = 0;
static s32 D_80216BE8 = 0;
static u8 sFadeStatePadding[4] = { 0 };

static CombatDrawCommand D_80216BF0[16] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00000204 },
    { 0xE3000F00, 0x00000000 },
    { 0xD7000002, (0x8000u << 16) | 0x8000u },
    { 0xE3000D01, 0x00000000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3001402, 0x00000C00 },
    { 0xE3001001, 0x00008000 },
    { 0xE200001C, 0x00504240 },
    { 0xFC119623, 0xFF2FFFFF },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand D_80216C70[16] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD7000002, (0x8000u << 16) | 0x8000u },
    { 0xD9FFFFFF, 0x00000004 },
    { 0xE3000F00, 0x00000000 },
    { 0xE3001402, 0x00000C00 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE3001001, 0x00000000 },
    { 0xE200001C, 0x00504240 },
    { 0xFCFFFFFF, 0xFFFEF379 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawVertex D_80216CF0[8] = {
    { 0, 480, 0, 0, 0, 0, { 0, 0, 0, 255 } },
    { 640, 480, 0, 0, 1984, 0, { 0, 0, 0, 255 } },
    { 640, 0, 0, 0, 1984, 1984, { 0, 0, 0, 255 } },
    { 0, 0, 0, 0, 0, 1984, { 0, 0, 0, 255 } },
    { -320, 240, 0, 0, 64, 64, { 0, 0, 0, 255 } },
    { 320, 240, 0, 0, 1920, 64, { 0, 0, 0, 255 } },
    { 320, -240, 0, 0, 1920, 1920, { 0, 0, 0, 255 } },
    { -320, -240, 0, 0, 64, 1920, { 0, 0, 0, 255 } },
};

static CombatDrawCommand D_80216D70[6] = {
    { 0x0600020A, 0x00000A08 },
    { 0x0602040C, 0x00020C0A },
    { 0x0604060E, 0x00040E0C },
    { 0x06060008, 0x0006080E },
    { 0x06080A0C, 0x00080C0E },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawVertex sStripVertices[16] = {
    { -68, 16, 0, 0, 0, 0, { 255, 255, 255, 255 } },
    { -34, 16, 0, 0, 2112, 0, { 255, 255, 255, 255 } },
    { -34, -16, 0, 0, 2112, 1984, { 255, 255, 255, 255 } },
    { -68, -16, 0, 0, 0, 1984, { 255, 255, 255, 255 } },
    { -34, 16, 0, 0, 0, 0, { 255, 255, 255, 255 } },
    { 0, 16, 0, 0, 2112, 0, { 255, 255, 255, 255 } },
    { 0, -16, 0, 0, 2112, 1984, { 255, 255, 255, 255 } },
    { -34, -16, 0, 0, 0, 1984, { 255, 255, 255, 255 } },
    { 0, 16, 0, 0, 0, 0, { 255, 255, 255, 255 } },
    { 34, 16, 0, 0, 2112, 0, { 255, 255, 255, 255 } },
    { 34, -16, 0, 0, 2112, 1984, { 255, 255, 255, 255 } },
    { 0, -16, 0, 0, 0, 1984, { 255, 255, 255, 255 } },
    { 34, 16, 0, 0, 0, 0, { 255, 255, 255, 255 } },
    { 68, 16, 0, 0, 2112, 0, { 255, 255, 255, 255 } },
    { 68, -16, 0, 0, 2112, 1984, { 255, 255, 255, 255 } },
    { 34, -16, 0, 0, 0, 1984, { 255, 255, 255, 255 } },
};

static CombatDrawCommand sFirstStrip[3] = {
    { 0x01010020, (u32)sStripVertices },
    { 0x06000204, 0x00000406 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand sSecondStrip[2] = {
    { 0x06080A0C, 0x00080C0E },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand sThirdStrip[2] = {
    { 0x06101214, 0x00101416 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand sFourthStrip[2] = {
    { 0x06181A1C, 0x00181C1E },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand *D_80216EE8[4] = {
    sFirstStrip, sSecondStrip, sThirdStrip, sFourthStrip
};

static s32 D_80216EF8 = 0;
static s32 D_80216EFC = -20;
static s32 D_80216F00 = 0;
static u8 sViewportPadding[4] = { 0 };

static struct {
    s16 scale[4];
    s16 translate[4];
} sFadeViewport = {
    { 640, 480, 511, 0 },
    { 640, 480, 511, 0 }
};

static CombatDrawCommand D_80216F18[5] = {
    { 0xDC080008, (u32)&sFadeViewport },
    { 0xE7000000, 0x00000000 },
    { 0xED000000, 0x004FC3BC },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

extern SoundChannel g_bgm_sound_channel;
extern u8 D_8018F53C;
extern s32 D_8018F548;
extern s32 D_8018F54C;
extern u8 D_8018F550;
extern u8 D_8018F551;
extern u8 D_8018F552;
static const double D_80216F40;
static const double D_80216F48;
static const double D_80216F50;
static const double D_80216F58;
extern CombatDrawCommand *gTitleCardDisplayListCursor;

extern u16 gCardMatrixCount;
extern u16 D_800C4C24;
extern u16 D_800E7A0E;
extern u8 D_801F365D;
extern s32 D_8018F590;
extern u16 *D_800C4BDC;
extern u16 *D_801F0CA0;
extern s32 D_801F0DE0;
extern s32 D_801F0DE8;
extern u8 g_scenario_resource_containers[];

s32 func_000f7e5c(s32 index, u8 kind);
void func_0003fd74(SoundChannel *channel, s32 value);
void *resource_alloc(u32 bytes);
void bzero(void *, int);
void *resource_free(void *pointer);
void func_000225d0(void *m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);
void func_000210c0(void *m, f32 xEye, f32 yEye, f32 zEye, f32 xAt, f32 yAt, f32 zAt, f32 xUp, f32 yUp, f32 zUp);
void guScaleF(f32 mf[4][4], f32 x, f32 y, f32 z);
void guTranslateF(f32 mf[4][4], f32 x, f32 y, f32 z);
void guMtxCatF(f32 a[4][4], f32 b[4][4], f32 out[4][4]);
void guMtxF2L(f32 mf[4][4], void *m);
void guMtxIdent(void *m);
void panel_destroy_all(void);
void stage_map_save_and_clear_runtime_state(void);

#define EMIT_PAIR(a, b) { \
    CombatDrawCommand *command = gTitleCardDisplayListCursor++; \
    command->first = (a); \
    command->second = (b); \
}

void func_001A2C20(void)
{
    D_80216F8C = func_000f7e5c(*D_801AB850, 60);
    g_state_slot_records[D_80216F8C].unk89 = 9;
    D_80216F70 |= 0x20;
    func_0003fd74(&g_bgm_sound_channel, 300);
}

void func_001A2CA0(u8 red, u8 green, u8 blue, s32 frames)
{
    D_80216BE8 = 0;
    D_80216F74 = 640;
    D_80216F78 = 200;
    D_80216F7C = red;
    D_80216F7D = green;
    D_80216F7E = blue;
    if (frames < 0)
        frames = -frames;
    if (frames > 300)
        frames = 300;
    D_8018F548 = (D_80216F74 - D_8018F548) / frames;
    if (D_80216F74 != D_8018F548 && !D_80216F80) {
        if (D_8018F548 < D_80216F74)
            D_80216F80 = 1;
        else
            D_80216F80 = -1;
    }
    D_80216F84 = (D_80216F78 - D_8018F54C) / frames;
    if (D_80216F78 != D_8018F54C && !D_80216F84) {
        if (D_8018F54C < D_80216F78)
            D_80216F84 = 1;
        else
            D_80216F84 = -1;
    }
    D_80216F88 = ((s8)D_80216F7C - (s8)D_8018F550) / (frames + 10);
    if (D_80216F7C != D_8018F550 && !D_80216F88) {
        if (D_8018F550 < D_80216F7C)
            D_80216F88 = 1;
        else
            D_80216F88 = -1;
    }
    D_80216F89 = ((s8)D_80216F7D - (s8)D_8018F551) / frames;
    if (D_80216F7D != D_8018F551 && !D_80216F89) {
        if (D_8018F551 < D_80216F7D)
            D_80216F89 = 1;
        else
            D_80216F89 = -1;
    }
    D_80216F8A = ((s8)D_80216F7E - (s8)D_8018F552) / frames;
    if (D_80216F7E != D_8018F552 && !D_80216F8A) {
        if (D_8018F552 < D_80216F7E)
            D_80216F8A = 1;
        else
            D_80216F8A = -1;
    }
    D_8018F53C = 1;
}

s32 func_001A2F38(void)
{
    D_8018F548 += D_80216F80;
    if (D_80216F80 >= 0) {
        if (D_8018F548 >= D_80216F74) {
            D_8018F548 = D_80216F74;
            D_80216BE8++;
        }
    } else if (D_8018F548 < D_80216F74) {
        D_8018F548 = D_80216F74;
        D_80216BE8++;
    }
    D_8018F54C += D_80216F84;
    if (D_80216F84 >= 0) {
        if (D_8018F54C >= D_80216F78) {
            D_8018F54C = D_80216F78;
            D_80216BE8++;
        }
    } else if (D_8018F54C < D_80216F78) {
        D_8018F54C = D_80216F78;
        D_80216BE8++;
    }
    D_8018F550 += D_80216F88;
    if (D_80216F88 >= 0) {
        if (D_8018F550 >= D_80216F7C) {
            D_8018F550 = D_80216F7C;
            D_80216BE8++;
        }
    } else if (D_8018F550 < D_80216F7C) {
        D_8018F550 = D_80216F7C;
        D_80216BE8++;
    }
    D_8018F551 += D_80216F89;
    if (D_80216F89 >= 0) {
        if (D_8018F551 >= D_80216F7D) {
            D_8018F551 = D_80216F7D;
            D_80216BE8++;
        }
    } else if (D_8018F551 < D_80216F7D) {
        D_8018F551 = D_80216F7D;
        D_80216BE8++;
    }
    D_8018F552 += D_80216F8A;
    if (D_80216F8A >= 0) {
        if (D_8018F552 >= D_80216F7E) {
            D_8018F552 = D_80216F7E;
            D_80216BE8++;
        }
    } else if (D_8018F552 < D_80216F7E) {
        D_8018F552 = D_80216F7E;
        D_80216BE8++;
    }
    return D_80216BE8 >= 5;
}

void func_001A3180(void)
{
    CamSave *cameras;
    FadeCtx *ctx;

    D_80216BE0 = resource_alloc(sizeof(FadeCtx));
    bzero(D_80216BE0, sizeof(FadeCtx));
    cameras = &D_80216BE0->cs;
    cameras->saved = resource_alloc(sizeof(Camera));
    cameras->cam = (Camera *)D_8018F58C;
    *cameras->saved = *cameras->cam;
    ctx = D_80216BE0;
    ctx->tex.image = boot_command_stream_dispatch(0x0218E9B4, 25, -3, 2);
    ctx->unk18 = 34;
    ctx->unk16 = 0;
    ctx->unk10 = 0;
    ctx->unk12 = 0;
    ctx->unk14 = 0;
    D_80216BE0->unk30 = D_802167E0;
    D_80216BE0->alpha = 255;
    D_80216BE0->unk3C = 1.0f;
    D_80216BE0->unk40 = 1.0f;
    D_80216BE0->unk00 = -45;
    D_80216F70 ^= D_80216F70;
    func_0003FC40(&g_bgm_sound_channel, 11, 10);
    func_001A2CA0(31, 31, 31, 120);
}

void func_001A32CC(void)
{
    CamSave *cameras = &D_80216BE0->cs;
    *cameras->cam = *cameras->saved;
    resource_free(cameras->saved);
    resource_free(D_80216BE0);
    D_80216BE0 = 0;
    D_80216BE4 = 0;
}

s32 func_001A3358(void)
{
    if (!(D_80216F70 & 1))
        return 0;
    {
        float x = D_80216F40 - D_80216EF8 / 100.0f;
        float y = D_80216EF8 / 45.0f;
        if (x < 1.0f)
            x = 1.0f;
        if (y > 1.0f)
            y = 1.0f;
        D_80216BE0->scaleX = x;
        D_80216BE0->scaleY = y;
        D_80216EF8++;
    }
    return 0;
}

s32 func_001A3404(void)
{
    if (!(D_80216F70 & 2))
        return 0;
    {
        float scale;
        if (D_80216EFC >= 120)
            D_80216EFC = 120;
        scale = D_80216F48 - D_80216EFC / 100.0f;
        D_80216BE0->unk3C = scale;
        D_80216BE0->unk40 = scale;
        D_80216EFC++;
    }
    return 0;
}

void func_001A3490(void)
{
    s16 frame = D_80216BE0->unk00;

    func_001A2F38();
    if (frame < 45 || D_80216F00 >= 240)
        D_80216BE0->unk00++;
    else if (++D_80216F00 >= 240) {
        D_80216F8C = func_000f7e5c(*D_801AB850, 60);
        g_state_slot_records[D_80216F8C].unk89 = 9;
        D_80216F70 |= 0x20;
        func_0003fd74(&g_bgm_sound_channel, 300);
    }
    if (frame == 0)
        D_80216F70 |= 3;
    if (frame < 0)
        D_80216BE4 = 2;
    else if (frame < 45)
        D_80216BE4 = 3;
    else
        D_80216BE4 = 4;
    if (D_80216F70 & 0x20) {
        D_80216BE0->unk00++;
        if (frame < 115)
            D_80216BE4 = 5;
        else if (frame < 160)
            D_80216BE4 = 6;
        else if (g_state_slot_records[D_80216F8C].unk97 & 1)
            D_80216BE4 = 1;
    }
    if (D_80216F70 & 1) {
        float x = D_80216F50 - D_80216EF8 / 100.0f;
        float y = D_80216EF8 / 45.0f;
        if (x < 1.0f)
            x = 1.0f;
        if (y > 1.0f)
            y = 1.0f;
        D_80216BE0->scaleX = x;
        D_80216BE0->scaleY = y;
        D_80216EF8++;
    }
    if (D_80216F70 & 2) {
        float scale;
        if (D_80216EFC >= 120)
            D_80216EFC = 120;
        scale = D_80216F58 - D_80216EFC / 100.0f;
        D_80216BE0->unk3C = scale;
        D_80216BE0->unk40 = scale;
        D_80216EFC++;
    }
}

void func_001A3768(void)
{
    CamSave *cameras = &D_80216BE0->cs;
    *cameras->cam = *cameras->saved;
}

static void func_001A37BC(void)
{
    FadeCtx *ctx = D_80216BE0;
    ctx->cs.cam->eye[0] = 160.0f;
    ctx->cs.cam->eye[1] = 120.0f;
    ctx->cs.cam->eye[2] = 60.0f;
    ctx->cs.cam->at[0] = 160.0f;
    ctx->cs.cam->at[1] = 120.0f;
    ctx->cs.cam->at[2] = 0.0f;
    ctx->cs.cam->up[0] = 0.0f;
    ctx->cs.cam->up[1] = 1.0f;
    ctx->cs.cam->up[2] = 0.0f;
    D_800E7A0E = gCardMatrixCount;
    func_000225d0(g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix, -160.0f, 160.0f, -120.0f, 120.0f, 1.0f, 2000.0f, 1.0f);
    EMIT_PAIR(0xDA380007, (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix - 0x80000000);
    D_800C4C24 = ++gCardMatrixCount;
    func_000210c0(g_active_frame_buffers->matrix_slots[D_800C4C24].matrix, ctx->cs.cam->eye[0], ctx->cs.cam->eye[1], ctx->cs.cam->eye[2],
             ctx->cs.cam->at[0], ctx->cs.cam->at[1], ctx->cs.cam->at[2], ctx->cs.cam->up[0], ctx->cs.cam->up[1],
             ctx->cs.cam->up[2]);
    EMIT_PAIR(0xDA380005, (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount++].matrix - 0x80000000);
    EMIT_PAIR(0xDE000000, (u32)D_80216F18);
}

static void func_001A39D0(void)
{
    FadeCtx *ctx = D_80216BE0;
    TexRef *tex = &ctx->tex;
    f32 mf[4][4];
    f32 scale[4][4];
    s16 i;
    if (!(D_80216F70 & 1)) {
        return;
    }
    EMIT_PAIR(0xDE000000, (u32)D_80216BF0);
    EMIT_PAIR(0xFA000000, -1);
    EMIT_PAIR(0xFD100000, (u32)ctx->tex.image);
    EMIT_PAIR(0xE8000000, 0);
    EMIT_PAIR(0xF5000100, 0x07000000);
    EMIT_PAIR(0xE6000000, 0);
    EMIT_PAIR(0xF0000000, 0x073FC000);
    EMIT_PAIR(0xE7000000, 0);
    guScaleF(scale, ctx->scaleX, ctx->scaleY, 0.0f);
    guTranslateF(mf, 160.0f, 120.0f, 0.0f);
    guMtxCatF(scale, mf, mf);
    guMtxF2L(mf, g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix);
    EMIT_PAIR(0xDA380003, (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount++].matrix - 0x80000000);
    for (i = 0; i < 4; i++) {
        EMIT_PAIR(0xFD480087, (u32)tex->image + 0x200);
        EMIT_PAIR(0xF5480A00, 0x07000000);
        EMIT_PAIR(0xE6000000, 0);
        EMIT_PAIR(0xF4000000 | ((((i * 34) << 2) & 0xFFF) << 12), 0x0700007C | ((((i * 34 + 33) << 2) & 0xFFF) << 12));
        EMIT_PAIR(0xE7000000, 0);
        EMIT_PAIR(0xF5480A00, 0);
        EMIT_PAIR(0xF2000000 | ((((i * 34) << 2) & 0xFFF) << 12), ((((i * 34 + 33) << 2) & 0xFFF) << 12) | 0x7C);
        EMIT_PAIR(0xF2000000, 0x0008407C);
        EMIT_PAIR(0xDE000000, (u32)D_80216EE8[i]);
    }
}

static void func_001A3D2C(void)
{
    FadeCtx *ctx = D_80216BE0;
    f32 mf[4][4];
    f32 scale[4][4];
    if (!(D_80216F70 & 2)) {
        return;
    }
    EMIT_PAIR(0xDE000000, (u32)D_80216C70);
    EMIT_PAIR(0xFB000000, 0xFF);
    EMIT_PAIR(0xFD700000, (u32)ctx->unk30);
    EMIT_PAIR(0xF5700000, 0x07014050);
    EMIT_PAIR(0xE6000000, 0);
    EMIT_PAIR(0xF3000000, 0x071FF200);
    EMIT_PAIR(0xE7000000, 0);
    EMIT_PAIR(0xF5680800, 0x00014050);
    EMIT_PAIR(0xF2000000, 0x0007C07C);
    guMtxIdent(g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix);
    EMIT_PAIR(0xDA380003, (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount++].matrix - 0x80000000);
    EMIT_PAIR(0x01004008, (u32)D_80216CF0);
    guScaleF(scale, ctx->unk3C, ctx->unk40, 0.0f);
    guTranslateF(mf, 159.0f, 119.0f, 0.0f);
    guMtxCatF(scale, mf, mf);
    guMtxF2L(mf, g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix);
    EMIT_PAIR(0xDA380003, (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount++].matrix - 0x80000000);
    EMIT_PAIR(0x01004010, (u32)&D_80216CF0[4]);
    EMIT_PAIR(0xDE000000, (u32)D_80216D70);
}

void func_001A4020(void)
{
    func_001A37BC();
    func_001A3D2C();
    func_001A39D0();
}

unsigned char func_001A404C(void)
{
    return D_80216BE4;
}

static inline void func_80214F80_ovl_1A2C20(void)
{
    D_80216F8C = func_000f7e5c(*D_801AB850, 0x3C);
    g_state_slot_records[D_80216F8C].unk89 = 9;
    D_80216F70 |= 0x20;
    func_0003fd74(&g_bgm_sound_channel, 300);
}

static inline void func_8021562C_ovl_1A2C20(void)
{
    CamSave *cs = &D_80216BE0->cs;
    *cs->cam = *cs->saved;
    resource_free((u8 *)cs->saved);
    resource_free((u8 *)D_80216BE0);
    D_80216BE0 = ((void *)0);
    D_80216BE4 = 0;
}

s32 func_001A4058(void)
{
    s32 state;
    s32 ret = 0;
    D_801F365D |= 1;
    state = D_80216BE4;
    if (state == 0) {
        D_8018F590 = 1;
        panel_destroy_all();
        func_001A3180();
    }
    if ((*D_800C4BDC & D_801F0CA0[0]) || (*D_800C4BDC & D_801F0CA0[1])) {
        if (state == 4) {
            func_80214F80_ovl_1A2C20();
        }
    }
    if (state == 1) {
        func_8021562C_ovl_1A2C20();
        ret = -3;
        D_801F0DE0 = 0;
        D_801F0DE8 = 0;
        D_801F365D &= ~1;
        g_state_slot_records[g_scenario_resource_containers[0x29]].unk8B &= ~4;
        stage_map_save_and_clear_runtime_state();
        D_8018F590 = 0;
    } else {
        func_001A3490();
    }
    return ret;
}

static const double D_80216F40 = 1.45;
static const double D_80216F48 = 1.2;
static const double D_80216F50 = 1.45;
static const double D_80216F58 = 1.2;
const double D_80216F60 = 6.283185307179586;
static const u8 sFadePoolPadding[8] = { 0 };
