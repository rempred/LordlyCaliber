#include "common/mus_effect.h"
#include "common/mus_synth.h"
#include "common/mus_voice.h"

typedef struct {
    s16 priority;
    s16 fxBus;
    u8 unityPitch;
} ALVoiceConfig;

extern AlGlobalsLike *D_800A9E54;

ALParam *func_00018da8(void);
s32 func_00016c38(void *filter, s32 paramID, void *param);

static s32 func_00018568(N_PVoice **out, s16 priority);

s32 func_00018450(N_ALVoice *voice, ALVoiceConfig *config)
{
    N_PVoice *pvoice = 0;
    ALParam *update;
    s32 stolen;

    voice->priority = config->priority;
    voice->unityPitch = config->unityPitch;
    voice->table = 0;
    voice->fxBus = config->fxBus;
    voice->state = 0;
    voice->pvoice = 0;
    stolen = func_00018568(&pvoice, config->priority);
    if (pvoice) {
        if (stolen) {
            pvoice->offset = 552;
            ((N_ALVoice *)pvoice->vvoice)->pvoice = 0;
            pvoice->vvoice = voice;
            voice->pvoice = pvoice;
            update = func_00018da8();
            update->delta = D_800A9E54->paramSamples;
            update->type = 11;
            update->data.i = 0;
            update->moredata.i = 552 - 184;
            func_00016c38(voice->pvoice, 3, update);
            update = func_00018da8();
            if (update) {
                update->delta = D_800A9E54->paramSamples + pvoice->offset;
                update->type = 15;
                update->next = 0;
                func_00016c38(voice->pvoice, 3, update);
            }
        } else {
            pvoice->offset = 0;
            pvoice->vvoice = voice;
            voice->pvoice = pvoice;
        }
    }
    return pvoice != 0;
}

static s32 func_00018568(N_PVoice **out, s16 priority)
{
    N_PVoice *voice;
    s32 stolen = 0;

    voice = (N_PVoice *)D_800A9E54->pLameList.next;
    if (voice == 0) {
        voice = (N_PVoice *)D_800A9E54->pFreeList.next;
    }
    if (voice) {
        *out = voice;
        list_unlink(&voice->node);
        list_insert_head(&voice->node, &D_800A9E54->pAllocList);
    } else {
        for (voice = (N_PVoice *)D_800A9E54->pAllocList.next;
             voice != 0; voice = (N_PVoice *)voice->node.next) {
            N_ALVoice *owner = voice->vvoice;
            if (priority >= owner->priority && voice->offset == 0) {
                *out = voice;
                priority = ((N_ALVoice *)voice->vvoice)->priority;
                stolen = 1;
            }
        }
    }
    return stolen;
}
