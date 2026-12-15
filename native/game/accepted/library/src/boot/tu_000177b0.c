#include "common/mus_voice.h"

typedef struct {
    u32 w0, w1;
} Acmd;

extern const double D_800AE5A0;

Acmd *func_00017090(N_PVoice *voice, s16 *offset, s32 samples, Acmd *commands);
u32 os_virtual_to_physical(void *address);
void func_000174d8(void *filter, s32 paramID, void *param);

Acmd *func_000177b0(N_PVoice *voice, s16 *output, Acmd *commands)
{
    Acmd *packet;
    s16 offset = 0x170;
    s32 samples;
    u16 encoded_pitch;
    float total, pitch;
    if (voice->rs_upitch) {
        commands = func_00017090(voice, &offset, 184, commands);
        packet = commands++;
        packet->w0 = 0x0A000000 | (offset & 0xFFFFFF);
        packet->w1 = ((u32)(u16)*output << 16) | 0x170;
    } else {
        if (voice->rs_ratio > D_800AE5A0) {
            voice->rs_ratio = 1.99996f;
        }
        pitch = (s32)(voice->rs_ratio * 32768.0f) / 32768.0f;
        total = voice->rs_delta + pitch * 184.0f;
        samples = (s32)total;
        voice->rs_ratio = pitch;
        voice->rs_delta = total - samples;
        commands = func_00017090(voice, &offset, samples, commands);
        encoded_pitch = (u16)(s32)(voice->rs_ratio * 32768.0f);
        packet = commands++;
        packet->w0 = 0x05000000 | (os_virtual_to_physical(voice->rs_state) & 0xFFFFFF);
        packet->w1 = ((u32)voice->rs_first << 30) | ((u32)encoded_pitch << 14) | ((offset & 0xFFF) << 2);
        voice->rs_first = 0;
    }
    return commands;
}

s32 func_0001796c(void *filter, s32 paramID, void *param)
{
    func_000174d8(filter, paramID, param);
    return 0;
}
