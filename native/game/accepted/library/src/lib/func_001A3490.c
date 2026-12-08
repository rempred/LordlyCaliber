#include "game/scenario_fade.h"
#include "game/sound_channel.h"
#include "game/ovl04_window_records.h"

extern u16 *D_801AB850;
extern s16 D_80216F8C;
extern u16 D_80216F70;
extern SoundChannel g_bgm_sound_channel;
s32 func_000f7e5c(s32 index, u8 kind);
void func_0003fd74(SoundChannel *channel, s32 value);

extern s32 D_80216F00;
extern s32 D_80216EF8, D_80216EFC;
extern const double D_80216F50, D_80216F58;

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
