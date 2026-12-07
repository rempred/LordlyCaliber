#include "game/sound_loader_calls.h"
static void func_0003FDC8(SoundChannel *ch, s32 param);
void func_0003fd74(SoundChannel *ch, s32 v) {
    if (!D_800EA924(ch, 2, v, 0x4000)) {
        ch->command = 5;
        ch->param = v;
        ch->pending = 1;
    }
}
static void func_0003FDC8(SoundChannel *ch, s32 param) {
    ch->command = 2;
    ch->param = param;
    ch->pending = 1;
}
