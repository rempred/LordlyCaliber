/* Independent visual programs. The original battle appender, lifecycle,
 * texture parser and image drawing callback are retained. Imported images are
 * bounded native RGBA5551 or RGBA32 frames; attack mechanics never read these settings. */
#include "effect-state.h"

typedef void (*VisualCallback)(int, void *);
typedef struct {
    u16 index, flags;
    E03Task *task;
    VisualCallback callback;
    u32 reserved[2];
} VisualRingEntry;
typedef struct {
    u8 *source, *targets;
    union {
        u8 *extra;
        u16 index;
    } argument;
    u16 donor;
} VisualParameters;
typedef struct {
    u8 *pixels;
    EffectHeader *config;
    u8 *source, *targets;
    u32 *commands;
} VisualDrawing;
typedef struct {
    u8 prefix[40];
    float distance, reserved, speed;
} ProjectileMotion;

extern VisualRingEntry g_visual_ring[];
extern VisualParameters g_visual_parameters;
extern VisualCallback g_visual_callbacks[];
extern u32 g_visual_ring_index, g_visual_index;
extern u8 g_battle_animations;
extern float g_visual_view[], g_visual_projection[];
void func_0024BF04(int, float *, int);
void func_0024C57C(u8, float *, int);
s16 func_0024C2F8(float *);
void func_00262830(s16);
void func_00279810(int, void *);
void battle_call_callback_f4(int, int);
void *resource_alloc(u32);
void *resource_free(void *);
void lc_original_visual_submit(int, u8 *, u8 *, u8 *);
void lc_original_visual_normalize(float *);
int lc_original_visual_travel(int, void *);
float lc_original_visual_distance(float *);
int lc_original_visual_projectile(int, void *);
void lc_effect_bind_current(void *);
void lc_effect_start(void *);
int lc_effect_push(void *);
void lc_effect_pop(int);
void lc_strike_visual_list(u8 *);
void lc_strike_share_first_impact(const u8 *, u32);

/* A self-targeted projectile has no direction. Keep a finite unit axis for its
 * orientation; retain the exact native normalization for every nonzero vector. */
void lc_attack_visual_normalize(float *vector) {
    if (vector[0] == 0.0f && vector[1] == 0.0f && vector[2] == 0.0f) {
        vector[0] = 1.0f;
        return;
    }
    lc_original_visual_normalize(vector);
}
/* Some projectiles take their own reciprocal of this length. A coincident
 * endpoint needs a finite denominator but still has a zero movement vector. */
float lc_attack_visual_distance(float *vector) {
    float length = lc_original_visual_distance(vector);
    return length == 0.0f ? 1.0f : length;
}
/* This travel task normally signals its waiting parent as distance crosses
 * 26..52 units, after two 26-unit updates. A shorter path skips that interval.
 * Signal once at the initial drawing step, then retain its native lifecycle. */
int lc_attack_visual_travel(int state, void *data) {
    int short_path = (state == 4097 && ((ProjectileMotion *)data)->distance < 78.0f);
    int result = lc_original_visual_travel(state, data);
    if (short_path)
        func_00262C80();
    return result;
}
/* The shared projectile initializes and takes its first step in state4096.
 * A path shorter than one step bypasses its near-impact parent notification. */
int lc_attack_visual_projectile(int state, void *data) {
    E03Task *task = D_80220FE8;
    int result = lc_original_visual_projectile(state, data);
    if (state == 4096 && ((ProjectileMotion *)data)->distance <= ((ProjectileMotion *)data)->speed)
        func_0026285C(task->field_14, 4099);
    return result;
}
int lc_visual_image_commands_format(u32 *, u32, int, int, int, int, int, int);
int lc_visual_origins(int, const u8 *, const u8 *, const float *, u32, u32, const float *,
                      const float *, int *);
static void visual_draw(E03RenderRecord *record) {
    VisualDrawing *node = (VisualDrawing *)record->unknown_14;
    int words, i, count, used = 0, origins[40];
    float positions[60];
    u32 occupied = 0, opponents = 0;
    BattleRosterRecord *actor;
    EffectHeader *config = node->config;
    u32 *list = g_display_list_cursor;
    u32 *commands = node->commands;
    const int placement = config->data.visual.placement;
    if (placement)
        for (i = 0; i < 20; ++i) {
            actor = &g_battle_scene_context->roster[i];
            /* Accepted battle_roster_lookup_actor uses +48 to distinguish an empty actor slot.
             * Never call the native position reader for an empty slot. */
            if (!actor->primary_class_id.word)
                continue;
            occupied |= 1U << i;
            if (actor->battle_flags & 0x100)
                opponents |= 1U << i;
            func_0024BF04(i, positions + i * 3, 0x10);
        }
    count = lc_visual_origins(placement, node->source, node->targets, positions, occupied,
                              opponents, g_visual_view, g_visual_projection, origins);
    for (i = 0; i < count; ++i) {
        words = lc_visual_image_commands_format(
            commands + used, (u32)(node->pixels + 8), config->data.visual.layout.image.width,
            config->data.visual.layout.image.height, config->data.visual.x + 160 - origins[i * 2],
            config->data.visual.y + 120 - origins[i * 2 + 1], 2048,
            config->data.visual.format == 3);
        if (words > 0)
            used += words;
    }
    commands[used++] = 0xdf000000;
    commands[used] = 0;
    /* One bounded private display list avoids multiplying the battle's shared
     * command-buffer consumption for multi-target effects. */
    list[0] = 0xde000000;
    list[1] = (u32)commands;
    g_display_list_cursor = list + 2;
}

/* data fits the native task's 120-byte private storage. */
typedef struct {
    EffectHeader *config;
    u8 *source, *targets, *extra;
    u8 *pixels;
    E03RenderRecord *drawing;
    u32 *commands;
    int frame, hold, delay, strike, donor;
} VisualState;

/* The retail decorative scripts begin drawing without an impact command. */
static int native_without_contact(int effect) {
    return effect >= 93 && effect <= 96;
}
static void frame_impacts(const u8 *targets, int strike) {
    int i;
    for (i = 0; i < (strike ? 1 : 20) && targets[i] != 255; i++) {
        if (targets[i] < 20)
            battle_call_callback_f4(targets[i], 10);
    }
}
/* func_00279810 stores two native bytes, then waits for its projectile child.
 * Its first resume is the arrival cue even though it never calls the battle. */
typedef struct {
    u8 native[4];
    const u8 *targets;
    int strike;
} ProjectileCueState;
static void projectile_cue(int state, void *data) {
    ProjectileCueState *cue = (ProjectileCueState *)data;
    if (state == 0x1001)
        frame_impacts(cue->targets, cue->strike);
    func_00279810(state, data);
}

static int unpack(const u8 *in, int length, u8 *out, int size) {
    int at = 0, used = 0, b, n, d, j, value;
    while (used < size && at < length) {
        b = in[at++];
        d = 0;
        n = 0;
        value = 0;
        if (b >= 128) {
            if (at >= length)
                return 0;
            d = ((b & 7) * 256 + in[at++]) + 1;
            n = ((b >> 3) & 15) + 3;
        } else if (b >= 64) {
            n = (b & 63) + 1;
            if (at + n > length || used + n > size)
                return 0;
            for (j = 0; j < n; j++)
                out[used++] = in[at++];
            continue;
        } else if (b >= 32)
            n = (b & 31) + 2;
        else if (b >= 16) {
            if (at + 2 > length)
                return 0;
            j = in[at++];
            n = (b & 15) + ((j & 192) >> 2) + 4;
            d = ((j & 63) * 256 + in[at++]) + 1;
        } else if (b == 0) {
            if (at + 3 > length)
                return 0;
            n = in[at++] + 5;
            d = in[at++] * 256;
            d += in[at++] + 1;
        } else if (b == 1 || b == 2) {
            if (at >= length)
                return 0;
            n = in[at++] + 3;
            value = b == 1 ? 255 : 0;
        }
        if (n > size - used)
            return 0;
        for (j = 0; j < n; j++) {
            out[used] = d ? (used >= d ? out[used - d] : 0) : value;
            used++;
        }
    }
    return used == size;
}
static void hide(VisualState *s) {
    if (s->drawing)
        s->drawing->field_0C = 0;
}
static void finish(VisualState *s) {
    u32 index;
    if (s->drawing) {
        hide(s);
        index = s->drawing - D_80220DA8;
        s->drawing->next_free_00 = D_80220DA0;
        D_80220DA0 = (u16)index;
        s->drawing = 0;
    }
    if (s->pixels) {
        resource_free(s->pixels);
        s->pixels = 0;
    }
    if (s->commands) {
        resource_free(s->commands);
        s->commands = 0;
    }
    func_00262B68();
}
static int load_frame(VisualState *s) {
    EffectFrame *row = &s->config->data.visual.content.frames[s->frame];
    if (!unpack((u8 *)s->config + row->offset, row->packed, s->pixels, row->size))
        return 0;
    s->hold = row->hold;
    return s->hold > 0;
}
static void visual_task(int state, void *data) {
    VisualState *s = (VisualState *)data;
    E03Task *task;
    E03RenderRecord *drawing;
    int i, index;
    VisualCallback *table;
    VisualCallback original;
    if (state == 256) {
        s->config = lc_attack_scratch.config;
        s->source = lc_attack_scratch.source;
        s->targets = lc_attack_scratch.targets;
        s->extra = lc_attack_scratch.extra;
        s->pixels = 0;
        s->drawing = 0;
        s->commands = 0;
        s->frame = 0;
        s->hold = 0;
        s->delay = s->config ? s->config->data.visual.delay : 0;
        s->donor = s->config ? s->config->data.visual.donor : lc_attack_scratch.donor;
        s->strike = lc_attack_scratch.repeat;
        /* Ordinary spell results are queued one battle tick after submission.
         * First-frame impacts must wait until they are available. */
        if (!s->strike && !s->delay &&
            ((s->config && s->config->data.visual.imported) ||
             (s->extra && native_without_contact(s->donor))))
            s->delay = 1;
        lc_effect_bind_current(s->config);
        func_00262830(4096);
        return;
    }
    if (state == 257) {
        finish(s);
        return;
    }
    if (state != 4096)
        return;
    if (s->delay) {
        s->delay--;
        return;
    }
    if (!s->config || s->config->data.visual.imported == 0) {
        const u8 *firstFrameTargets = s->extra && native_without_contact(s->donor) ? s->targets : 0;
        int strike = s->strike;
        if (s->config) {
            lc_effect_start(s->config);
            lc_audio_start(s->config, s->source[0]);
        }
        index = s->donor;
        table = g_visual_callbacks;
        original = (VisualCallback)table[index];
        task = D_80220FE8;
        g_visual_parameters.source = s->source;
        g_visual_parameters.targets = s->targets;
        if (index >= 97 && index <= 132) {
            g_visual_parameters.argument.extra = s->extra;
            g_visual_parameters.donor = (u16)index;
        } else {
            g_visual_parameters.argument.index = (u16)index;
            g_visual_index = index;
        }
        if (firstFrameTargets && index == 94) {
            ProjectileCueState *cue = (ProjectileCueState *)data;
            cue->targets = firstFrameTargets;
            cue->strike = strike;
            firstFrameTargets = 0;
            original = projectile_cue;
        }
        task->callback_04 = (E03TaskCallback)original;
        for (i = 0; i < 4; i++) {
            VisualRingEntry *ring = &g_visual_ring[i];
            if (ring->task == task)
                ring->callback = original;
        }
        original(256, data);
        if (task->state_08 >= 256)
            original(task->state_08, data);
        if (firstFrameTargets)
            frame_impacts(firstFrameTargets, strike);
        return;
    }
    if (!s->drawing) {
        lc_audio_start(s->config, s->source[0]);
        s->pixels =
            (u8 *)resource_alloc(8 + ((s->config->data.visual.layout.image.width + 3) & ~3) *
                                         (s->config->data.visual.format == 3 ? 4 : 2) *
                                         s->config->data.visual.layout.image.height);
        if (!s->pixels) {
            finish(s);
            return;
        }
        s->commands = (u32 *)resource_alloc(
            (s->config->data.visual.placement == 1 ? 20 * 2048 + 2 : 2048 + 2) * 4);
        if (!s->commands) {
            finish(s);
            return;
        }
        if (D_80220DA0 == 65535) {
            finish(s);
            return;
        }
        drawing = func_00263120(visual_draw, 1);
        s->drawing = drawing;
        if (!drawing) {
            finish(s);
            return;
        }
        drawing->field_08 = 1000.0f;
        {
            VisualDrawing *view = (VisualDrawing *)drawing->unknown_14;
            view->pixels = s->pixels;
            view->config = s->config;
            view->source = s->source;
            view->targets = s->targets;
            view->commands = s->commands;
        }
        if (!load_frame(s)) {
            finish(s);
            return;
        }
        /* Imported sequences use their first visible frame as the impact.
         * Repeated playback passes a single victim. Ordinary playback can
         * present the same frame over several victims simultaneously. */
        frame_impacts(s->targets, s->strike);
    } else if (!s->hold) {
        s->frame++;
        if (s->frame >= s->config->data.visual.frames_or_easing) {
            finish(s);
            return;
        }
        if (!load_frame(s)) {
            finish(s);
            return;
        }
    }
    s->hold--;
}
/* Ordinary spell programs are authored for one simultaneous group. Serialize
 * complete single-target programs instead of feeding them duplicate actor IDs.
 * The six summon families already have a native per-impact driver. */
typedef struct {
    u8 *source, *targets, *extra;
    EffectHeader *config;
    u8 target[2], flag[2];
    u32 donor, ordinal, delay;
    E03Task *child;
} RepeatVisual;
static void repeat_visual(int state, void *data) {
    RepeatVisual *s = (RepeatVisual *)data;
    E03Task *task = D_80220FE8;
    VisualCallback callback;
    int owner;
    if (state == 256) {
        s->source = lc_attack_scratch.source;
        s->targets = lc_attack_scratch.targets;
        s->extra = lc_attack_scratch.extra;
        s->config = lc_attack_scratch.config;
        s->donor = lc_attack_scratch.donor;
        s->ordinal = 0;
        s->child = 0;
        s->delay = 2;
        func_00262830(4096);
        return;
    }
    if (state == 257) {
        func_00262B68();
        return;
    }
    if (state != 4096)
        return;
    /* Battle result commands follow the visual command by one stream tick. */
    if (s->delay) {
        --s->delay;
        return;
    }
    if (s->child && s->child->callback_04 && s->child->field_14 == task)
        return;
    s->child = 0;
    if (s->ordinal >= 18 || s->targets[s->ordinal] == 255) {
        func_00262B68();
        return;
    }
    s->target[0] = s->targets[s->ordinal];
    s->target[1] = 255;
    s->flag[0] = s->extra ? s->extra[s->ordinal] : 0;
    s->flag[1] = 255;
    ++s->ordinal;
    g_visual_parameters.source = s->source;
    g_visual_parameters.targets = s->target;
    if (s->donor >= 97 && s->donor <= 132) {
        g_visual_parameters.argument.extra = s->flag;
        g_visual_parameters.donor = (u16)s->donor;
    } else {
        g_visual_parameters.argument.index = (u16)s->donor;
        g_visual_index = s->donor;
    }
    callback = g_visual_callbacks[s->donor];
    if (s->config || native_without_contact(s->donor)) {
        lc_attack_scratch.config = s->config;
        lc_attack_scratch.source = s->source;
        lc_attack_scratch.targets = s->target;
        lc_attack_scratch.extra = s->flag;
        lc_attack_scratch.donor = s->donor;
        lc_attack_scratch.repeat = 1;
        callback = visual_task;
    }
    owner = lc_effect_push(s->config);
    s->child = func_00262910(callback, task);
    lc_effect_pop(owner);
    lc_attack_scratch.repeat = 0;
}
static int native_strikes(int effect) {
    return (effect >= 5 && effect <= 7) || (effect >= 13 && effect <= 15) ||
           (effect >= 21 && effect <= 23) || (effect >= 29 && effect <= 31) ||
           (effect >= 36 && effect <= 38) || (effect >= 44 && effect <= 46);
}
static int native_first_victim_only(int effect) {
    /* These normal-combat scripts only deliver a primary contact to the first
     * victim, even when the battle supplies multiple occupied targets. A
     * separate caster return (for example Life Drain) is not a victim hit. */
    switch (effect) {
    case 0:
    case 4:
    case 8:
    case 16:
    case 20:
    case 24:
    case 28:
    case 39:
    case 43:
    case 51:
    case 58:
    case 65:
    case 72:
    case 79:
    case 86:
    case 97:
    case 98:
    case 99:
    case 102:
    case 103:
    case 104:
    case 106:
    case 108:
    case 110:
    case 111:
    case 125:
    case 126:
    case 127:
    case 128:
    case 129:
    case 130:
    case 131:
    case 132:
        return 1;
    }
    return 0;
}
static u32 native_covered_targets(int effect, int anchor) {
    float positions[4][3];
    u32 covered = 1U << anchor;
    int mode, i, actor;
    if (native_first_victim_only(effect))
        return covered;
    if (effect != 42 && effect != 68 && effect != 80)
        return 0xfffff;
    /* The fixed footprints in func_00250C24, func_00253D18 and
     * func_002550A4 use these same world-grid queries. Effect80 visits only
     * mode0, while the other two visit both sets of offsets. */
    for (mode = 0; mode < (effect == 80 ? 1 : 2); mode++) {
        func_0024C57C(anchor, positions[0], mode);
        for (i = 0; i < 4; i++) {
            actor = func_0024C2F8(positions[i]);
            if (actor >= 0 && actor < 20)
                covered |= 1U << actor;
        }
    }
    return covered;
}
void lc_attack_visual_submit(int effect, u8 *source, u8 *targets, u8 *extra) {
    int i, donor, ringIndex, owner, repeated, imported;
    EffectHeader *config = 0;
    VisualRingEntry *ring;
    VisualCallback saved;
    VisualCallback *table = g_visual_callbacks;
    if (effect >= 136 && effect <= 254) {
        for (i = 1; i < 255; i++)
            if (lc_attack_settings[i].visual == effect) {
                config = lc_audio_base(lc_attack_settings[i].effect);
                break;
            }
    }
    imported = config && config->data.visual.imported;
    donor = config ? config->data.visual.donor : effect;
    repeated = extra && targets[0] != 255 && (extra[0] & 128);
    if (!repeated && extra && targets[0] < 20 && targets[1] != 255 && g_battle_animations == 1 &&
        !imported)
        lc_strike_share_first_impact(targets, 0xfffff & ~native_covered_targets(donor, targets[0]));
    if (repeated) {
        extra[0] &= 127;
        lc_strike_visual_list(targets);
        if (imported || !native_strikes(donor) || g_battle_animations != 1) {
            if (imported)
                donor = 135;
            if (g_battle_animations != 1)
                donor = 135;
            lc_attack_scratch.config = config;
            lc_attack_scratch.source = source;
            lc_attack_scratch.targets = targets;
            lc_attack_scratch.extra = extra;
            lc_attack_scratch.donor = donor;
            ringIndex = g_visual_ring_index;
            saved = table[donor];
            table[donor] = repeat_visual;
            owner = lc_effect_push(config);
            lc_original_visual_submit(donor, source, targets, extra);
            lc_effect_pop(owner);
            table[donor] = saved;
            ring = &g_visual_ring[ringIndex];
            ring->flags |= 1;
            return;
        }
    }
    if ((!config && !(extra && native_without_contact(donor))) || g_battle_animations != 1) {
        lc_original_visual_submit(donor, source, targets, extra);
        return;
    }
    if (imported)
        donor = 135;
    lc_attack_scratch.config = config;
    lc_attack_scratch.source = source;
    lc_attack_scratch.targets = targets;
    lc_attack_scratch.extra = extra;
    lc_attack_scratch.donor = donor;
    ringIndex = g_visual_ring_index;
    saved = table[donor];
    table[donor] = visual_task;
    /* Scope native initialization and child resource loads from submission. */
    owner = lc_effect_push(config);
    lc_original_visual_submit(donor, source, targets, extra);
    lc_effect_pop(owner);
    table[donor] = saved;
    ring = &g_visual_ring[ringIndex];
    ring->flags |= 1;
}
