/*
 * Floating battle messages. battle_effect_spawn stores the roster pointer, effect kind and
 * caller's value in an Fx224 node. The kind indexes the external update and draw tables. Image
 * numbers inside an animation select artwork separately.
 *
 * To change duration, count calls after initialization. Command 0 builds the animation at node
 * offset 0x24. The pool starts updates at phase 0x80 and recycles phase 1 on the next scan. A
 * hold that ends below zero includes one more call than a hold that ends at zero. Changing a
 * hold leaves the number of table samples intact.
 *
 * For spacing, edit the per kind values read from D_801E5FF0. For capacity,
 * battle_effect_init_pool allocates 16 nodes of 0x84 bytes followed by 0xA0 bytes of
 * coordinates. Keep room for both when resizing the pool.
 */

#include "common/types.h"
#include "game/battle_effect_updates.h"
#include "game/battle_image_record.h"
#include "game/battle_roster_types.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/equipment_data.h"
#include "game/image_1f_view.h"

typedef float f32;

/* === Effect and animation layouts === */

/* EffectState views the same value and phase as Fx224. The animation pointer is separate. */
typedef struct {
    u8 prefix[0x10];
    u32 value;
    u8 pad14[0xC];
    u16 phase;
} EffectState;

typedef struct {
    s16 digit, left, top, right, bottom;
} DigitRectangle;

typedef struct {
    s16 left;
    DigitRectangle rect[4];
    s16 visible, timer, count;
    u8 digits[5], frames[4];
} DigitReveal;

typedef struct {
    DigitRectangle rect[4];
    s16 count, frame, timer, offsets[4];
} DigitMotion;

/* The region renderer reads the eight coordinate bytes as signed values. */
typedef struct {
    s32 kind;
    u8 left, top, right, bottom;
    u8 tex_left, tex_top, tex_right, tex_bottom;
} EffectRectangle;

typedef struct {
    EffectRectangle rectangles[5];
    u16 frame[5];
    s32 count;
} RectangleAnimation;

typedef struct {
    f32 x;
    f32 y;
} Scale224;

typedef struct {
    s32 state;
    s32 x;
    s32 y;
    f32 scale_x;
    f32 scale_y;
    s32 second_state;
    s32 second_x;
    s32 second_y;
    f32 second_scale_x;
    f32 second_scale_y;
    u32 frame;
    u32 second_frame;
} AnimPair224;

typedef struct {
    AnimPair224 pair;
    u8 pad30[0x2A];
    s16 alpha;
} AnimFade224;

typedef struct {
    s32 kind, x, y;
    float scale_x, scale_y;
    u8 pad14[0x14];
    u32 frame, digit_frame;
    DigitRectangle rect[4];
    s16 count, alpha;
} ScaledDigits;

/*
 * The free list uses link. On the active list, next points to an older node and prev to a
 * newer one. Index 0xFFFF marks either end. The group word stores the roster pointer.
 */
typedef struct {
    u16 link;
    u16 next;
    u16 prev;
    u16 unk06;
    s32 kind;
    s32 group;
    s32 unk10;
    s32 y;
    s32 floor;
    s32 speed;
    s16 state;
    u8 unk22[0x62];
} Fx224;

typedef struct {
    s32 image, x, y;
    float scale_x, scale_y;
} ScaledRectangle;

typedef struct {
    s32 image;
    s8 left, top, right, bottom;
    s8 s0, t0, s1, t1;
} TextureRectangle;

typedef struct {
    u32 image_key;
    s32 timer;
    u8 alpha;
} StrikeDrawState;

typedef struct {
    u8 prefix[0x0C];
    BattleRosterRecord *actor;
    u8 gap10[0x14];
    StrikeDrawState draw;
} StrikeEffect;

typedef struct {
    f32 x;
    f32 y;
    s16 dx;
    s16 dy;
} Step224;

typedef struct {
    s32 a;
    s32 b;
} Key224;

typedef struct {
    u16 c[4];
} Col224;

typedef struct { s32 x, z; } FormationOffset;

/* The terminal command decrements a one-based phase on each step. */
u8 D_801E5E10[] = {
    0x01, 0x02, 0x03, 0x04, 0x08, 0x08, 0x04, 0x03,
    0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

/* Child formation offsets and side-specific rows. */
FormationOffset D_801E5E20[] = {
    { 0, -11 }, { 0, 11 }, { 0, -33 }, { 0, 33 },
    { 0, -55 }, { 0, 55 }, { 0, -11 }, { 0, 11 },
    { 0, -33 }, { 0, 33 }, { 0, -55 }, { 0, 55 },
    { 0, -11 }, { 0, 11 }, { -10, -33 }, { 10, 33 },
    { -20, -55 }, { 20, 55 }, { 0, -11 }, { 0, 11 },
    { 10, -33 }, { -10, 33 }, { 20, -55 }, { -20, 55 },
    { 0, -11 }, { 0, 11 }, { 0, -33 }, { 0, 33 },
    { 0, -55 }, { 0, 55 }, { 0, -11 }, { 0, 11 },
    { -10, -33 }, { -10, 33 }, { -20, -55 }, { -20, 55 },
    { 0, -11 }, { 0, 11 }, { 10, -33 }, { 10, 33 },
    { -30, -55 }, { -30, 55 }, { 0, -11 }, { 0, 11 },
    { 10, -33 }, { 10, 33 }, { 20, -55 }, { 20, 55 },
    { 0, -11 }, { 0, 11 }, { -10, -33 }, { -10, 33 },
    { 30, -55 }, { 30, 55 },
};
s32 D_801E5FD0[] = { 4, 4, 3, 3 };
s32 D_801E5FE0[] = { 4, 4, 5, 5 };
static s32 D_801E5FF0[] = {
    0, 10, 10, 8, 8, 8, 8, 8,
    8, 16, 16, 8, 16, 8, 16, 16,
    16, 17, 8,
};
static u32 D_801E603C[4] = { 1000, 100, 10, 1 };
static s16 D_801E604C[][4] = {
    { -6, -8, 10, 12 }, { -9, -11, 5, 7 },
    { -6, -6, 6, 10 }, { -5, -9, 5, 5 },
    { -4, -5, 4, 7 }, { -4, -5, 4, 5 },
};
static s16 D_801E607C[][4] = {
    { -1, -1, 1, 1 }, { -2, -2, 2, 2 },
    { -3, -3, 3, 3 }, { -3, -3, 3, 3 },
    { -4, -4, 4, 4 }, { -4, -4, 4, 4 },
    { -4, -4, 4, 4 }, { -4, -5, 4, 5 },
    { -4, -5, 4, 5 }, { -4, -5, 4, 5 },
};
static s16 D_801E60CC[] = {
    0, -1, -4, -6, -8, -8, -6, -4,
    -1, 0,
};
Scale224 D_801E60E0[] = {
    { 0.125f, 0.125f }, { 0.25f, 0.125f }, { 0.5f, 0.125f },
    { 1.0f, 0.125f }, { 1.5f, 0.125f }, { 2.0f, 0.125f },
    { 1.5f, 0.25f }, { 1.25f, 0.5f }, { 1.125f, 0.75f },
    { 1.0f, 1.0f },
};
static s16 D_801E6130[] = {
    -4, -5, -7, -8, -7, -5, -3, -1,
    0, -2, -1, 0, -1, 0,
};
Step224 D_801E614C[] = {
    { 1.0f, 1.0f, 0, 0 },
    { 0.875f, 1.125f, -1, 1 },
    { 0.75f, 1.25f, -2, 2 },
    { 0.625f, 1.75f, -3, 4 },
    { 0.5f, 2.0f, -2, 2 },
    { 0.75f, 1.875f, -1, 1 },
    { 1.0f, 1.75f, 0, 0 },
    { 1.125f, 1.625f, 1, -1 },
    { 1.25f, 1.5f, 2, -2 },
    { 1.25f, 1.5f, 3, -4 },
    { 1.125f, 1.25f, 2, -2 },
    { 1.0625f, 1.125f, 1, -1 },
    { 1.0f, 1.0f, 0, 0 },
};
Key224 D_801E61E8[] = {
    { -1, 0 }, { 2, 1 }, { 1, 0 }, { -2, 0 },
    { 1, 0 }, { 0, -1 }, { 1, -2 }, { 0, 0 },
};
Col224 D_801E6228[] = {
    { { 0xFFFB, 0xFFF4, 0x0005, 0xFFF5 } },
    { { 0xFFFA, 0xFFF4, 0x0006, 0xFFF5 } },
    { { 0xFFF8, 0xFFF4, 0x0008, 0xFFF5 } },
    { { 0xFFF6, 0xFFF4, 0x000A, 0xFFF6 } },
    { { 0xFFF4, 0xFFF4, 0x000C, 0xFFF7 } },
    { { 0xFFF2, 0xFFF4, 0x000E, 0xFFF8 } },
    { { 0xFFF0, 0xFFF4, 0x0010, 0xFFF9 } },
    { { 0xFFEE, 0xFFF4, 0x0012, 0xFFFA } },
    { { 0xFFEC, 0xFFF4, 0x0014, 0xFFFC } },
    { { 0xFFEA, 0xFFF4, 0x0016, 0xFFFD } },
    { { 0xFFE8, 0xFFF4, 0x0018, 0xFFFE } },
    { { 0xFFE6, 0xFFF4, 0x001A, 0xFFFF } },
    { { 0xFFE5, 0xFFF4, 0x001B, 0x0000 } },
    { { 0xFFE4, 0xFFF4, 0x001C, 0x0002 } },
    { { 0xFFE4, 0xFFF4, 0x001C, 0x0004 } },
    { { 0xFFE4, 0xFFF4, 0x001C, 0x0006 } },
    { { 0xFFE4, 0xFFF4, 0x001C, 0x0008 } },
    { { 0xFFE4, 0xFFF4, 0x001C, 0x000A } },
    { { 0xFFE4, 0xFFF4, 0x001C, 0x000C } },
    { { 0xFFE4, 0xFFF6, 0x001C, 0x000C } },
    { { 0xFFE4, 0xFFF8, 0x001C, 0x000C } },
    { { 0xFFE4, 0xFFFA, 0x001C, 0x000C } },
    { { 0xFFE4, 0xFFFB, 0x001C, 0x000C } },
    { { 0xFFE4, 0xFFFC, 0x001C, 0x000C } },
    { { 0xFFE4, 0xFFFC, 0x001C, 0x000A } },
    { { 0xFFE4, 0xFFFC, 0x001C, 0x0008 } },
    { { 0xFFE4, 0xFFFC, 0x001C, 0x0006 } },
    { { 0xFFE4, 0xFFFC, 0x001C, 0x0005 } },
    { { 0xFFE4, 0xFFFC, 0x001C, 0x0004 } },
};
static u16 D_801E6310[][4] = {
    { 0xFFE4, 0xFFE6, 0x001A, 0x001C }, { 0xFFE4, 0xFFE8, 0x0018, 0x001C },
    { 0xFFE4, 0xFFEA, 0x0016, 0x001C }, { 0xFFE4, 0xFFEC, 0x0014, 0x001C },
    { 0xFFE4, 0xFFEE, 0x0012, 0x001C }, { 0xFFE4, 0xFFEF, 0x0011, 0x001C },
    { 0xFFE4, 0xFFF0, 0x0010, 0x001C }, { 0xFFE4, 0xFFF2, 0x000E, 0x001C },
    { 0xFFE4, 0xFFF4, 0x000C, 0x001C }, { 0xFFE4, 0xFFF6, 0x000A, 0x001C },
    { 0xFFE4, 0xFFF8, 0x0008, 0x001C }, { 0xFFE4, 0xFFFA, 0x0006, 0x001C },
    { 0xFFE4, 0xFFFC, 0x0004, 0x001C }, { 0xFFE4, 0xFFFE, 0x0002, 0x001C },
    { 0xFFE4, 0x0002, 0xFFFE, 0x001C }, { 0xFFE4, 0x0006, 0xFFFA, 0x001C },
    { 0xFFE4, 0x000A, 0xFFF6, 0x001C }, { 0xFFE4, 0x000F, 0xFFF1, 0x001C },
    { 0xFFE4, 0x0014, 0xFFEC, 0x001C }, { 0xFFE4, 0x001C, 0xFFE4, 0x001C },
};
static u16 D_801E63B0[][4] = {
    { 0xFFFC, 0xFFFE, 0x0000, 0x0002 }, { 0xFFFE, 0x0000, 0x0002, 0x0004 },
    { 0x0000, 0x0002, 0x0004, 0x0006 }, { 0x0002, 0x0004, 0x0006, 0x0008 },
};
static Scale224 D_801E63D0[] = {
    { 0.5f, 0.5f }, { 0.75f, 0.75f }, { 1.0f, 1.0f },
    { 1.5f, 1.5f }, { 1.5f, 1.5f }, { 1.25f, 1.25f },
    { 1.125f, 1.125f }, { 1.0f, 1.0f },
};
static Scale224 D_801E6410[] = {
    { 1.5f, 1.5f }, { 1.375f, 1.375f }, { 1.25f, 1.25f },
    { 1.125f, 1.125f }, { 1.0f, 1.0f },
};
static Scale224 D_801E6438[] = {
    { 0.125f, 0.125f }, { 0.25f, 0.125f }, { 0.5f, 0.125f },
    { 1.0f, 0.125f }, { 1.5f, 0.125f }, { 2.0f, 0.125f },
    { 1.5f, 0.25f }, { 1.25f, 0.5f }, { 1.125f, 0.75f },
    { 1.0f, 1.0f },
};
static Scale224 D_801E6488[] = {
    { 0.5f, 0.5f }, { 0.75f, 0.75f }, { 1.0f, 1.0f },
    { 1.5f, 1.5f }, { 1.5f, 1.5f }, { 1.25f, 1.25f },
    { 1.125f, 1.125f }, { 1.0f, 1.0f },
};

/* Entry zero is unused in both tables. The effect kind indexes each table directly. */
BattleEffectUpdate g_battle_effect_update_table[] = {
    0,
    battle_effect_update_digit_reveal,
    battle_effect_update_digit_spread,
    battle_effect_update_class_selected_scale,
    battle_effect_update_staggered_slices,
    battle_effect_update_image_3_motion,
    battle_effect_update_image_2_offsets,
    battle_effect_update_digit_reveal,
    battle_effect_update_image_5_bounds,
    battle_effect_update_image_pair_7_8,
    battle_effect_update_image_pair_7_9,
    battle_effect_update_alternating_strips,
    battle_effect_update_image_pair_6_8,
    battle_effect_update_image_10_scale,
    battle_effect_update_keyed_fade,
    battle_effect_update_fading_pair_13_14,
    battle_effect_update_fading_pair_15_16,
    battle_effect_update_fading_digits_and_image,
    battle_effect_update_image_18_scale,
    0,
};

extern u16 g_battle_effect_free_head;
extern Fx224 *g_battle_effect_pool;
extern u16 g_battle_effect_active_head;
extern u16 g_battle_effect_active_tail;
extern s32 D_801D06F8;
extern u8 *D_801D0830;
extern const CombatDrawCommand D_801E6518[];

void bzero(void *, u32);
void *battle_scene_get_cached_resource(s32);
u32 func_00201E38(s32, u32);
s32 battle_get_attack_label_index(u32);
u8 *battle_scene_get_cached_attack_label(u32);
void func_001F913C(Size1F *, s32, s32);

/* === Numeric messages === */

/* Mark all four rectangles unused. The renderer stops at the first digit equal to -1. */
static __inline__ void clear_digits(DigitRectangle *rectangles)
{
    u32 i;
    bzero(rectangles, 4 * sizeof(*rectangles));
    for (i = 0; i < 4; i++) {
        rectangles[i].digit = -1;
    }
}

/*
 * Write up to four quotient bytes and return the count, excluding the final 0xFF. Zero gets
 * one visible digit. The four divisors come from D_801E603C.
 */
static __inline__ int split_digits(u32 value, u8 *digits)
{
    u32 place;
    int count;
    int started;
    if (!value) {
        digits[0] = 0;
        digits[1] = 0xFF;
        return 1;
    }
    place = 0;
    count = 0;
    started = 0;
    for (; place < 4; place++) {
        /*
         * Quotients narrow to bytes without a range check. The first nonzero one enables later
         * zeroes.
         */
        u32 digit = value / D_801E603C[place];
        if (started || digit) {
            digits[count++] = digit;
            value -= digit * D_801E603C[place];
            started = 1;
        }
    }
    digits[count] = 0xFF;
    return count;
}

/*
 * Reveal one digit every three updates. Each digit runs six rectangle samples, then counts as
 * finished on its next check. For n digits the node enters phase 0x8A on update 7 + 3 * (n -
 * 1) and holds for ten more calls.
 */
void battle_effect_update_digit_reveal(u16 command, void *effect_data, void *animation_data)
{
#define effect ((EffectState *)effect_data)
#define anim ((DigitReveal *)animation_data)
    int i, x, finished;
    DigitRectangle *rect;
    switch (command) {
    case 0:
        bzero(anim, sizeof(*anim));
        clear_digits(anim->rect);
        anim->count = split_digits(effect->value, anim->digits);
        /* Use a seven pixel pitch and truncate half the negative total width toward zero. */
        anim->left = anim->count * -7 / 2;
        break;
    case 0x80:
        if (!anim->count) {
            /* This switch has no case for 0xE4. An empty count does not request recycling. */
            effect->phase = 0xE4;
            break;
        }
        effect->phase = 0x81;
        /* Fall through to the first digit. */
    case 0x81:
        if (!anim->timer) {
            if (anim->visible < anim->count) {
                rect = &anim->rect[anim->visible];
                rect->digit = anim->digits[anim->visible];
                anim->visible++;
            }
            /*
             * The timer also ticks on this call, so digits appear on updates 1, 4, 7 and 10.
             */
            anim->timer = 3;
        }
        x = anim->left;
        finished = 0;
        for (i = 0; i < anim->count; i++) {
            rect = &anim->rect[i];
            if (rect->digit != -1) {
                if (anim->frames[i] < 6) {
                    /*
                     * Each visible digit has its own table index. The right edge gets one
                     * extra pixel.
                     */
                    rect->left = D_801E604C[anim->frames[i]][0] + x;
                    rect->top = D_801E604C[anim->frames[i]][1];
                    rect->right = D_801E604C[anim->frames[i]][2] + x + 1;
                    rect->bottom = D_801E604C[anim->frames[i]][3];
                    anim->frames[i]++;
                } else {
                    finished++;
                }
                x += 7;
            }
        }
        anim->timer--;
        if (finished == anim->count) {
            effect->phase = 0x8A;
            anim->timer = 10;
        }
        break;
    case 0x8A:
        /* Testing for zero makes a timer of 10 last exactly ten calls. */
        if (!--anim->timer) {
            effect->phase = 1;
        }
        break;
    }
}

#undef effect
#undef anim

/*
 * Spread all digits from a common X over ten samples. The horizontal offsets reach their full
 * values on sample 9, then phase 0x8A holds for 21 calls.
 */
void battle_effect_update_digit_spread(u16 command, void *effect_data, void *animation_data)
{
#define effect ((EffectState *)effect_data)
#define anim ((DigitMotion *)animation_data)
    u8 digits[5];
    int i, x, y;
    DigitRectangle *rect;
    int slot, left;
    switch (command) {
    case 0:
        bzero(anim, sizeof(*anim));
        clear_digits(anim->rect);
        anim->count = split_digits(effect->value, digits);
        left = anim->count * -7 / 2;
        for (slot = 0; slot < anim->count; slot++) {
            anim->rect[slot].digit = digits[slot];
            /*
             * Keep the final offsets seven pixels apart with the same centering as the reveal.
             */
            anim->offsets[slot] = left;
            left += 7;
        }
        break;
    case 0x80:
        if (!anim->count) {
            effect->phase = 0xE4;
            break;
        }
        effect->phase = 0x81;
        /* Fall through to the first frame. */
    case 0x81:
        for (i = 0; i < anim->count; i++) {
            rect = &anim->rect[i];
            /* Frame 0 removes the offset. D_801E60CC supplies the shared vertical shift. */
            x = anim->offsets[i] * anim->frame / 9;
            y = D_801E60CC[anim->frame];
            rect->left = D_801E607C[anim->frame][0] + x;
            rect->top = D_801E607C[anim->frame][1] + y;
            rect->right = D_801E607C[anim->frame][2] + x + 1;
            rect->bottom = D_801E607C[anim->frame][3] + y;
        }
        if ((u16)++anim->frame >= 10) {
            anim->timer = 20;
            effect->phase = 0x8A;
        }
        break;
    case 0x8A:
        /* A hold of N calls here needs an initial timer of N minus one. */
        if (--anim->timer < 0) {
            effect->phase = 1;
        }
        break;
    }
}

#undef effect
#undef anim

/* === Image slices and strips === */

/*
 * Animate five slices of image 4 for 14 samples each. Their first updates are 1, 4, 7, 10 and
 * 13. The last slice finishes on update 26, followed by 11 hold calls.
 */
void battle_effect_update_staggered_slices(u16 command, void *effect_data, void *animation_data)
{
#define effect ((EffectState *)effect_data)
#define anim ((RectangleAnimation *)animation_data)
    u32 initial;
    s32 index;
    s32 finished;
    switch (command) {
    case 0:
        bzero(anim, sizeof(*anim));
        for (initial = 0; initial < 5; initial++) {
            anim->rectangles[initial].kind = -1;
            /* Take ten texture columns per slice, beginning four columns into the image. */
            anim->rectangles[initial].tex_left = 4 + initial * 10;
            anim->rectangles[initial].tex_top = 0;
            anim->rectangles[initial].tex_right = 14 + initial * 10;
            anim->rectangles[initial].tex_bottom = 8;
        }
        anim->count = 1;
        break;
    case 0x80:
        for (index = 0; index < anim->count; index++) {
            if (anim->frame[index] < 14) {
                anim->rectangles[index].kind = 4;
                /*
                 * Each strip spans ten pixels horizontally and four on either side of the
                 * sampled Y.
                 */
                anim->rectangles[index].left = index * 10 - 24;
                anim->rectangles[index].right = index * 10 - 14;
                anim->rectangles[index].top = D_801E6130[anim->frame[index]] - 4;
                anim->rectangles[index].bottom = D_801E6130[anim->frame[index]] + 4;
                anim->frame[index]++;
                /*
                 * Growing the loop limit lets the next slice take its first step in this same
                 * call.
                 */
                if ((u32)index < 4 && anim->frame[index] >= 4) {
                    anim->count = index + 2;
                }
            }
        }
        finished = 0;
        for (index = 0; index < anim->count; index++) {
            finished += anim->frame[index] == 14;
        }
        if (finished == anim->count) {
            /* Once all five finish, count becomes the hold timer. */
            anim->count = 10;
            effect->phase = 0x8A;
        }
        break;
    case 0x8A:
        if (--anim->count < 0) {
            effect->phase = 1;
        }
        break;
    }
}

#undef effect
#undef anim

/*
 * Build image 11 from four strips. Update 21 sees all four past the 20 horizontal samples. The
 * final rectangle positions then hold for 17 calls.
 */
void battle_effect_update_alternating_strips(u16 command, void *effect_data, void *animation_data)
{
#define effect ((EffectState *)effect_data)
#define anim ((RectangleAnimation *)animation_data)
    s32 initial;
    s32 index;
    s32 finished;
    switch (command) {
    case 0:
        bzero(anim, sizeof(*anim));
        for (initial = 0; (u32)initial < 5; initial++) {
            anim->rectangles[initial].kind = -1;
        }
        /* Each strip keeps fixed destination and texture Y bounds throughout the animation. */
        for (initial = 0; initial < 4; initial++) {
            anim->rectangles[initial].top = D_801E63B0[initial][0];
            anim->rectangles[initial].bottom = D_801E63B0[initial][1];
            anim->rectangles[initial].tex_top = D_801E63B0[initial][2];
            anim->rectangles[initial].tex_bottom = D_801E63B0[initial][3];
        }
        anim->count = 1;
        break;
    case 0x80:
        index = 0;
        finished = 0;
        for (; index < 4; index++) {
            if (anim->frame[index] >= 20) {
                finished++;
                continue;
            }
            anim->rectangles[index].kind = 11;
            /* Odd strips sample from the left edge. Even strips end at texture X = 56. */
            if (index & 1) {
                anim->rectangles[index].left = D_801E6310[anim->frame[index]][0];
                anim->rectangles[index].right = D_801E6310[anim->frame[index]][1];
                anim->rectangles[index].tex_left = 0;
                anim->rectangles[index].tex_right = anim->rectangles[index].right - anim->rectangles[index].left;
            } else {
                u16 right;
                anim->rectangles[index].left = D_801E6310[anim->frame[index]][2];
                right = D_801E6310[anim->frame[index]][3];
                anim->rectangles[index].tex_right = 56;
                anim->rectangles[index].right = right;
                anim->rectangles[index].tex_left = 56 - (anim->rectangles[index].right - anim->rectangles[index].left);
            }
            anim->frame[index]++;
        }
        if (finished == 4) {
            anim->count = 16;
            effect->phase = 0x8A;
        }
        break;
    case 0x8A:
        if (--anim->count < 0) {
            effect->phase = 1;
        }
        break;
    }
}

#undef effect
#undef anim

/* === Paired images === */

/*
 * Scale image 7 at Y = -4, then image 8 at Y = 4. Each reads eight scale pairs from
 * D_801E63D0. Phase 0x8A lasts 11 calls.
 */
void battle_effect_update_image_pair_7_8(u16 command, void *effect_data, void *animation_data) {
    EffectState *effect = effect_data;
    AnimPair224 *pair = animation_data;
    switch (command) {
        case 0:
            pair->state = 7;
            pair->x = 0;
            pair->y = -4;
            pair->scale_x = pair->scale_y = 0.0f;
            /* Image -1 keeps the second rectangle hidden until phase 0x81 selects it. */
            pair->second_state = -1;
            pair->second_x = 0;
            pair->second_y = 4;
            pair->second_scale_x = pair->second_scale_y = 0.0f;
            pair->second_frame = 0;
            pair->frame = 0;
            break;
        case 0x80:
            pair->scale_x = D_801E63D0[pair->frame].x;
            pair->scale_y = D_801E63D0[pair->frame].y;
            pair->frame++;
            if (pair->frame >= 8) {
                pair->frame = 0;
                effect->phase++;
            }
            break;
        case 0x81:
            pair->second_state = 8;
            pair->second_scale_x = D_801E63D0[pair->second_frame].x;
            pair->second_scale_y = D_801E63D0[pair->second_frame].y;
            pair->second_frame++;
            if (pair->second_frame >= 8) {
                pair->frame = 10;
                effect->phase = 0x8A;
            }
            break;
        case 0x8A:
            /* The signed test succeeds after the unsigned counter passes through zero. */
            if ((s32)--pair->frame < 0) {
                effect->phase = 1;
            }
            break;
    }
}

/*
 * Scale images 7 and 9 in sequence using five samples each from D_801E6410. Keep the last
 * scales during the 11 call hold.
 */
void battle_effect_update_image_pair_7_9(u16 command, void *effect_data, void *animation_data) {
    EffectState *effect = effect_data;
    AnimPair224 *pair = animation_data;
    switch (command) {
        case 0:
            pair->state = 7;
            pair->x = 0;
            pair->y = -4;
            pair->scale_x = pair->scale_y = 0.0f;
            pair->second_state = -1;
            pair->second_x = 0;
            pair->second_y = 4;
            pair->second_scale_x = pair->second_scale_y = 0.0f;
            pair->frame = 0;
            break;
        case 0x80:
            pair->scale_x = D_801E6410[pair->frame].x;
            pair->scale_y = D_801E6410[pair->frame].y;
            pair->frame++;
            if (pair->frame >= 5) {
                /* Begin the second table pass at its first sample. */
                pair->second_frame = 0;
                effect->phase++;
            }
            break;
        case 0x81:
            pair->second_state = 9;
            pair->second_scale_x = D_801E6410[pair->second_frame].x;
            pair->second_scale_y = D_801E6410[pair->second_frame].y;
            pair->second_frame++;
            if (pair->second_frame >= 5) {
                pair->frame = 10;
                effect->phase = 0x8A;
            }
            break;
        case 0x8A:
            if ((s32)--pair->frame < 0) {
                effect->phase = 1;
            }
            break;
    }
}

/*
 * Start image 6 at unit scale and image 8 at zero scale. Use ten samples for the first and
 * eight for the second before holding for 11 calls.
 */
void battle_effect_update_image_pair_6_8(u16 command, void *effect_data, void *animation_data) {
    EffectState *effect = effect_data;
    AnimPair224 *pair = animation_data;
    switch (command) {
        case 0:
            pair->state = 6;
            pair->x = 0;
            pair->y = -4;
            pair->second_state = 8;
            pair->second_x = 0;
            pair->second_y = 4;
            pair->second_scale_x = pair->second_scale_y = 0.0f;
            pair->scale_x = pair->scale_y = 1.0f;
            pair->second_frame = 0;
            pair->frame = 0;
            break;
        case 0x80:
            pair->scale_x = D_801E6438[pair->frame].x;
            pair->scale_y = D_801E6438[pair->frame].y;
            pair->frame++;
            if (pair->frame >= 10) {
                effect->phase++;
            }
            break;
        case 0x81:
            /* Only the second image uses D_801E6488. */
            pair->second_scale_x = D_801E6488[pair->second_frame].x;
            pair->second_scale_y = D_801E6488[pair->second_frame].y;
            pair->second_frame++;
            if (pair->second_frame >= 8) {
                pair->frame = 10;
                effect->phase = 0x8A;
            }
            break;
        case 0x8A:
            if ((s32)--pair->frame < 0) {
                effect->phase = 1;
            }
            break;
    }
}

/* === Fading pairs and numbers === */

/*
 * Scale images 13 and 14 for ten updates each, hold for 12 and fade for 11. With uninterrupted
 * updates the node reaches phase 1 on call 43.
 */
void battle_effect_update_fading_pair_13_14(u16 command, void *effect_data, void *animation_data) {
    EffectState *effect = effect_data;
    AnimFade224 *fade = animation_data;
    AnimPair224 *pair = &fade->pair;

    switch (command) {
        case 0:
            bzero(fade, sizeof(*fade));
            pair->state = 0xD;
            pair->x = 0;
            pair->y = -4;
            pair->scale_x = pair->scale_y = 0.0f;
            pair->second_state = 0xE;
            pair->second_x = 0;
            pair->second_y = 4;
            pair->second_scale_x = pair->second_scale_y = 0.0f;
            pair->second_frame = 0;
            pair->frame = 0;
            fade->alpha = 0xFF;
            break;
        case 0x80:
            pair->scale_x = D_801E6438[pair->frame].x;
            pair->scale_y = D_801E6438[pair->frame].y;
            pair->frame++;
            if (pair->frame >= 10) {
                effect->phase = 0x81;
                pair->second_frame = 0;
                pair->frame = 0;
            }
            break;
        case 0x81:
            pair->second_scale_x = D_801E6438[pair->frame].x;
            pair->second_scale_y = D_801E6438[pair->frame].y;
            pair->frame++;
            if (pair->frame >= 10) {
                effect->phase = 0x82;
                pair->second_frame = 0;
                pair->frame = 0;
            }
            break;
        case 0x82:
            /* The test reads the old counter, so values 0 through 11 all consume a call. */
            if ((s32)pair->frame++ >= 11) {
                effect->phase = 0x83;
                pair->second_frame = 0;
                pair->frame = 0;
            }
            break;
        case 0x83:
            /* Include both endpoints. Sample 0 gives 255 and sample 10 gives zero. */
            fade->alpha = 0xFF - (s32)(pair->frame * 0xFF) / 10;
            if ((s32)++pair->frame >= 11) {
                effect->phase = 1;
            }
            break;
    }
}

/*
 * Scale images 15 and 16 in turn with the same ten sample table. Phase 0x82 holds for 12 calls
 * and phase 0x83 fades both images over 11 more.
 */
void battle_effect_update_fading_pair_15_16(u16 command, void *effect_data, void *animation_data) {
    EffectState *effect = effect_data;
    AnimFade224 *fade = animation_data;
    AnimPair224 *pair = &fade->pair;

    switch (command) {
        case 0:
            bzero(fade, sizeof(*fade));
            pair->state = 0xF;
            pair->x = 0;
            pair->y = -4;
            pair->scale_x = pair->scale_y = 0.0f;
            pair->second_state = 0x10;
            pair->second_x = 0;
            pair->second_y = 4;
            pair->second_scale_x = pair->second_scale_y = 0.0f;
            pair->second_frame = 0;
            pair->frame = 0;
            fade->alpha = 0xFF;
            break;
        case 0x80:
            pair->scale_x = D_801E6438[pair->frame].x;
            pair->scale_y = D_801E6438[pair->frame].y;
            pair->frame++;
            if (pair->frame >= 10) {
                effect->phase = 0x81;
                pair->second_frame = 0;
                pair->frame = 0;
            }
            break;
        case 0x81:
            pair->second_scale_x = D_801E6438[pair->frame].x;
            pair->second_scale_y = D_801E6438[pair->frame].y;
            pair->frame++;
            if (pair->frame >= 10) {
                /* Reset the shared frame index before counting the hold. */
                effect->phase = 0x82;
                pair->second_frame = 0;
                pair->frame = 0;
            }
            break;
        case 0x82:
            if ((s32)pair->frame++ >= 11) {
                effect->phase = 0x83;
                pair->second_frame = 0;
                pair->frame = 0;
            }
            break;
        case 0x83:
            /* Keep the divisor one below the sample count so the fade reaches zero. */
            fade->alpha = 0xFF - (s32)(pair->frame * 0xFF) / 10;
            if ((s32)++pair->frame >= 11) {
                effect->phase = 1;
            }
            break;
    }
}

/*
 * Scale the digits for ten calls, then image 17 for ten more. Hold the combined display for 12
 * calls and fade both parts with one alpha over the last 11.
 */
void battle_effect_update_fading_digits_and_image(u16 command, void *effect_data, void *animation_data)
{
#define effect ((EffectState *)effect_data)
#define anim ((ScaledDigits *)animation_data)
    u8 digits[5];
    int i, left;
    switch (command) {
    case 0:
        bzero(anim, sizeof(*anim));
        clear_digits(anim->rect);
        anim->count = split_digits(effect->value, digits);
        for (i = 0; i < anim->count; i++) {
            anim->rect[i].digit = digits[i];
            /* Space eight pixel rectangles seven pixels apart, from Y = -9 to Y = 1. */
            left = i * 7 - anim->count * 7 / 2;
            anim->rect[i].left = left;
            anim->rect[i].right = left + 8;
            anim->rect[i].top = -9;
            anim->rect[i].bottom = 1;
            anim->rect[i].left *= D_801E6438[0].x;
            anim->rect[i].right *= D_801E6438[0].x;
            anim->rect[i].top *= D_801E6438[0].y;
            anim->rect[i].bottom *= D_801E6438[0].y;
        }
        /* Place the image five pixels below the anchor and hide it until its scale is set. */
        anim->kind = 17;
        anim->x = 0;
        anim->y = 5;
        anim->scale_x = anim->scale_y = 0.0f;
        anim->frame = anim->digit_frame = 0;
        anim->alpha = 255;
        break;
    case 0x80:
        for (i = 0; i < anim->count; i++) {
            /*
             * Rebuild the unscaled bounds each time. Each product narrows back to a signed
             * halfword.
             */
            anim->rect[i].left = i * 7 - anim->count * 7 / 2;
            anim->rect[i].right = anim->rect[i].left + 8;
            anim->rect[i].top = -9;
            anim->rect[i].bottom = 1;
            anim->rect[i].left *= D_801E6438[anim->digit_frame].x;
            anim->rect[i].right *= D_801E6438[anim->digit_frame].x;
            anim->rect[i].top *= D_801E6438[anim->digit_frame].y;
            anim->rect[i].bottom *= D_801E6438[anim->digit_frame].y;
        }
        if (++anim->digit_frame >= 10) {
            effect->phase = 0x81;
            anim->frame = anim->digit_frame = 0;
        }
        break;
    case 0x81:
        anim->scale_x = D_801E6438[anim->frame].x;
        anim->scale_y = D_801E6438[anim->frame].y;
        if (++anim->frame >= 10) {
            effect->phase = 0x82;
            anim->frame = 0;
        }
        break;
    case 0x82:
        if ((s32)anim->frame++ >= 11) {
            effect->phase = 0x83;
            anim->frame = anim->digit_frame = 0;
        }
        break;
    case 0x83:
        /* The image and digits draw with the same low byte of this halfword. */
        anim->alpha = 255 - (s32)(anim->frame * 255) / 10;
        if ((s32)++anim->frame >= 11) {
            effect->phase = 1;
        }
        break;
    }
}

#undef effect
#undef anim

/* === Free and active lists === */

/* Pop the first free node and clear its kind, or return null when the free list is empty. */
Fx224 *battle_effect_pop_free_node(void) {
    Fx224 *o = ((void *)0);
    if (g_battle_effect_free_head != 0xFFFF) {
        o = &g_battle_effect_pool[g_battle_effect_free_head];
        o->kind = 0;
        g_battle_effect_free_head = o->link;
    }
    return o;
}

/* Clear the kind and push a detached pool node onto the free list by index. */
inline void battle_effect_push_free_node(Fx224 *o) {
    o->kind = 0;
    o->link = g_battle_effect_free_head;
    g_battle_effect_free_head = o - g_battle_effect_pool;
}

/*
 * Make o the newest active node. The caller supplies a prev link of 0xFFFF. An empty list also
 * needs its tail set to this node.
 */
void battle_effect_prepend_active_node(Fx224 *o) {
    u16 idx = o - g_battle_effect_pool;
    u16 prev;
    if (g_battle_effect_active_head != 0xFFFF) {
        Fx224 *q = g_battle_effect_pool + g_battle_effect_active_head;
        q->prev = idx;
    }
    prev = g_battle_effect_active_head;
    g_battle_effect_active_head = idx;
    o->next = prev;
    if (g_battle_effect_active_tail == 0xFFFF) {
        g_battle_effect_active_tail = idx;
    }
}

/*
 * Repair both neighbors and either affected endpoint. Clear kind but preserve the node's
 * links.
 */
static __inline__ void unlink_effect(Fx224 *node)
{
    u16 index = node - g_battle_effect_pool;

    if (node->prev != 0xFFFF) {
        Fx224 *adjacent = g_battle_effect_pool + node->prev;
        adjacent->next = node->next;
    }
    if (node->next != 0xFFFF) {
        Fx224 *adjacent = g_battle_effect_pool + node->next;
        adjacent->prev = node->prev;
    }
    if (g_battle_effect_active_tail == index) {
        g_battle_effect_active_tail = node->prev;
    }
    if (g_battle_effect_active_head == index) {
        g_battle_effect_active_head = node->next;
    }
    node->kind = 0;
}

/* Detach an active node. Returning it to the free list is a separate operation. */
void battle_effect_unlink_active_node(Fx224 *node)
{
    unlink_effect(node);
}

/*
 * Reset the new effect's offset. For each other node on the same actor, subtract the new
 * kind's spacing from its target Y and restart its speed at one.
 */
void battle_effect_offset_same_group(Fx224 *a) {
    s32 i = g_battle_effect_active_head;
    Fx224 *o;
    a->y = 0;
    a->floor = 0;
    a->speed = 0;
    if (i == 0xFFFF) {
        return;
    }
    do {
        o = &g_battle_effect_pool[i];
        if (o != a && o->group == a->group) {
            o->floor -= D_801E5FF0[a->kind];
            o->speed = 1;
        }
        i = o->next;
    } while (i != 0xFFFF);
}

/* === Spawning and stacking === */

/* Take a free node for the spawn path, returning null when the active tail must be reused. */
static __inline__ Fx224 *take_free_effect(void) {
    Fx224 *node = ((void *)0);
    if (g_battle_effect_free_head != 0xFFFF) {
        node = &g_battle_effect_pool[g_battle_effect_free_head];
        node->kind = 0;
        g_battle_effect_free_head = node->link;
    }
    return node;
}

/* Return an unlinked node to the free chain without overwriting its active links. */
static __inline__ void return_effect_to_free_list(Fx224 *node) {
    /* Retail clears kind again when the unlinked node enters the free list. */
    ((volatile Fx224 *)node)->kind = 0;
    node->link = g_battle_effect_free_head;
    g_battle_effect_free_head = node - g_battle_effect_pool;
}

/* Link a new effect at the head and point the previous head back to it. */
static __inline__ void prepend_effect(Fx224 *node) {
    u16 index = node - g_battle_effect_pool;
    u16 prev;
    if (g_battle_effect_active_head != 0xFFFF) {
        Fx224 *previous_head = g_battle_effect_pool + g_battle_effect_active_head;
        previous_head->prev = index;
    }
    prev = g_battle_effect_active_head;
    g_battle_effect_active_head = index;
    node->next = prev;
    if (g_battle_effect_active_tail == 0xFFFF) {
        g_battle_effect_active_tail = index;
    }
}

/*
 * Apply the spacing rule used by battle_effect_spawn. Repeated spawns shift the target again
 * even while an earlier shift is in progress.
 */
static __inline__ void offset_matching_effects(Fx224 *effect) {
    s32 index = g_battle_effect_active_head;
    Fx224 *node;
    effect->y = 0;
    effect->floor = 0;
    effect->speed = 0;
    if (index == 0xFFFF) {
        return;
    }
    do {
        node = &g_battle_effect_pool[index];
        if (node != effect && node->group == effect->group) {
            /* Use the incoming kind for every matching node, regardless of each older kind. */
            node->floor -= D_801E5FF0[effect->kind];
            node->speed = 1;
        }
        index = node->next;
    } while (index != 0xFFFF);
}

/*
 * Queue a message for the roster entry at record. Choose a supported nonzero kind because the
 * tables are indexed directly and the update loop skips kind zero.
 *
 * In func_0021EBBC, commands 0x0C and 0x32 send the requested damage as kind 1 before limiting
 * HP loss. For instance, a hit of 50 on a target with 12 HP sends 50 even though only 12 HP
 * are lost. The value 0xFFFF skips both operations. Command 0x18 sends the original recovery
 * amount as kind 2 even when battle_actor_limit_hp_gain reduces the gain. To display the
 * actual change, adjust the amount at the call site.
 *
 * Command 0x36 reads the kind from byte 0xA5 and the value from bytes 0xA6 and 0xA7, high byte
 * first. For rewards, battle_update_post_battle_rewards uses kinds 15 and 16 for higher and
 * lower alignment, 17 for experience gained and 12 after leveling up. That routine counts its
 * own wait time.
 */
void battle_effect_spawn(void *record, int kind, int value)
{
    Fx224 *node = take_free_effect();
    /* A full pool evicts the oldest active node, even if it belongs to a different actor. */
    while (!node) {
        node = &g_battle_effect_pool[g_battle_effect_active_tail];
        unlink_effect(node);
        return_effect_to_free_list(node);
        node = take_free_effect();
    }
    node->kind = kind;
    node->group = (s32)record;
    node->unk10 = value;
    node->next = node->prev = 0xFFFF;
    prepend_effect(node);
    /*
     * The callback owns initialization of the reused 0x60 bytes at 0x24. Spawn then forces
     * phase 0x80 regardless of any phase written during initialization.
     */
    g_battle_effect_update_table[kind](0, node, node->unk22 + 2);
    node->state = 0x80;
    offset_matching_effects(node);
}

/*
 * Move each offset toward a smaller target, adding one to speed each step. Clamp on arrival.
 * Starting at zero with speed 1 and target -6 gives offsets -1, -3 and -6.
 */
void battle_effect_advance_vertical_offsets(void) {
    s32 i = g_battle_effect_active_head;
    Fx224 *o;
    if (i == 0xFFFF) {
        return;
    }
    do {
        o = &g_battle_effect_pool[i];
        i = o->y;
        if (o->floor < i) {
            o->y -= o->speed;
            o->speed++;
            if (o->y <= o->floor) {
                o->y = o->floor;
                o->speed = 0;
            }
        }
        i = o->next;
    } while (i != 0xFFFF);
}

/* Advance surviving nodes from newest to oldest after the animation pass. */
static __inline__ void advance_effect_positions(void) {
    s32 index = g_battle_effect_active_head;
    Fx224 *node;
    if (index == 0xFFFF) {
        return;
    }
    do {
        node = &g_battle_effect_pool[index];
        index = node->y;
        if (node->floor < index) {
            node->y -= node->speed;
            node->speed++;
            if (node->y <= node->floor) {
                node->y = node->floor;
                node->speed = 0;
            }
        }
        index = node->next;
    } while (index != 0xFFFF);
}

/* === Animation dispatch === */

/*
 * Walk oldest to newest. When a callback writes phase 1, its node stays linked until the next
 * scan. Other phases below 0x80 skip dispatch and remain active.
 */
void battle_effect_update_all(void)
{
    s32 index = g_battle_effect_active_tail;
    while (index != 0xFFFF) {
        Fx224 *node = &g_battle_effect_pool[index];
        if (node->kind != 0) {
            /*
             * Treat the phase as unsigned so all values from 0x80 upward reach the callback.
             */
            if ((u16)node->state < 0x80) {
                if ((u16)node->state == 1) {
                    unlink_effect(node);
                    return_effect_to_free_list(node);
                }
            } else {
                g_battle_effect_update_table[node->kind](node->state, node, node->unk22 + 2);
            }
        }
        /* Unlinking and recycling leave prev intact for this traversal. */
        index = node->prev;
    }
    advance_effect_positions();
}

/* === Digit and image drawing === */

/* Clip negative screen edges in quarter pixels and shift the texture origin to match. */
#define MAXIMUM(a, b) ((a) > (b) ? (a) : (b))
#define MINIMUM(a, b) ((a) < (b) ? (a) : (b))
#define PAIR COMBAT_DRAW_PAIR
#define PRODUCT(coord, step) (((s16)(coord) * (s16)(step)) >> 7)
#define CLIP_TEX(coord, step) ((s16)(step) < 0 ? MAXIMUM(PRODUCT(coord, step), 0) : MINIMUM(PRODUCT(coord, step), 0))
#define QUARTER(v) ((s32)((u32)(v) * 4u))
#define PIXEL(v) MAXIMUM((s16)QUARTER(v), 0)

/* Draw up to four digit rectangles relative to the supplied anchor using resource 0x32284E. */
void battle_effect_draw_digit_rectangles(u8 *rectangles, s32 x, s32 y)
{
    BattleImageRecord *texture = battle_scene_get_cached_resource(0x32284E);
    u32 i;
    /* Reuse the loaded texture while its pixel address matches the cache key. */
    if (D_801D06F8 != (s32)texture->data) {
        PAIR(0xFD100000, (u32)((u8 *)texture + (func_00201E08(0, texture->w, texture->h) + 8)));
        PAIR(0xE8000000, 0);
        PAIR(0xF5000100, 0x07000000);
        PAIR(0xE6000000, 0);
        PAIR(0xF0000000, 0x0703C000);
        PAIR(0xE7000000, 0);
        PAIR(0xFD500000, (u32)texture->data);
        PAIR(0xF5500000, 0x07080200);
        PAIR(0xE6000000, 0);
        PAIR(0xF3000000, 0x07000000 |
             COMBAT_DRAW_FIELD(MINIMUM(((texture->w * texture->h + 3) >> 2) - 1, 2047), 12, 12) |
             COMBAT_DRAW_FIELD((2048 + MAXIMUM(1, texture->w / 16) - 1) / MAXIMUM(1, texture->w / 16), 0, 12));
        PAIR(0xE7000000, 0);
        PAIR(0xF5400000 | COMBAT_DRAW_FIELD(((texture->w >> 1) + 7) >> 3, 9, 9), 0x00080200);
        PAIR(0xF2000000, COMBAT_DRAW_FIELD((texture->w - 1) * 4, 12, 12) |
                         COMBAT_DRAW_FIELD((texture->h - 1) * 4, 0, 12));
        D_801D06F8 = (s32)texture->data;
    }
    for (i = 0; i < 4; i++) {
        DigitRectangle *rect = &((DigitRectangle *)rectangles)[i];
        s32 ds, dt;
        if (rect->digit == -1) {
            break;
        }
        /* Zero spans keep the numerator before the shift by six. */
        ds = 0x80000;
        if (rect->right != rect->left) {
            ds = 0x80000 / (rect->right - rect->left);
        }
        ds >>= 6;
        dt = 0xA0000;
        if (rect->bottom != rect->top) {
            dt = 0xA0000 / (rect->bottom - rect->top);
        }
        dt >>= 6;
        PAIR(0xE7000000, 0);
        PAIR(0xF2000000, COMBAT_DRAW_FIELD((rect->digit * 32) | 28, 12, 12) | 40);
        PAIR(0xE7000000, 0);
        PAIR(0xE4000000 | COMBAT_DRAW_FIELD(PIXEL((u16)rect->right + x), 12, 12) |
                 COMBAT_DRAW_FIELD(PIXEL((u16)rect->bottom + y), 0, 12),
             COMBAT_DRAW_FIELD(PIXEL((u16)rect->left + x), 12, 12) |
                 COMBAT_DRAW_FIELD(PIXEL((u16)rect->top + y), 0, 12));
        /* Each digit advances the starting texture coordinate by 256 before clipping. */
        PAIR(0xE1000000,
             COMBAT_DRAW_FIELD(rect->digit * 256 -
                               ((s16)QUARTER((u16)rect->left + x) < 0 ?
                                CLIP_TEX(QUARTER((u16)rect->left + x), ds) : 0), 16, 16) |
             COMBAT_DRAW_FIELD(0 - (QUARTER(y + rect->top) < 0 ?
                                    CLIP_TEX(QUARTER((s16)(rect->top + y)), dt) : 0), 0, 16));
        PAIR(0xF1000000, COMBAT_DRAW_FIELD(ds, 16, 16) | COMBAT_DRAW_FIELD(dt, 0, 16));
        PAIR(0xE7000000, 0);
    }
}

/* Subtracting the unsigned negation preserves KMC's ADDU operand order. */
#define ADD_OFFSET(origin, delta) ((u32)(origin) - (0u - (u32)(delta)))

#define SCALED_RECTANGLE_AT(p) ((ScaledRectangle *)(p))

/*
 * Center an eight row image at the supplied anchor plus its local offset and apply both
 * scales.
 */
void battle_effect_draw_scaled_image(u8 *data, s32 x, s32 y)
{
    s32 vertical_value, center_x;
    BattleImageRecord *texture;
    u8 *pixels;
    s32 horizontal, vertical;
    float scaled_w, scaled_h, step_s, step_t;
    s32 half_width, half_height, top_offset;

    if (SCALED_RECTANGLE_AT(data)->image == -1 || SCALED_RECTANGLE_AT(data)->scale_x == 0.0f || SCALED_RECTANGLE_AT(data)->scale_y == 0.0f)
        return;
    texture = battle_scene_get_cached_resource(0x321B8C);
    /* Skip the eight byte header and eight texture rows per preceding image. */
    pixels = (u8 *)texture + (func_00201E38(texture->siz, texture->w) *
                              ((u32)SCALED_RECTANGLE_AT(data)->image << 3) + 8);
    if (D_801D06F8 != (s32)pixels) {
        PAIR(0xFD100000, (u32)((u8 *)texture + (func_00201E08(1, texture->w, texture->h) + 8)));
        PAIR(0xE8000000, 0);
        PAIR(0xF5000100, 0x07000000);
        PAIR(0xE6000000, 0);
        PAIR(0xF0000000, 0x073FC000);
        PAIR(0xE7000000, 0);
        PAIR(0xFD500000, (u32)pixels);
        PAIR(0xF5500000, 0x07000000);
        PAIR(0xE6000000, 0);
        PAIR(0xF3000000, 0x07000000 |
             COMBAT_DRAW_FIELD(MINIMUM((texture->w * 4) - 1, 2047), 12, 12) |
             COMBAT_DRAW_FIELD((2048 + MAXIMUM(1, texture->w / 8) - 1) / MAXIMUM(1, texture->w / 8), 0, 12));
        PAIR(0xE7000000, 0);
        PAIR(0xF5480000 | COMBAT_DRAW_FIELD((texture->w + 7) >> 3, 9, 9), 0);
        PAIR(0xF2000000, COMBAT_DRAW_FIELD((texture->w - 1) * 4, 12, 12) | 28);
        D_801D06F8 = (s32)pixels;
    }
    /* KMC reuses the texture-width register when forming the vertical center. */
    vertical_value = texture->w;
    scaled_w = (float)vertical_value * SCALED_RECTANGLE_AT(data)->scale_x;
    center_x = SCALED_RECTANGLE_AT(data)->x;
    center_x = ADD_OFFSET(x, center_x);
    x = QUARTER(center_x);
    vertical_value = SCALED_RECTANGLE_AT(data)->y;
    vertical_value = ADD_OFFSET(y, vertical_value);
    y = QUARTER(vertical_value);
    scaled_h = SCALED_RECTANGLE_AT(data)->scale_y * 8.0f;
    scaled_w *= 4.0f;
    scaled_h *= 4.0f;
    horizontal = (s32)scaled_w;
    vertical = (s32)scaled_h;
    half_width = horizontal / 2;
    half_height = vertical / 2;
    top_offset = -half_height;
    /* Texture steps vary inversely with the displayed scale on each axis. */
    step_s = 1024.0f / SCALED_RECTANGLE_AT(data)->scale_x;
    step_t = 1024.0f / SCALED_RECTANGLE_AT(data)->scale_y;
    /* Once the half extents are known, these locals carry the texture steps. */
    horizontal = (s32)step_s;
    vertical = (s32)step_t;
    PAIR(0xE7000000, 0);
    PAIR(0xE4000000 | COMBAT_DRAW_FIELD(MAXIMUM((s16)(x + half_width), 0), 12, 12) |
         COMBAT_DRAW_FIELD(MAXIMUM((s16)(y + half_height), 0), 0, 12),
         COMBAT_DRAW_FIELD(MAXIMUM((s16)(x - half_width), 0), 12, 12) |
         COMBAT_DRAW_FIELD(MAXIMUM((s16)(y + top_offset), 0), 0, 12));
    PAIR(0xE1000000,
         COMBAT_DRAW_FIELD((s16)(x - half_width) < 0 ? -CLIP_TEX(x - half_width, horizontal) : 0, 16, 16) |
         COMBAT_DRAW_FIELD(y + top_offset < 0 ? -CLIP_TEX(y + top_offset, vertical) : 0, 0, 16));
    PAIR(0xF1000000, COMBAT_DRAW_FIELD(horizontal, 16, 16) | COMBAT_DRAW_FIELD(vertical, 0, 16));
    PAIR(0xE7000000, 0);
}

#define TEXTURE_RECTANGLE_AT(p) ((TextureRectangle *)(p))

/* Draw a signed byte region relative to the anchor, skipping absent images and empty spans. */
void battle_effect_draw_image_region(u8 *data, s32 x, s32 y)
{
    BattleImageRecord *texture;
    u8 *pixels;
    float scale_s, scale_t;
    s32 horizontal, vertical;

    if (TEXTURE_RECTANGLE_AT(data)->image == -1)
        return;
    horizontal = TEXTURE_RECTANGLE_AT(data)->right - TEXTURE_RECTANGLE_AT(data)->left;
    if (horizontal == 0)
        return;
    vertical = TEXTURE_RECTANGLE_AT(data)->bottom - TEXTURE_RECTANGLE_AT(data)->top;
    if (vertical == 0)
        return;
    /* Scale each texture span by its own destination span before conversion to fixed point. */
    scale_s = (float)(TEXTURE_RECTANGLE_AT(data)->s1 - TEXTURE_RECTANGLE_AT(data)->s0) / horizontal;
    scale_t = (float)(TEXTURE_RECTANGLE_AT(data)->t1 - TEXTURE_RECTANGLE_AT(data)->t0) / vertical;

    texture = battle_scene_get_cached_resource(0x321B8C);
    pixels = (u8 *)texture + (func_00201E38(texture->siz, texture->w) *
                              ((u32)TEXTURE_RECTANGLE_AT(data)->image << 3) + 8);
    if (D_801D06F8 != (s32)pixels) {
        PAIR(0xFD100000, (u32)((u8 *)texture + (func_00201E08(1, texture->w, texture->h) + 8)));
        PAIR(0xE8000000, 0);
        PAIR(0xF5000100, 0x07000000);
        PAIR(0xE6000000, 0);
        PAIR(0xF0000000, 0x073FC000);
        PAIR(0xE7000000, 0);
        PAIR(0xFD500000, (u32)pixels);
        PAIR(0xF5500000, 0x07080200);
        PAIR(0xE6000000, 0);
        PAIR(0xF3000000, 0x07000000 |
             COMBAT_DRAW_FIELD(MINIMUM((texture->w * 4) - 1, 2047), 12, 12) |
             COMBAT_DRAW_FIELD((2048 + MAXIMUM(1, texture->w / 8) - 1) / MAXIMUM(1, texture->w / 8), 0, 12));
        PAIR(0xE7000000, 0);
        PAIR(0xF5480000 | COMBAT_DRAW_FIELD((texture->w + 7) >> 3, 9, 9), 0x00080200);
        PAIR(0xF2000000, COMBAT_DRAW_FIELD((texture->w - 1) * 4, 12, 12) | 28);
        D_801D06F8 = (s32)pixels;
    }
    /* Reuse the span locals for the texture steps, with ten fractional bits. */
    horizontal = (s32)(scale_s * 1024.0f);
    vertical = (s32)(scale_t * 1024.0f);
    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);
    {
        /* Preserve the unsigned byte reads before signed coordinate arithmetic. */
        s32 right;
        s32 bottom;
        s32 left;
        s32 top;
        CombatDrawCommand *command = g_display_list_cursor++;
        right = (s8)*(volatile u8 *)&TEXTURE_RECTANGLE_AT(data)->right;
        bottom = (s8)*(const volatile u8 *)&TEXTURE_RECTANGLE_AT(data)->bottom;
        command->first = 0xE4000000 | COMBAT_DRAW_FIELD(PIXEL(right + x), 12, 12) |
                         COMBAT_DRAW_FIELD(PIXEL(bottom + y), 0, 12);
        left = (s8)*(volatile u8 *)&TEXTURE_RECTANGLE_AT(data)->left;
        top = (s8)*(volatile u8 *)&TEXTURE_RECTANGLE_AT(data)->top;
        command->second = COMBAT_DRAW_FIELD(PIXEL(left + x), 12, 12) |
                          COMBAT_DRAW_FIELD(PIXEL(top + y), 0, 12);
    }
    PAIR(0xE1000000,
         COMBAT_DRAW_FIELD(((u32)(s32)TEXTURE_RECTANGLE_AT(data)->s0 << 5) -
                           ((s16)QUARTER((u16)(TEXTURE_RECTANGLE_AT(data)->left + x)) < 0 ?
                            CLIP_TEX(QUARTER((s16)(TEXTURE_RECTANGLE_AT(data)->left + x)), horizontal) : 0),
                           16, 16) |
         COMBAT_DRAW_FIELD(TEXTURE_RECTANGLE_AT(data)->t0 * 32 -
                           (QUARTER(y + TEXTURE_RECTANGLE_AT(data)->top) < 0 ?
                            CLIP_TEX(QUARTER((s16)(TEXTURE_RECTANGLE_AT(data)->top + y)), vertical) : 0),
                           0, 16));
    PAIR(0xF1000000, COMBAT_DRAW_FIELD(horizontal, 16, 16) | COMBAT_DRAW_FIELD(vertical, 0, 16));
    PAIR(0xE7000000, 0);
}

/* === Attack label palette and image === */

/*
 * Draw the cached attack label 60 pixels left of the supplied X. The low byte of the key
 * selects the effective element. The complete key selects the image. Change the palette
 * mapping here to recolor the label.
 */
void battle_effect_draw_attack_label(u8 *effect, s32 x, s32 y)
{
    StrikeEffect *entry = (StrikeEffect *)effect;
    StrikeDrawState *state = &entry->draw;
    u16 equipment = entry->actor->equipment_slot_0;
    u8 palette;

    x -= 60;
    /*
     * For attack elements 0xFF or 0x0F, all four equipment arguments refer to slot zero. No
     * other equipped slot can affect this lookup.
     */
    palette = attack_get_effective_element((u8)state->image_key, equipment, equipment, equipment, equipment);
    switch (palette) {
    /* Elements 0 through 7 map directly. The remaining cases share colors or use entry 8. */
    case 0: case 1: case 2: case 3:
    case 4: case 5: case 6: case 7:
        break;
    case 11:
        palette = 3;
        break;
    case 12:
        palette = 4;
        break;
    case 9: case 13:
        palette = 1;
        break;
    case 10: case 14:
        palette = 2;
        break;
    default:
        palette = 8;
        break;
    }

    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | state->alpha);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xE3001201, 0x2000);
    /*
     * Each palette occupies eight bytes. The primitive color above carries the animation
     * alpha.
     */
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_801D0830 + palette * 8));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    /* Keys from 0xA0 upward use label index 0x64. A cache miss can decode a 90 by 15 strip. */
    func_001F913C((Size1F *)battle_scene_get_cached_attack_label(battle_get_attack_label_index(state->image_key)), x, y);
    /* Invalidate the texture address so the next effect reloads its image. */
    D_801D06F8 = 0;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801E6518);
}

typedef struct TerminalTriple { float values[3]; } TerminalTriple;

const double float_00229ef8 = 0.1;
const TerminalTriple D_801E6C30 = { { 0.0f, 0.5f, 1.0f } };
const TerminalTriple D_801E6C3C = { { 45.0f, 15.0f, 0.0f } };
