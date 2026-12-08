#include "game/sound_loader_calls.h"
extern SoundChannel g_bgm_sound_channel[];
s32 func_00011f08(s32 h);
s32 func_00011e54(s32 h, s32 a);
void func_0003f974(SoundChannel *ch) {
    if (!func_00011f08(ch->handle)) {
        g_bgm_sound_channel[0].unk38 = 0;
        func_0003fa18(ch);
        return;
    }
    if (ch->unk38 == 0) {
        if (ch->saved[2] != 0) {
            func_00011e54(ch->handle, ch->saved[2]);
            (*(s32 *)((u8 *)(ch) + (0x3C))) = ch->saved[2] + 3;
        } else {
            func_00011e54(ch->handle, 1);
            (*(s32 *)((u8 *)(ch) + (0x3C))) = 3;
        }
        ch->unk38 = 2;
        (*(s32 *)((u8 *)(ch) + (0x40))) = ch->saved[0];
    } else {
        (*(s32 *)((u8 *)(ch) + (0x40))) = ch->saved[0];
    }
}
