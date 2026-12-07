#include "game/sound_mix_calls.h"
#include "game/sound_loader_calls.h"
#include "common/mus_bank.h"

typedef struct {
    u32 start, end;
} SoundRomRange;
typedef struct {
    s32 volume, pan;
} SoundMix;

extern SoundRomRange D_800EB4F0[];
extern SoundMix D_800EB2E0[];
extern SoundChannel D_800EB150;
extern MusBank D_80104710;
s32 func_00011f08(s32 handle);
s32 func_00011e54(s32 handle, s32 frames);
void func_0001a380(u32 rom_address, u8 *destination, u32 size);
s32 func_000118f0(void *song);
s32 func_0001212c(s32 handle, s32 pan);

static inline void start_channel(SoundChannel *channel, u32 index)
{
    if (&channel->handle == &D_800EB150.handle)
        func_000121f0(&D_80104710);
    channel->handle = func_000118f0(*(u8 **)&channel->unk40[8]);
    /* KMC recomputes this byte offset after reloading the newly stored handle.
     * The mask drops only bits lost when scaling the index on the 32-bit target. */
    func_0001212c(*(volatile s32 *)&channel->handle,
                  D_800EB2E0[index & (~0U / sizeof(SoundMix))].pan);
}

void func_0003fa18(SoundChannel *channel)
{
    s32 index = channel->saved[0] - 1;

    if (func_00011f08(channel->handle))
        func_00011e54(channel->handle, 0);
    func_0001a380(D_800EB4F0[index].start, *(u8 **)&channel->unk40[8],
                  D_800EB4F0[index].end - D_800EB4F0[index].start + 4);
    func_000118c4(2, D_800EB2E0[index].volume);
    start_channel(channel, index);
    *(s32 *)&channel->unk10[0x10] = channel->saved[0];
}
