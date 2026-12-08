#include "game/scenario_fade.h"

#include "game/boot_command_stream.h"
#include "game/sound_channel_table.h"

extern Camera *D_8018F58C;
extern u8 D_802167E0[];
extern SoundChannel g_bgm_sound_channel;
void *resource_alloc(u32 bytes);
void memset_00023780(void *buffer, int bytes);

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
