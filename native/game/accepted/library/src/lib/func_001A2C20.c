#include "common/types.h"
#include "game/sound_channel.h"
#include "game/ovl04_window_records.h"

extern u16 *D_801AB850;
extern s16 D_80216F8C;
extern u16 D_80216F70;
extern SoundChannel g_bgm_sound_channel;
s32 func_000f7e5c(s32 index, u8 kind);
void func_0003fd74(SoundChannel *channel, s32 value);

void func_001A2C20(void)
{
    D_80216F8C = func_000f7e5c(*D_801AB850, 60);
    g_state_slot_records[D_80216F8C].unk89 = 9;
    D_80216F70 |= 0x20;
    func_0003fd74(&g_bgm_sound_channel, 300);
}
