#include "game/sound_loader_calls.h"
void func_0003fc58(SoundChannel *ch) {
    if (!D_800EA924(ch, 2, 0, 0x4000)) {
        ch->command = 5;
        ch->param = 4;
        ch->pending = 1;
    }
}
