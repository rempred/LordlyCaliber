#include "common/types.h"
#include "game/boot_command_stream.h"
#include "game/boot_display_frame_buffers.h"
#include "game/ovl04_window_records.h"
#include "game/scenario_fade.h"
#include "game/sound_channel.h"
#include "game/sound_channel_table.h"

extern u16 *D_801AB850;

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

extern SoundChannel g_bgm_sound_channel;
extern s32 D_80216BE8;
extern u8 D_8018F53C;
extern s32 D_8018F548;
extern s32 D_8018F54C;
extern u8 D_8018F550;
extern u8 D_8018F551;
extern u8 D_8018F552;
extern Camera *D_8018F58C;
extern u8 D_802167E0[];
extern s32 D_80216EF8;
extern const double D_80216F40;
extern s32 D_80216EFC;
extern const double D_80216F48;
extern s32 D_80216F00;
extern const double D_80216F50;
extern const double D_80216F58;
extern CombatDrawCommand *gTitleCardDisplayListCursor;

extern u16 gCardMatrixCount;
extern u16 D_800C4C24;
extern u16 D_800E7A0E;
extern u8 D_80216F18[];
extern u8 D_80216BF0[];
extern void *D_80216EE8[];
extern u8 D_80216C70[];
extern u8 D_80216CF0[];
extern u8 D_80216D70[];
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
void memset_00023780(void *buffer, int bytes);
void *resource_free(void *pointer);
void func_000225d0(void *m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);
void func_000210c0(void *m, f32 xEye, f32 yEye, f32 zEye, f32 xAt, f32 yAt, f32 zAt, f32 xUp, f32 yUp, f32 zUp);
void func_00028F60(f32 mf[4][4], f32 x, f32 y, f32 z);
void guTranslateF(f32 mf[4][4], f32 x, f32 y, f32 z);
void guMtxCatF(f32 a[4][4], f32 b[4][4], f32 out[4][4]);
void guMtxF2L(f32 mf[4][4], void *m);
void guMtxIdent(void *m);
void *func_000016C4(void *pointer);
s16 D_801AB0FC(u16 a, s32 b);
void D_800EA7E4(SoundChannel *ch, s32 v);
void D_8017BED4(void);
void D_801C9AA4(void);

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
    memset_00023780(D_80216BE0, sizeof(FadeCtx));
    cameras = &D_80216BE0->cs;
    cameras->saved = resource_alloc(sizeof(Camera));
    cameras->cam = D_8018F58C;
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
    func_800EA6B0(&g_bgm_sound_channel, 11, 10);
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
    func_00028F60(scale, ctx->scaleX, ctx->scaleY, 0.0f);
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
    func_00028F60(scale, ctx->unk3C, ctx->unk40, 0.0f);
    guTranslateF(mf, 159.0f, 119.0f, 0.0f);
    guMtxCatF(scale, mf, mf);
    guMtxF2L(mf, g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix);
    EMIT_PAIR(0xDA380003, (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount++].matrix - 0x80000000);
    EMIT_PAIR(0x01004010, (u32)(D_80216CF0 + 0x40));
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
    return *(unsigned char *)0x80216BE4;
}

static inline void func_80214F80_ovl_1A2C20(void)
{
    D_80216F8C = D_801AB0FC(*D_801AB850, 0x3C);
    g_state_slot_records[D_80216F8C].unk89 = 9;
    D_80216F70 |= 0x20;
    D_800EA7E4(&g_bgm_sound_channel, 300);
}

static inline void func_8021562C_ovl_1A2C20(void)
{
    CamSave *cs = &D_80216BE0->cs;
    *cs->cam = *cs->saved;
    func_000016C4((u8 *)cs->saved);
    func_000016C4((u8 *)D_80216BE0);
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
        D_8017BED4();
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
        D_801C9AA4();
        D_8018F590 = 0;
    } else {
        func_001A3490();
    }
    return ret;
}
