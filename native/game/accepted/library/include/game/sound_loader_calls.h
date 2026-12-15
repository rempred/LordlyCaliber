#ifndef OB64_GAME_SOUND_LOADER_CALLS_H
#define OB64_GAME_SOUND_LOADER_CALLS_H

#include "common/types.h"
#include "game/sound_channel.h"

void func_0003f674(SoundChannel *channel);
void func_0003f758(SoundChannel *channel);
void func_0003f974(SoundChannel *channel);
void func_0003fa18(SoundChannel *channel);
void func_0003faf8(SoundChannel *channel);
void func_0003F94C(SoundChannel *channel);
s32 func_0003feb4(SoundChannel *channel, s32 command, u16 value, s32 priority);
void func_0003ff4c(u8 command, u8 channel, u16 value, u16 priority, u8 flags);

#endif
