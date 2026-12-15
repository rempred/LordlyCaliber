#ifndef OB64_GAME_SOUND_CHANNEL_TABLE_H
#define OB64_GAME_SOUND_CHANNEL_TABLE_H
#include "common/types.h"
#include "game/sound_channel.h"

/* Descriptor 14's seven resident channel addresses, in their original order. */
extern SoundChannel *D_8022A8A8[7];
/* Existing alias for the sixth slot of that pointer table. */
extern SoundChannel *D_8022A8BC;

void func_0003FC40(SoundChannel *channel, s32 id, s32 fade);
void func_0003FDFC(SoundChannel *channel, s32 param);
void func_0003FE2C(SoundChannel *channel, s32 param);
void func_0003FE44(SoundChannel *channel, s32 param);
#endif
