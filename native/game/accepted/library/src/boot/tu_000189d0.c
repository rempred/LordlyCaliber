#include "common/mus_effect.h"
#include "common/mus_synth.h"
#include "common/mus_voice.h"

typedef struct {
    u32 w0;
    u32 w1;
} Acmd;

typedef struct ALPlayer_s {
    struct ALPlayer_s *next;
    void *clientData;
    s32 (*handler)(void *);
    s32 callTime;
    s32 samplesLeft;
} ALPlayer;

extern AlGlobalsLike *D_800A9E54;
extern const double D_DBL_800AE5F0;
extern const double D_DBL_800AE5F8;
extern const double D_800AE600;
extern const double D_800AE608;

void *bump_alloc(void *file, s32 line, void *heap, s32 num, s32 size);
Acmd *func_00017990(s32 sampleOffset, Acmd *p);
Acmd *func_00016100(s32 sampleOffset, Acmd *p);
Acmd *func_00018f30(s32 sampleOffset, Acmd *p);

static void func_00018dec(void);
static int func_00018e84(int time);

void func_000189d0(ALSynConfig *config)
{
    s32 i;
    N_PVoice *voice;
    N_PVoice *voices;
    MusParam *params;
    void *heap = config->heap;
    D_800A9E54->head = 0;
    D_800A9E54->numPVoices = config->maxPVoices;
    D_800A9E54->curSamples = 0;
    D_800A9E54->paramSamples = 0;
    D_800A9E54->outputRate = config->outputRate;
    D_800A9E54->maxOutSamples = 184;
    D_800A9E54->dma = config->dmaproc;
    D_800A9E54->sv_dramout = 0;
    D_800A9E54->sv_first = 1;
    D_800A9E54->unk34 = bump_alloc(0, 0, heap, 1, 0x44);
    D_800A9E54->unk34->sourceCount = 0;
    D_800A9E54->unk34->maxSources = config->maxPVoices;
    D_800A9E54->unk34->sources = bump_alloc(0, 0, heap, config->maxPVoices, 4);
    D_800A9E54->mainBus = bump_alloc(0, 0, heap, 1, 0x14);
    if (config->fxType != 0) {
        D_800A9E54->unk34->unk20 = func_00018f80(0, config, heap);
        D_800A9E54->mainBus->handler = func_00017990;
    } else {
        D_800A9E54->mainBus->handler = func_00016100;
    }
    D_800A9E54->pFreeList.next = 0;
    D_800A9E54->pFreeList.prev = 0;
    D_800A9E54->pLameList.next = 0;
    D_800A9E54->pLameList.prev = 0;
    D_800A9E54->pAllocList.next = 0;
    D_800A9E54->pAllocList.prev = 0;
    voices = bump_alloc(0, 0, heap, config->maxPVoices, sizeof(N_PVoice));
    for (i = 0; i < config->maxPVoices; i++) {
        voice = &voices[i];
        list_insert_head(&voice->node, &D_800A9E54->pFreeList);
        voice->vvoice = 0;
        func_0001658c(voice, D_800A9E54->dma, heap);
        D_800A9E54->unk34->sources[D_800A9E54->unk34->sourceCount++] = voice;
    }
    params = bump_alloc(0, 0, heap, config->maxUpdates, sizeof(*params));
    D_800A9E54->paramList = 0;
    for (i = 0; i < config->maxUpdates; i++) {
        params[i].next = D_800A9E54->paramList;
        D_800A9E54->paramList = &params[i];
    }
    D_800A9E54->heap = heap;
}

Acmd *func_00018c40(Acmd *cmdList, s32 *cmdLen, s16 *outBuf, s32 outLen)
{
    ALPlayer *client;
    Acmd *command_end = cmdList;
    s32 chunk_samples;
    s16 *output = outBuf;
    if (D_800A9E54->head == 0) {
        *cmdLen = 0;
        return cmdList;
    }
    client = D_800A9E54->head;
    while (client->samplesLeft - D_800A9E54->curSamples < outLen) {
        D_800A9E54->paramSamples = client->samplesLeft & ~0xF;
        client->samplesLeft += func_00018e84((*client->handler)(client));
    }
    D_800A9E54->paramSamples &= ~0xF;
    while (outLen > 0) {
        chunk_samples = D_800A9E54->maxOutSamples < outLen ? D_800A9E54->maxOutSamples : outLen;
        D_800A9E54->sv_dramout = (s32)output;
        command_end = func_00018f30(D_800A9E54->curSamples, command_end);
        outLen -= chunk_samples;
        output += chunk_samples << 1;
        D_800A9E54->curSamples += chunk_samples;
    }
    *cmdLen = (s32)(command_end - cmdList);
    func_00018dec();
    return command_end;
}

ALParam *func_00018da8(void)
{
    MusParam *update = 0;
    if (D_800A9E54->paramList) {
        update = D_800A9E54->paramList;
        D_800A9E54->paramList = D_800A9E54->paramList->next;
        update->next = 0;
    }
    return (ALParam *)update;
}

void func_00018dd4(int *node)
{
    AlGlobalsLike *pool = D_800A9E54;
    MusParam *update = (MusParam *)node;

    update->next = pool->paramList;
    pool->paramList = update;
}

static void func_00018dec(void)
{
    ALLink *node;
    while ((node = D_800A9E54->pLameList.next) != 0) {
        list_unlink(node);
        list_insert_head(node, &D_800A9E54->pFreeList);
    }
}

void func_00018e4c(N_PVoice *pvoice)
{
    list_unlink(&pvoice->node);
    list_insert_head(&pvoice->node, &D_800A9E54->pLameList);
}

static int func_00018e84(int time)
{
    AlGlobalsLike *synth = D_800A9E54;
    float samples = (float)time * synth->outputRate;
    return (int)(float)(samples / D_DBL_800AE5F0 + D_DBL_800AE5F8);
}

s32 func_00018ed4(s32 time)
{
    float samples = (float)time * D_800A9E54->outputRate;
    return (s32)(float)(samples / D_800AE600 + D_800AE608) & ~15;
}
