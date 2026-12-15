/*
 * Positioning, animation and color for floating battle effects. D_801D0708 holds a screen
 * coordinate pair for each of 20 roster slots. An Fx224 node supplies the actor pointer,
 * vertical stacking offset and kind that selects a draw callback in D_801E6550.
 *
 * To move all messages, adjust the anchor calculation in battle_effect_draw_all. To change how
 * long one animation lasts, adjust its hold counter separately from the lookup limits. Timings
 * below count callback calls after command 0, assuming the node remains active.
 *
 * The update callbacks receive a node and its animation storage at offset 0x24. The drawing
 * wrappers receive the node base and final screen coordinates. Keep their field offsets
 * aligned when changing an animation layout.
 */

#include "common/types.h"
#include "game/battle_effect_updates.h"
#include "game/battle_roster_types.h"
#include "game/combat_draw_commands.h"

typedef float f32;

/* === Node and animation layouts === */

/* The roster position occupies two words at offsets 0x98 and 0x9C. */
typedef struct {
    u8 reserved_00[0x98];
    s32 x, y;
} EffectPosition;

typedef struct {
    u16 link;
    u16 next;
    u16 prev;
    u16 unk06;
    s32 kind;
    BattleRosterRecord *group;
    s32 unk10;
    s32 y;
    s32 floor;
    s32 speed;
    u16 state;
    u8 unk22[0x62];
} Fx224;

/*
 * In Anim224, state is the image index and a and b hold local offsets. Fx224.state is the
 * phase passed to the update callback.
 */
typedef struct {
    s32 state;
    s32 a;
    s32 b;
    f32 sx;
    f32 sy;
    u32 step;
} Anim224;

typedef struct {
    f32 x;
    f32 y;
} Scale224;

typedef struct {
    f32 x;
    f32 y;
    s16 dx;
    s16 dy;
} Step224;

typedef struct {
    s32 mode;
    s32 dx;
    s32 dy;
    f32 x;
    f32 y;
    u32 step;
} Walk224;

typedef struct {
    s32 a;
    s32 b;
} Key224;

typedef struct {
    u16 c[4];
} Col224;

/* The initial bytes match a region record. Four bounds follow its image index. */
typedef struct {
    s32 mode;
    u8 c[4];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 padC[0x3C];
    u32 step;
} Glow224;

typedef struct {
    s32 unk0;
    s32 timer;
    u8 alpha;
} FxCtl224;

extern u16 g_battle_effect_active_head;
extern Fx224 *g_battle_effect_pool;
extern s32 D_801D06F8;
extern s32 *D_801D0708;
extern s16 D_801D07F4[4];

/* === Screen anchors and draw order === */

const CombatDrawCommand D_801E6518[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3001001, 0x00008000 },
    { 0xFC119623, 0xFF2FFFFF },
    { 0xE200001C, 0x00504240 },
    { 0xDF000000, 0x00000000 },
};

typedef void (*BattleEffectDraw)(u8 *effect, s32 x, s32 y);
void battle_effect_draw_white_digits(u8 *effect, s32 x, s32 y);
void battle_effect_draw_green_digits(u8 *effect, s32 x, s32 y);
void battle_effect_draw_white_image(u8 *effect, s32 x, s32 y);
void battle_effect_draw_five_regions(u8 *effect, s32 x, s32 y);
void battle_effect_draw_red_digits(u8 *effect, s32 x, s32 y);
void battle_effect_draw_white_image_pair(u8 *effect, s32 x, s32 y);
void battle_effect_draw_attack_label(u8 *effect, s32 x, s32 y);
void func_00228BC4(u8 *effect, s32 x, s32 y);
void func_00228C40(u8 *effect, s32 x, s32 y);
void battle_effect_draw_image_and_tinted_digits(u8 *effect, s32 x, s32 y);
static const BattleEffectDraw D_801E6550[] = {
    0,
    battle_effect_draw_white_digits,
    battle_effect_draw_green_digits,
    battle_effect_draw_white_image,
    battle_effect_draw_five_regions,
    battle_effect_draw_white_image,
    battle_effect_draw_white_image,
    battle_effect_draw_red_digits,
    battle_effect_draw_five_regions,
    battle_effect_draw_white_image_pair,
    battle_effect_draw_white_image_pair,
    battle_effect_draw_five_regions,
    battle_effect_draw_white_image_pair,
    battle_effect_draw_white_image,
    battle_effect_draw_attack_label,
    func_00228BC4,
    func_00228C40,
    battle_effect_draw_image_and_tinted_digits,
    battle_effect_draw_white_image,
};

static u32 D_801E659C = 0;
static CombatDrawCommand D_801E65A0[12] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD7000002, 0x80008000 },
    { 0xE3000C00, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3001001, 0x00008000 },
    { 0xFC119623, 0xFF2FFFFF },
    { 0xE200001C, 0x00504240 },
    { 0xDF000000, 0x00000000 },
};

extern Scale224 D_801E60E0[];
extern Step224 D_801E614C[];
extern Key224 D_801E61E8[];
extern Col224 D_801E6228[];

void *battle_roster_lookup_actor(unsigned int actor_index);
s32 battle_roster_find_actor_index(void *actor);
u8 battle_art_get_class_response_byte(s32 a, s32 b);
void bzero(void *memory, unsigned int bytes);
void battle_effect_draw_scaled_image(u8 *p, s32 a, s32 b);
void battle_effect_draw_image_region(u8 *p, s32 a, s32 b);

/*
 * Cache an anchor for each present slot, then draw active effects from newest to oldest. Skip
 * a group that maps to -1 or has an empty primary class.
 */
void battle_effect_draw_all(void) {
    s32 i;
    Fx224 *effect;
    /* Clear the texture address cache before submitting the common setup list. */
    D_801D06F8 = 0;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801E65A0);
    for (i = 0; i < 20; i++) {
        EffectPosition *position = (EffectPosition *)battle_roster_lookup_actor(i);
        s32 *screen;
        if (position == 0) {
            continue;
        }
        /*
         * Each slot owns eight bytes. Convert the first two adjustments from quarters and lift
         * the base Y by 30 pixels.
         */
        screen = (s32 *)(i * 8 + (s32)D_801D0708);
        screen[0] = position->x + D_801D07F4[0] / 4;
        screen[1] = position->y + D_801D07F4[1] / 4 - 30;
        /*
         * Use the original coordinates for the corrections about (160, 120). Each integer
         * division truncates separately.
         */
        screen[0] += (160 - position->x) * -D_801D07F4[2] / 1280;
        screen[1] += (120 - position->y) * -D_801D07F4[3] / 960;
        /*
         * This minimum applies before stacking. A base of 20 with an offset of -6 draws at 14.
         */
        if (screen[1] < 20) {
            screen[1] = 20;
        }
    }
    /* The loop carries a pool index between iterations, with 0xFFFF marking the end. */
    for (effect = (Fx224 *)(u32)g_battle_effect_active_head; (u32)effect != 0xFFFF; effect = (Fx224 *)(u32)effect->next) {
        s32 slot;
        effect = &g_battle_effect_pool[(u32)effect];
        slot = battle_roster_find_actor_index(effect->group);
        if (slot == -1) {
            continue;
        }
        if (effect->group->primary_class_id.word == 0) {
            continue;
        }
        /* Only Y gets the node's stacking offset. The kind indexes the external draw table. */
        D_801E6550[effect->kind]((u8 *)effect, D_801D0708[slot * 2], D_801D0708[slot * 2 + 1] + effect->y);
    }
}

/* === Image selection and scale === */

/*
 * Choose image 0 when battle_art_get_class_response_byte accepts the two class words and
 * image 1 otherwise. Apply ten scale pairs from D_801E60E0 and hold the last pair for 21 calls.
 */
void battle_effect_update_class_selected_scale(u16 cmd, void *effect_data, void *animation_data) {
    Fx224 *effect = effect_data;
#define animation ((Anim224 *)animation_data)
    switch (cmd) {
        case 0:
            animation->b = 0;
            animation->a = 0;
            animation->sx = animation->sy = 0.0f;
            if (battle_art_get_class_response_byte(effect->group->primary_class_id.word, effect->group->secondary_class_id.word)) {
                animation->state = 0;
            } else {
                animation->state = 1;
            }
            animation->step = 0;
            break;
        case 0x80:
            animation->sx = D_801E60E0[animation->step].x;
            animation->sy = D_801E60E0[animation->step].y;
            animation->step++;
            if (animation->step >= 10) {
                /*
                 * Reuse the sample index as a countdown. The signed test below waits until it
                 * passes zero.
                 */
                animation->step = 20;
                effect->state = 0x8A;
            }
            break;
        case 0x8A:
            if ((s32)--animation->step < 0) {
                effect->state = 1;
            }
            break;
    }
#undef animation
}

/*
 * Play the ten scale samples and 21 call hold with image 10. The class test still runs during
 * initialization.
 */
void battle_effect_update_image_10_scale(u16 cmd, void *effect_data, void *animation_data) {
    Fx224 *effect = effect_data;
    Anim224 *animation = animation_data;
    switch (cmd) {
        case 0:
            animation->b = 0;
            animation->a = 0;
            animation->sy = 0.0f;
            animation->sx = 0.0f;
            if (battle_art_get_class_response_byte(effect->group->primary_class_id.word, effect->group->secondary_class_id.word)) {
                animation->state = 0;
            } else {
                animation->state = 1;
            }
            animation->step = 0;
            break;
        case 0x80:
            animation->sx = D_801E60E0[animation->step].x;
            animation->sy = D_801E60E0[animation->step].y;
            animation->step++;
            if (animation->step >= 10) {
                animation->step = 20;
                effect->state = 0x8A;
            }
            break;
        case 0x8A:
            if ((s32)--animation->step < 0) {
                effect->state = 1;
            }
            break;
    }
    /* Override the initial selection on every command, including command zero. */
    animation->state = 10;
}

/* Use image 18 for ten scaling updates and a 21 call hold. */
void battle_effect_update_image_18_scale(u16 cmd, void *effect_data, void *animation_data) {
    Fx224 *effect = effect_data;
    Anim224 *animation = animation_data;
    switch (cmd) {
        case 0:
            animation->b = 0;
            animation->a = 0;
            animation->sy = 0.0f;
            animation->sx = 0.0f;
            if (battle_art_get_class_response_byte(effect->group->primary_class_id.word, effect->group->secondary_class_id.word)) {
                animation->state = 0;
            } else {
                animation->state = 1;
            }
            animation->step = 0;
            break;
        case 0x80:
            animation->sx = D_801E60E0[animation->step].x;
            animation->sy = D_801E60E0[animation->step].y;
            animation->step++;
            if (animation->step >= 10) {
                animation->step = 20;
                effect->state = 0x8A;
            }
            break;
        case 0x8A:
            if ((s32)--animation->step < 0) {
                effect->state = 1;
            }
            break;
    }
    /* This final write supersedes either image chosen by the class test. */
    animation->state = 0x12;
}

/* === Motion and region updates === */

/*
 * Read 13 records for image 3 on alternate calls. The last record arrives on update 25 and
 * starts an 11 call hold.
 */
void battle_effect_update_image_3_motion(u16 msg, void *effect_data, void *animation_data) {
    Fx224 *effect = effect_data;
    Walk224 *animation = animation_data;
    switch (msg) {
        case 0:
            animation->mode = 3;
            animation->dy = 0;
            animation->dx = 0;
            animation->step = 0;
            animation->x = animation->y = 0.0f;
            break;
        case 0x80:
            effect->state = 0x81;
            /*
             * Each row supplies two floats and a pair of signed offsets. All four values
             * replace the previous sample.
             */
            animation->x = D_801E614C[animation->step].x;
            animation->y = D_801E614C[animation->step].y;
            animation->dx = D_801E614C[animation->step].dx;
            animation->dy = D_801E614C[animation->step].dy;
            if (++animation->step >= 13) {
                animation->step = 10;
                effect->state = 0x8A;
            }
            break;
        /* Keep the current sample for one more update between table reads. */
        case 0x81:
            effect->state = 0x80;
            break;
        case 0x8A:
            if ((s32)--animation->step < 0) {
                effect->state = 1;
            }
            break;
    }
}

/*
 * Play the eight offsets for image 2 twice at unit scale. The second pass ends with an 11 call
 * hold.
 */
void battle_effect_update_image_2_offsets(u16 cmd, void *effect_data, void *animation_data) {
    Fx224 *effect = effect_data;
    Anim224 *animation = animation_data;
    switch (cmd) {
        case 0:
            animation->state = 2;
            animation->b = 0;
            animation->a = 0;
            animation->step = 0;
            animation->sy = 1.0f;
            animation->sx = 1.0f;
            break;
        case 0x80:
        case 0x81:
            animation->a = D_801E61E8[animation->step].a;
            animation->b = D_801E61E8[animation->step].b;
            animation->step++;
            if (animation->step >= 8) {
                /* Only phase 0x81 starts the countdown. The first pass rewinds to row zero. */
                if (cmd == 0x81) {
                    animation->step = 10;
                    effect->state = 0x8A;
                } else {
                    animation->step = 0;
                    effect->state++;
                }
            }
            break;
        case 0x8A:
            if ((s32)--animation->step < 0) {
                effect->state = 1;
            }
            break;
    }
}

/* Animate the first region with 29 sets of bounds for image 5, then hold for 11 calls. */
void battle_effect_update_image_5_bounds(u16 msg, void *effect_data, void *animation_data) {
    Fx224 *effect = effect_data;
#define animation ((Glow224 *)animation_data)
    u32 i;
    switch (msg) {
        case 0:
            bzero(animation, 0x4C);
            /*
             * Mark five image indices absent at 12 byte intervals before enabling the first.
             */
            for (i = 0; i < 5; i++) {
                ((s32 *)animation)[i * 3] = -1;
            }
            animation->mode = 5;
            /* The texture rectangle extends from (0, 0) to (56, 8). */
            animation->bA = 0x38;
            animation->b8 = 0;
            animation->b9 = 0;
            animation->bB = 8;
            animation->step = 0;
            break;
        case 0x80:
            /*
             * Narrow four halfwords to the bytes at offsets 4 through 7. The region renderer
             * reads these as signed left, top, right and bottom bounds.
             */
            animation->c[0] = D_801E6228[animation->step].c[0];
            animation->c[1] = D_801E6228[animation->step].c[1];
            animation->c[2] = D_801E6228[animation->step].c[2];
            animation->c[3] = D_801E6228[animation->step].c[3];
            if (++animation->step >= 29) {
                animation->step = 10;
                effect->state = 0x8A;
            }
            break;
        case 0x8A:
            if ((s32)--animation->step < 0) {
                effect->state = 1;
            }
            break;
    }
#undef animation
}

/* === Keyed message fade === */

/*
 * Copy the supplied value into the animation's first word, keep alpha at 255 for 21 updates
 * and fade over 11 more. The pool retires the node on a later scan.
 */
void battle_effect_update_keyed_fade(u16 k, void *effect_data, void *animation_data) {
    Fx224 *effect = effect_data;
    FxCtl224 *s = animation_data;
    s32 t;
    switch (k) {
        case 0:
            t = effect->unk10;
            s->timer = 0;
            s->alpha = 0xFF;
            s->unk0 = t;
            break;
        case 0x80:
            /* The comparison uses the old value, so the update starting at 20 still counts. */
            if (s->timer++ >= 20) {
                s->timer = 10;
                effect->state = 0x8A;
            }
            break;
        case 0x8A:
            /*
             * Ten subtractions of 25 take alpha from 255 to 5. The eleventh call forces zero
             * before returning.
             */
            s->timer--;
            s->alpha -= 25;
            if (s->timer < 0) {
                s->alpha = 0;
                effect->state = 1;
            }
            break;
    }
}

/* === Digit and image colors === */

/* Draw opaque white digits after the two byte leading offset at 0x24. */
void battle_effect_draw_white_digits(u8 *p, s32 a, s32 b) {
    CombatDrawCommand *g = g_display_list_cursor++;
    g->first = 0xFA000000;
    g->second = -1;
    battle_effect_draw_digit_rectangles(p + 0x26, a, b);
}

/* Draw the same rectangles at 0x26 with opaque red primitive color. */
void battle_effect_draw_red_digits(u8 *p, s32 a, s32 b) {
    CombatDrawCommand *g = g_display_list_cursor++;
    g->first = 0xFA000000;
    g->second = 0xFF0000FF;
    battle_effect_draw_digit_rectangles(p + 0x26, a, b);
}

/* Draw opaque green digits whose first rectangle starts directly at 0x24. */
void battle_effect_draw_green_digits(u8 *p, s32 a, s32 b) {
    CombatDrawCommand *g = g_display_list_cursor++;
    g->first = 0xFA000000;
    g->second = 0x00FF00FF;
    battle_effect_draw_digit_rectangles(p + 0x24, a, b);
}

/* Draw one white scaled image from the start of the animation. */
void battle_effect_draw_white_image(u8 *p, s32 a, s32 b) {
    CombatDrawCommand *g = g_display_list_cursor++;
    g->first = 0xFA000000;
    g->second = -1;
    battle_effect_draw_scaled_image(p + 0x24, a, b);
}

/* Draw two white scaled images from adjacent 0x14 byte records. */
void battle_effect_draw_white_image_pair(u8 *p, s32 a, s32 b) {
    CombatDrawCommand *g = g_display_list_cursor++;
    g->first = 0xFA000000;
    g->second = -1;
    battle_effect_draw_scaled_image(p + 0x24, a, b);
    battle_effect_draw_scaled_image(p + 0x38, a, b);
}

/*
 * Visit five 12 byte regions with white primitive color, letting the renderer skip image -1.
 */
void battle_effect_draw_five_regions(u8 *p, s32 a, s32 b) {
    CombatDrawCommand *g = g_display_list_cursor++;
    u32 i;
    u8 *q;
    g->first = 0xFA000000;
    g->second = -1;
    for (i = 0, q = p + 0x24; i < 5; i++, q += 0xC) {
        battle_effect_draw_image_region(q, a, b);
    }
}

/* Draw both white images with the alpha byte at node offset 0x7F. */
void func_00228BC4(u8 *p, s32 a, s32 b) {
    CombatDrawCommand *g = g_display_list_cursor++;
    g->first = 0xFA000000;
    g->second = p[0x7F] | 0xFFFFFF00;
    battle_effect_draw_scaled_image(p + 0x24, a, b);
    battle_effect_draw_scaled_image(p + 0x38, a, b);
}

/* Submit the same two scaled rectangles with shared alpha from byte 0x7F. */
void func_00228C40(u8 *p, s32 a, s32 b) {
    CombatDrawCommand *g = g_display_list_cursor++;
    g->first = 0xFA000000;
    g->second = p[0x7F] | 0xFFFFFF00;
    battle_effect_draw_scaled_image(p + 0x24, a, b);
    battle_effect_draw_scaled_image(p + 0x38, a, b);
}

/* Share alpha at 0x7F between a white image and the digits tinted 0xF8F0A8 at 0x54. */
void battle_effect_draw_image_and_tinted_digits(u8 *p, s32 a, s32 b) {
    CombatDrawCommand *g = g_display_list_cursor++;
    g->first = 0xFA000000;
    g->second = p[0x7F] | 0xFFFFFF00;
    battle_effect_draw_scaled_image(p + 0x24, a, b);
    g = g_display_list_cursor++;
    g->first = 0xFA000000;
    g->second = p[0x7F] | 0xF8F0A800;
    battle_effect_draw_digit_rectangles(p + 0x54, a, b);
}
