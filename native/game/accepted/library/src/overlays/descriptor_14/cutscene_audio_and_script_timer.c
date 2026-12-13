/*
 * Descriptor 14 view defaults, sound commands and script time.
 * The VM addresses seven SoundChannel records through cutscene_channels.
 * Index 7 is a command specific selector. Check its handling before using
 * it in a script. Only channels 0 through 2 have pending sound ID bytes
 * in the scene manager. The CutsceneAudioEnvelope is shared across routes.
 *
 * For a timed scene, set the delay with the script timer and the gain ramp
 * with opcode 0xB4. They advance in separate calls. A pending sound can
 * cancel the ramp without changing D_8022A990, the script counter.
 */
#include "common/types.h"
#include "game/cutscene_audio_envelope.h"
#include "game/cutscene_scene.h"
#include "game/effect_presentation_p04.h"
#include "game/sound_channel.h"
#include "game/sound_channel_services.h"
#include "game/sound_channel_table.h"
#include "game/sound_mix_calls.h"

typedef float f32;

/* The gain lookup reads the first word of each eight byte entry. */
typedef struct AudioGainEntry {
    s32 gain;
    u8 unk04[4];
} AudioGainEntry;

/* The request loop uses three slots beginning at field_1CB2. */
typedef struct CutscenePendingAudio {
    u8 unk00[0x1CB2];
    u8 requests[3];
} CutscenePendingAudio;

extern s32 D_8022A990;
extern u8 D_8018FC19;
extern s32 D_8022A720;
extern s32 D_8022A734;
extern s32 D_8022A738;
extern s32 D_8022A73C;
extern s32 D_8022A740;
extern s32 D_8022A744;
extern s32 D_8022A748;
extern s32 D_8022A778;
extern s32 D_8022A78C;
extern s32 D_8022A790;
extern s32 D_8022A794;
extern s32 D_8022A798;
extern s32 D_8022A79C;
extern s32 D_8022A7A0;
extern s16 D_8022A994;
extern SoundChannel D_800EB0B0;
extern AudioGainEntry D_800EB2E0[];
extern SoundChannel D_800EB100, D_800EB150, D_800EB1A0;
extern SoundChannel D_800EB1F0, D_800EB240, D_800EB290;

/* Only indices 0 through 6 address this table. The callers supply the index unchecked. */
static SoundChannel *cutscene_channels[] = {
    &D_800EB0B0, &D_800EB100, &D_800EB150, &D_800EB1A0,
    &D_800EB1F0, &D_800EB240, &D_800EB290
};
static CutsceneAudioEnvelope *audio_envelope = 0;

s32 func_00284288(void);
s32 func_00011f08(s32 handle);
void D_800EA6C8(SoundChannel *channel);
void D_800EA714(void);
void D_801C5938(void *channel, s32 sound_id);
void D_800EA838(SoundChannel *p, s32 gain);
void D_800EA884(SoundChannel *p, s32 gain);
void *func_00070F30(u32 size);
void bzero(void *memory, s32 size);
void *func_000016C4(void *p);
void *resource_free(void *memory);
s32 D_8016FEF4(s16 flag);
void D_800EA7E4(SoundChannel *channel, s32 gain);

/* === Initial views and script entry === */
/*
 * In scene mode zero aim both views at the origin with a field of view
 * of 38. In every mode clear the timer before the first interpreter pass.
 */
void cutscene_init_views_and_run_script(void) {
    if (!D_8018FC19) {
        /* DispatchView places eye at +0x14 and the target at +0x20 in each view. */
        D_8022A740 = 0;
        D_8022A744 = 0;
        D_8022A748 = 0;
        D_8022A738 = 0;
        D_8022A73C = 0;
        D_8022A798 = 0;
        D_8022A79C = 0;
        D_8022A7A0 = 0;
        D_8022A78C = 0;
        D_8022A790 = 0;
        /* The first eye is on the X axis and the second on the Z axis. */
        *(f32 *)&D_8022A734 = 360.0f;
        *(f32 *)&D_8022A720 = 38.0f;
        *(f32 *)&D_8022A794 = 360.0f;
        *(f32 *)&D_8022A778 = 38.0f;
    }
    D_8022A990 = 0;
    func_00284288();
}

/* === Sound requests === */
/*
 * Opcode 0x6E takes channel, command and sound ID. Command 0 may defer
 * a replacement on a busy channel. Command 1 ignores sound_id.
 * Other commands route channel 5 separately and pass 10 as the final
 * argument for each other indexed channel.
 */
void cutscene_sound_handle_request(s32 channel_index, s32 command, s32 sound_id)
{
    /* Selector 7 accepts only command 1 and calls the shared service once. */
    if (channel_index == 7) {
        if (command == 1) {
            D_800EA714();
        }
        return;
    }

    if (command == 0) {
        /* The handle count is zero for a null handle or no matching sound channels. */
        if (channel_index < 3 && func_00011f08(cutscene_channels[channel_index]->handle) != 0) {
            /*
             * One byte per channel at +0x1CB2. A newer ID overwrites the pending
             * one. A low byte of zero leaves nothing for the update loop to issue.
             */
            ((CutscenePendingAudio *)g_cutscene_scene_manager)->requests[channel_index] = sound_id;
            D_800EA6C8(cutscene_channels[channel_index]);
            return;
        }
        /* Resource ID zero selects the immediate call with a fade argument of 5. */
        if (D_8022A994 == 0) {
            D_800EA6B0(cutscene_channels[channel_index], sound_id, 5);
            return;
        }
        D_801C5938(cutscene_channels[channel_index], sound_id);
        return;
    }

    if (command == 1) {
        D_800EA6C8(cutscene_channels[channel_index]);
        return;
    }

    if (channel_index != 5) {
        D_800EA6B0(cutscene_channels[channel_index], sound_id, 0xA);
        return;
    }

    D_800EA604(cutscene_channels[5], sound_id);
}

/*
 * Opcode 0x6F sends gain to an indexed channel. Selector 7 instead
 * passes the first channel to D_800EA838 once.
 */
void func_002831E0(s32 channel_index, s32 gain) {
    if (channel_index == 7) {
        D_800EA838(&D_800EB0B0, gain);
    } else {
        D_800EA884(cutscene_channels[channel_index], gain);
    }
}

/* === Shared gain envelope === */
/*
 * Opcode 0xB4 starts or retargets a ramp. Only a new envelope uses
 * gainIndex or precomputes an initial gain. Reusing the allocation keeps
 * the last gain, even after the previous countdown reached zero.
 * The stored step, remaining time, gain and route are signed halfwords.
 */
void cutscene_audio_envelope_start(s32 route, s32 gainIndex, s32 step, s32 duration) {
    /* Integer division truncates toward zero. Both 1 and -1 give a stationary ramp. */
    s32 halfStep = step / 2;

    if (audio_envelope == 0) {
        /* Retail passes 4 to both calls before writing the four halfwords. */
        audio_envelope = func_00070F30(4);
        bzero(audio_envelope, 4);
        /* Routes 2 through 6 start at full gain. All others, including 7, use the table. */
        if ((u32)route - 2U < 5U) {
            audio_envelope->gain = 0x7FFF;
        } else {
            audio_envelope->gain = D_800EB2E0[gainIndex].gain;
        }
        /* For a rising ramp, back up by the intended total increase before the first tick. */
        if (step > 0) {
            /* The gain adjustment wraps before being stored in a halfword. */
            audio_envelope->gain =
                (u16)audio_envelope->gain - (u32)halfStep * (u32)duration;
        }
    }
    /* Retargeting replaces the step and countdown without applying the initial offset again. */
    audio_envelope->step = halfStep;
    audio_envelope->remaining = duration;
    audio_envelope->route = route;
}

/* Discard the envelope and restore only output mask 1 to full gain. */
void cutscene_audio_envelope_clear(void) {
    func_000016C4(audio_envelope);
    audio_envelope = 0;
    func_000118c4(1, 0x7FFF);
}

/*
 * Process waiting sounds in channel order, then advance any surviving
 * ramp once. A channel becomes eligible when its handle count reaches zero.
 * The envelope can still advance when there is no scene manager.
 */
void cutscene_audio_envelope_update(void) {
    /* Reusing the loop index's register for the unclamped gain matches retail. */
    s32 indexOrGain;
    SoundChannel **context;
    CutsceneAudioEnvelope *toFree;
    CutsceneAudioEnvelope *envelope;
    CutsceneAudioEnvelope *output;
    s16 remaining;
    s32 route;

    if (g_cutscene_scene_manager != 0) {
        indexOrGain = 0;
        context = cutscene_channels;
        do {
            if (((CutscenePendingAudio *)g_cutscene_scene_manager)->requests[indexOrGain] != 0 &&
                func_00011f08((*context)->handle) == 0) {
                /*
                 * Forward the pending byte to the separate sound request table,
                 * where -1 marks an empty word. Restore mask 2 for every handoff.
                 */
                func_00208DC8(*context, ((CutscenePendingAudio *)g_cutscene_scene_manager)->requests[indexOrGain]);
                func_000118c4(2, 0x7FFF);
                toFree = audio_envelope;
                /* Cancel even a completed envelope. Only this branch also restores mask 1. */
                if (toFree != 0) {
                    resource_free(toFree);
                    audio_envelope = 0;
                    func_000118c4(1, 0x7FFF);
                }
                ((CutscenePendingAudio *)g_cutscene_scene_manager)->requests[indexOrGain] = 0;
            }
            indexOrGain++;
            context++;
        } while (indexOrGain < 3);
    }

    envelope = audio_envelope;
    if (envelope != 0) {
        remaining = envelope->remaining;
        /* A nonpositive countdown holds the allocation without sending another gain. */
        if (remaining > 0) {
            /*
             * Add in word precision and clamp to 0 through 32767 before storing.
             * For route 2, step 512 and duration 4, a fresh ramp starts at 31743
             * and emits 31999, 32255, 32511 and 32767.
             */
            indexOrGain = envelope->gain + envelope->step;
            envelope->remaining = remaining - 1;
            if (indexOrGain < 0) {
                envelope->gain = 0;
            } else if (indexOrGain > 0x7FFF) {
                envelope->gain = 0x7FFF;
            } else {
                envelope->gain = indexOrGain;
            }

            output = audio_envelope;
            route = output->route;
            /* Mask 1 writes 0x800B181C and mask 2 writes 0x800B181E. Route 7 writes both. */
            if (route == 7) {
                func_000118c4(3, output->gain);
            } else if (route >= 2) {
                func_000118c4(1, output->gain);
            } else {
                func_000118c4(2, output->gain);
            }
        }
    }
}

/* === Channel parameters === */
/*
 * Opcode 0x70 applies gain to one channel or all seven. Skip the entire
 * operation only if the service queried with 0xB5 returns exactly 1.
 */
void cutscene_sound_apply_gated_channel_command(s32 channel_index, s32 gain) {
    s32 index;
    s32 end;
    index = 0;
    if (D_8016FEF4(0xB5) == 1) {
        return;
    }
    if (channel_index == 7) {
        end = 7;
    } else {
        index = channel_index;
        end = channel_index + 1;
    }
    for (; index < end; index++) {
        D_800EA7E4(cutscene_channels[index], gain);
    }
}

/*
 * Opcode 0x71 sends up to three parameters per channel in order. Use 7
 * for all channels and -1 independently for each parameter to omit.
 */
void cutscene_sound_set_channel_params(s32 channel_index, s32 first, s32 second, s32 scaled_value) {
    s32 index = 0;
    s32 end;
    if (channel_index == 7) {
        end = 7;
    } else {
        index = channel_index;
        end = channel_index + 1;
    }
    for (; index < end; index++) {
        if (first != -1) {
            D_800EA86C(cutscene_channels[index], first);
        }
        if (second != -1) {
            D_800EA89C(cutscene_channels[index], second);
        }
        /* Test the original word before dividing. For example, -2 sends zero. */
        if (scaled_value != -1) {
            D_800EA8B4(cutscene_channels[index], scaled_value / 128);
        }
    }
}

/* Empty hook with no effect on either the envelope or the script timer. */
void func_0028364C(void)
{
}

/* === Script timer === */
/*
 * Opcode 0x01 starts elapsed time at zero. Starting again during a wait
 * resets the count, so place this command before a repeating poll.
 */
void cutscene_script_timer_start(void)
{
    *(int *)0x8022A990 = 1;
}

/*
 * Advance counters 1 through 0x0FFFFFFE. The unsigned test excludes zero
 * and leaves the last reachable value, 0x0FFFFFFF, unchanged.
 */
void cutscene_script_timer_tick(void) {
    if ((u32)(D_8022A990 - 1) < 0xFFFFFFE) {
        D_8022A990++;
    }
}

/*
 * Opcodes 0x0E and 0xB5 compare this result. An inactive timer gives -1.
 * On a 0x8000 press, 0xB5 first writes the comparison target plus one.
 */
int cutscene_script_timer_get_elapsed(void)
{
    return *(int *)0x8022A990 - 1;
}

/* Opcode 0x02 writes the inactive value. Ticks alone cannot restart it. */
void cutscene_script_timer_clear(void)
{
    *(int *)0x8022A990 = 0;
}
