#include "common/types.h"
#include "game/sound_channel_table.h"
#include "game/sound_channel.h"
#include "game/sound_channel_services.h"

typedef struct {
    u8 pad_0000[0x1CB2];
    s8 pending_requests[3];
} CutscenePendingAudio;

extern CutscenePendingAudio *g_cutscene_scene_manager;
extern s16 D_8022A994;

s32 func_00011f08(s32 handle);
void D_800EA6C8(SoundChannel *channel);
void D_800EA714(void);
void D_801C5938(void *channel, s32 sound_id);

void cutscene_sound_handle_request(s32 channel_index, s32 command, s32 sound_id)
{
    if (channel_index == 7) {
        if (command == 1) {
            D_800EA714();
        }
        return;
    }

    if (command == 0) {
        if (channel_index < 3 && func_00011f08(D_8022A8A8[channel_index]->handle) != 0) {
            g_cutscene_scene_manager->pending_requests[channel_index] = sound_id;
            D_800EA6C8(D_8022A8A8[channel_index]);
            return;
        }
        if (D_8022A994 == 0) {
            D_800EA6B0(D_8022A8A8[channel_index], sound_id, 5);
            return;
        }
        D_801C5938(D_8022A8A8[channel_index], sound_id);
        return;
    }

    if (command == 1) {
        D_800EA6C8(D_8022A8A8[channel_index]);
        return;
    }

    if (channel_index != 5) {
        D_800EA6B0(D_8022A8A8[channel_index], sound_id, 0xA);
        return;
    }

    D_800EA604(D_8022A8BC, sound_id);
}
