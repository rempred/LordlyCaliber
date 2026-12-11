#include "common/mus_channel.h"

extern const double D_800AE430;

void func_00013664(MusChannel *channel)
{
    s32 single_tick;
    u16 wait_count;
    s32 elapsed;
    u8 *pitch_cursor;
    u8 *delay_cursor;
    u8 *long_delay_cursor;
    u8 opcode_byte;
    s32 high_bits;

    double center = D_800AE430;
    single_tick = 1;
    while (1) {
        elapsed = channel->unk18 + 0x100;
        wait_count = channel->unkA4 - 1;
        channel->unk18 = elapsed;
        channel->unkA4 = wait_count;
        if ((u16)wait_count == 0) {
            pitch_cursor = channel->ppitchbend;
            channel->ppitchbend = pitch_cursor + 1;
            opcode_byte = *pitch_cursor;
            if ((u32)opcode_byte >= 0x80) {
                channel->unk70 = (float)(opcode_byte & 0x7F) - center;
                channel->unk24 = channel->unk70 * channel->unk6C;
                delay_cursor = channel->ppitchbend;
                channel->ppitchbend = delay_cursor + 1;
                opcode_byte = *delay_cursor;
                if ((u32)opcode_byte >= 0x80) {
                    high_bits = (opcode_byte & 0x7F) << 8;
                    channel->unkA4 = high_bits;
                    long_delay_cursor = channel->ppitchbend;
                    channel->ppitchbend = long_delay_cursor + 1;
                    opcode_byte = *long_delay_cursor;
                    high_bits = high_bits + 2;
                    channel->unkA4 = opcode_byte + high_bits;
                } else {
                    channel->unkA4 = opcode_byte + 2;
                }
            } else {
                channel->unk70 = (float)opcode_byte - center;
                channel->unk24 = channel->unk70 * channel->unk6C;
                channel->unkA4 = single_tick;
            }
        }
        if (channel->unk18 - channel->unk0C >= 0) {
            return;
        }
    }
}
