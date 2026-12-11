#include "common/mus_synth.h"
#include "common/mus_voice.h"

extern AlGlobalsLike *D_800A9E54;

s32 func_00018568(N_PVoice **out, s16 priority)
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
