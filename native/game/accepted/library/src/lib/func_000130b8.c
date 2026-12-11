#include "common/mus_channel.h"
#include "common/mus_voice.h"

extern const double D_800AE420, D_800AE428;
float sin_cos_approx(float value);
void func_00018780(N_ALVoice *voice, f32 pitch);

void func_000130b8(MusChannel *channel, s32 voice, f32 offset)
{
    f32 pitch = channel->unk2C;
    if (channel->porta != 0) {
        if (channel->porta >= channel->unkAA) {
            pitch = channel->unk4C + ((pitch - channel->unk4C) / channel->porta) * channel->unkAA;
        }
        channel->unk50 = pitch;
    }
    pitch += offset + channel->unk24;
    if (pitch != channel->unk28) {
        channel->unk28 = pitch;
        pitch = sin_cos_approx((float)(pitch * D_800AE420));
        if (pitch > D_800AE428) {
            pitch = 2.0f;
            channel->unkBB = 0;
        }
        func_00018780(&D_800B1808[voice], pitch);
    }
}
