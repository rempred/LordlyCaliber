#include "common/mus_channel.h"
#include "common/mus_bank.h"

extern s32 D_800B1814;
extern void *D_800B1828;
extern MusBank *D_800B182C;

void func_00013b38(MusChannel *channel)
{
    u32 saved_c9 = channel->unkC9;
    u8 *byte = (u8 *)channel;
    u32 byte_count;
    s16 interval;

    channel->unk04 = 0;
    byte_count = 0;
    do {
        *byte++ = 0;
    } while (++byte_count < sizeof(*channel));
    channel->unkCC = 0xFF;
    channel->unkBE = 0xFF;
    interval = 0x6000 / D_800B1814;
    channel->unkD3 = 0x7F;
    channel->unkBC = 0x7F;
    channel->unkC1 = 0x7F;
    channel->unkA0 = 0xFFFF;
    channel->unkBD = 0x40;
    channel->unkBF = 1;
    channel->unkC7 = 0xFF;
    channel->unkC2 = 0x7F;
    channel->unkC6 = 1;
    channel->unkC8 = 15;
    channel->unk9A = 1;
    channel->unkA2 = 1;
    channel->unkA4 = 1;
    channel->unk10 = -1;
    channel->unk9E = 0x80;
    channel->unkB0 = 0x80;
    channel->unk98 = 0x80;
    channel->unk28 = 99.9f;
    channel->unk6C = 0.03125f;
    channel->unk58 = 1.0f;
    channel->unk5C = 1.0f / 255.0f;
    channel->unk60 = 1.0f / 15.0f;
    channel->unkA8 = interval;
    channel->unk9C = interval;
    channel->unk7C = (s32)(D_800B1828 ? D_800B1828 : D_800B182C);
    channel->unkC9 = saved_c9;
}
