/* Per-effect sound ownership. Retail sound and voice scheduling stay native.
 * Compiled with sound-parts.c, which owns the two audio queues. */
extern int (*g_func_0024BCE8_callbacks[])(u8);
extern void func_0024E9BC(int, int, int);
extern void func_00208DC8(int, int);
void lc_original_edit_sound(int, int, int);
void lc_original_edit_sound_request(int, int);
void lc_original_edit_audio_init(void);
void lc_original_edit_audio_free(void);

static int has_audio(EffectHeader *p) {
    return p && p->signature == 0x4c434658 && p->version == 0x30303033;
}
EffectHeader *lc_audio_base(EffectHeader *p) {
    return has_audio(p) ? (EffectHeader *)((u8 *)p + p->data.offsets.visual) : p;
}
static EffectAudio *audio(int owner) {
    EffectHeader *p;
    if (owner < 1 || owner > 254)
        return 0;
    p = lc_attack_settings[owner].effect;
    return has_audio(p) ? (EffectAudio *)((u8 *)p + p->data.offsets.audio) : 0;
}
static void emit(EffectAudioRow *row, int actor, int context) {
    int old = lc_effect_state.bypass_audio;
    lc_effect_state.bypass_audio = 1;
    if (row->offset) {
        SoundSource *bank = row->source;
        if (sp_magic(bank)) {
            int type = actor < 20 ? 0 : (u8)(actor - 20) < 27 ? 1 : (u8)(actor - 47) < 40 ? 2 : -1;
            int side = type < 0 || g_func_0024BCE8_callbacks[type](actor) >= 0;
            lc_audio_submit(bank, side);
        } else {
            SampleBank *samples = (SampleBank *)bank;
            u8 *fx = samples->effects;
            if (!(samples->flags & (1u << 31))) {
                mus_init_samples(samples, 0);
                mus_init_effects(fx);
                mus_set_samples(fx, samples);
            }
            mus_start_effect(fx, 0, 128, 128, -1);
        }
    } else if (row->cue >= 0)
        func_0024E9BC(context, actor, row->cue);
    else
        func_00208DC8(context, row->request);
    lc_effect_state.bypass_audio = old;
}
/* Retail visuals can pause their task group and have only 24 task slots. */
void lc_audio_tick(void) {
    u32 i = 0, j;
    while (i < lc_audio_state.count) {
        DelayedCue *q = &lc_audio_state.cues[i];
        if (q->due > lc_audio_state.clock) {
            ++i;
            continue;
        }
        emit(q->row, q->actor, q->context);
        --lc_audio_state.count;
        for (j = i; j < lc_audio_state.count; ++j)
            lc_audio_state.cues[j] = lc_audio_state.cues[j + 1];
    }
    ++lc_audio_state.clock;
}
void lc_attack_edit_audio_init(void) {
    lc_audio_state.clock = lc_audio_state.count = lc_effect_state.bypass_audio = 0;
    lc_original_edit_audio_init();
}
void lc_attack_edit_audio_free(void) {
    lc_audio_state.count = 0;
    lc_original_edit_audio_free();
}
static void schedule(EffectAudio *a, int anchor, int actor, int context) {
    int i;
    for (i = 0; i < (int)a->count; ++i) {
        EffectAudioRow *r = &a->rows[i];
        if (r->anchor != anchor)
            continue;
        if (r->offset)
            r->source = (SoundSource *)((u8 *)a + r->offset);
        if (!r->delay)
            emit(r, actor, context);
        else if (lc_audio_state.count < 256) {
            DelayedCue *q = &lc_audio_state.cues[lc_audio_state.count++];
            q->row = r;
            q->actor = actor;
            q->context = context;
            q->due = lc_audio_state.clock + r->delay;
        }
    }
}
void lc_audio_start(EffectHeader *config, int actor) {
    int i;
    for (i = 1; i < 255; ++i) {
        EffectAudio *a = audio(i);
        if (a && lc_audio_base(lc_attack_settings[i].effect) == config) {
            schedule(a, -1, actor, 0);
            return;
        }
    }
}
void lc_attack_edit_sound(int context, int actor, int cue) {
    EffectAudio *a = audio(lc_effect_state.active_id);
    if (a && !lc_effect_state.bypass_audio)
        schedule(a, cue, actor, context);
    else
        lc_original_edit_sound(context, actor, cue);
}
void lc_attack_edit_sound_request(int context, int request) {
    if (audio(lc_effect_state.active_id) && !lc_effect_state.bypass_audio)
        return;
    lc_original_edit_sound_request(context, request);
}
