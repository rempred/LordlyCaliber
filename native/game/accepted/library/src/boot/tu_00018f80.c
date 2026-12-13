#include "common/mus_synth.h"

typedef struct {
    u32 w0;
    u32 w1;
} Acmd;

extern AlGlobalsLike *D_800A9E54;

void func_000161a0(void *effect, void *config, void *heap);

void *func_00018f80(s16 bus, ALSynConfig *config, void *heap) {
    func_000161a0(&D_800A9E54->unk34->arr[bus], config, heap);
    return (void *)D_800A9E54->unk34->arr[bus];
}

Acmd *func_00018fd0(s32 sampleOffset, Acmd *commands) {
    Acmd *cursor = commands;
    Acmd *(*handler)(s32, Acmd *);
    {
        Acmd *packet = cursor++;
        packet->w0 = 0x020004E0;
        packet->w1 = 0x2E0;
    }
    handler = D_800A9E54->mainBus->handler;
    cursor = handler(sampleOffset, cursor);
    {
        Acmd *packet = cursor++;
        packet->w0 = 0x0C007FFF;
        packet->w1 = 0x07C004E0;
    }
    {
        Acmd *packet = cursor++;
        packet->w0 = 0x0C007FFF;
        packet->w1 = 0x09300650;
    }
    return cursor;
}
