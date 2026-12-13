/*
 * Scrolling captions and stored slide playback for descriptor 15.
 *
 * D_801B94B8 owns the scene. Its primary task reads Descriptor15Cue rows from
 * D_801B8D00 into 20 display slots. Its secondary task advances seven slides using
 * D_801B94A8. Each task keeps its own data at offset 0x18 and selects the shared
 * interpolation target before stepping a fade.
 *
 * Edit cue spacing and slide durations together. The primary task prepares slides 0
 * through 3 up front, then builds one more after each kind 7 pair. Playback never
 * checks readiness. Slides 5 and 6 reuse the storage for 0 and 1, so schedule each
 * replacement after the old image leaves the blend.
 */

#include "common/bcopy.h"
#include "game/boot_mode_message_fields.h"
#include "game/combat_draw_commands.h"
#include "game/descriptor_15_frame.h"
#include "game/descriptor_15_image.h"
#include "game/descriptor_15_image_slots.h"
#include "game/descriptor_15_palettes.h"
#include "game/descriptor_15_tasks.h"
#include "game/display_list_cursor.h"
#include "game/loader_2447a0_texture.h"
#include "game/sound_channel_services.h"

/* === Playback records and scene resources === */

typedef struct {
    s16 index;
    u8 pad02[2];
    s32 delay;
    s16 first, second;
} Descriptor15Fade;

typedef struct {
    u8 *text;
    s16 x, y;
    s16 alpha;
    u8 kind;
    u8 flags;
} Descriptor15Caption;

typedef struct {
    s32 index;
    s32 delay;
    Descriptor15Caption *captions;
} Descriptor15Sequence;

typedef struct {
    u8 *text;
    u8 kind;
    u8 pad05[3];
    s32 delay;
} Descriptor15Cue;

extern u8 D_80190CA0[];
extern u8 D_801BA568[][2];
extern s8 D_801B942C[][2];
extern u8 D_801B94C0[];
extern u16 D_801B94A8[];
extern Descriptor15Cue D_801B8D00[];
extern s16 D_801BA560;
extern u8 D_801B93F0[];
extern SoundChannel g_bgm_sound_channel;
extern u8 D_801B9508[];

void cutscene_slide_render_to_buffer(s32 index);
void cutscene_slide_prepare_arena(void);
void cutscene_slide_alloc_buffers(void);
void func_0004ef60(void);
void func_001E0B60(void);
void func_801AAAC0(void);
void bzero(void *destination, s32 bytes);
void *resource_load_decompressed(u32 key);
s32 func_00050620(u8 **cursor);
u8 *func_000507e8(s32 id);
void cutscene_slide_free_buffers(void);
void func_0004f1bc(void);
void cutscene_slide_restore_arena(void);
void cutscene_slide_draw(s32 index, s32 alpha);
void cutscene_slide_draw_blend(s32 previous, s32 index, s32 alpha, s32 blend);

/* === Record font === */

/*
 * Return a 112 byte glyph or null. Control values 1, 2 and 3 identify space, tab and
 * newline. Other unsupported bytes have control zero.
 */
static inline u8 *lookup_glyph(u8 *text, u8 *control) {
    Descriptor15TaskScene *scene;
    u8 codepoint;

    *control = 0;
    codepoint = *text;
    scene = D_801B94B8;
    /* The record order is uppercase, lowercase, then a single period at index 52. */
    if (codepoint >= 'A' && codepoint <= 'Z') {
        return scene->records + (codepoint - 'A') * 112;
    } else if (codepoint >= 'a' && codepoint <= 'z') {
        return scene->records + (codepoint - 'a' + 26) * 112;
    } else if (codepoint == '.') {
        return scene->records + 52 * 112;
    } else {
        if (codepoint == ' ') {
            *control = 1;
        } else if (codepoint == '\t') {
            /* KMC uses the loop weight to choose the tab and newline registers. */
            do {
                *control = 2;
            } while (0);
        } else if (codepoint == '\n') {
            *control = 3;
        }
        return 0;
    }
}

/* Read signed spacing and lower the letters q, g and p by one pixel. */
static inline void read_metric(s16 *advance, s16 *bearing, s16 *y_offset, u8 code) {
    s16 slot;

    *y_offset = 0;
    if (code >= 'A' && code <= 'Z') {
        slot = code - 'A';
    } else if (code >= 'a' && code <= 'z') {
        slot = code - 'a' + 26;
        if (code == 'q' || code == 'g' || code == 'p') {
            *y_offset = 1;
        }
    } else if (code == '.') {
        slot = 52;
    } else {
        return;
    }

    {
        const u8 *widths = (const u8 *)&D_801BA568;
        const u8 *offsets = widths + 1;
        s32 displacement = slot * 2;

        *advance = (s8)widths[displacement];
        *bearing = (s8)offsets[displacement];
    }
}

/* Convert a clipped top edge to a texture offset in units of 1/32 pixel. */
/* The two halfword arguments preserve the operand order in the branch delay slot. */
static inline u32 glyph_texture_offset(s16 base, s16 offset) {
    return (u32)-NONPOS((s16)((s16)(base + offset) * 4) * 8) & 0xFFFF;
}

/*
 * Draw a zero terminated kind 2 string at the supplied origin. Controls move the pen
 * horizontally and unsupported bytes consume no width.
 */
void cutscene_caption_draw_record_text(u8 *initial, s32 initial_x, s32 initial_y) {
    u8 *text = initial;
    u32 x;
    u32 y;
    u32 coordinate;
    s16 clip_y;
    u8 control;
    s16 advance;
    s16 bearing;
    s16 y_offset;

    advance = 0;
    bearing = 0;
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80190CA0);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    {
        CombatDrawCommand *p = g_display_list_cursor;
        g_display_list_cursor = p + 1;
        p[0].first = 0xE7000000;
        p[0].second = 0;
        p[1].first = 0xE200001C;
        p[1].second = 0x00504240;
        /* Publish both advances in order before the final setup words. */
        gTitleCardDisplayListCursor = p + 2;
        gTitleCardDisplayListCursor = p + 3;
        p[2].first = 0xE3001001;
        p[2].second = 0x8000;
    }

    /* Reuse this temporary for the next X so KMC keeps the incoming Y for clipping. */
    coordinate = initial_y;
    y = coordinate;
    x = initial_x;
    if (*text != 0) {
        clip_y = (s16)coordinate;
        do {
            u8 *glyph;
            u32 left;

            glyph = lookup_glyph(text, &control);
            read_metric(&advance, &bearing, &y_offset, *text++);
            /*
             * Space advances 13. Tab and newline set absolute X positions and leave Y
             * alone.
             */
            if (control == 1) {
                x += 13;
            } else if (control == 2) {
                x = 180;
            } else if (control == 3) {
                x = 60;
            } else if (glyph) {
                s32 x_bearing = (u16)bearing;

                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xFD500000, (u32)glyph);
                COMBAT_DRAW_PAIR(0xF5500000, 0x07010040);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                left = x + x_bearing;
                COMBAT_DRAW_PAIR(0xF3000000, 0x07037800);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5400200, 0x00010040);
                COMBAT_DRAW_PAIR(0xF2000000, 0x0003C034);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                {
                    /*
                     * The drawn rectangle spans 11 by 14 pixels within the 16 by 14
                     * record.
                     */
                    u32 right = QUARTER_COORD((left + 11) * 4) << 12;
                    u32 bottom = QUARTER_COORD(((y + (u16)y_offset) + 14) * 4);
                    u32 left_field = QUARTER_COORD(left * 4) << 12;
                    u32 top = QUARTER_COORD((y + (u16)y_offset) * 4);
                    COMBAT_DRAW_PAIR((0xE4000000 | right) | bottom, left_field | top);
                }
                /*
                 * Offset the texture origin when the left or top edge lies off screen.
                 */
                COMBAT_DRAW_PAIR(
                    0xE1000000,
                    (((s16)(left * 4) < 0) ? ((u32)(-NONPOS((s16)(left * 4) * 8)) << 16) : 0U) |
                        ((clip_y + y_offset) * 4 < 0 ? glyph_texture_offset((s16)y, y_offset) : 0U));
                COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                coordinate = x + (u16)advance;
                x = coordinate;
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            }
        } while (*text);
    }
}

/* === Atlas text and image captions === */

/* Draw one 16 pixel square from a 16 column atlas after its 32 byte palette. */
void cutscene_caption_draw_atlas_glyph(s32 character, s32 x, s32 y)
{
    Descriptor15TaskScene *state = D_801B94B8;
    s32 index = character - 'A';
    s32 column = (index % 16) * 16;
    s32 row = (index / 16) * 16;
    {
        u8 *pixels;
        CombatDrawCommand *command = g_display_list_cursor;
        command->first = 0xFD08007F;
        pixels = state->fieldD0;
        g_display_list_cursor = command + 1;
        command->second = (u32)pixels + 32;
    }
    COMBAT_DRAW_PAIR(0xF5080200, 0x07080200);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF4000000 | COMBAT_DRAW_FIELD(column * 2, 12, 12) | COMBAT_DRAW_FIELD(row * 4, 0, 12),
                     0x07000000 | COMBAT_DRAW_FIELD((column + 16) * 2, 12, 12) | COMBAT_DRAW_FIELD((row + 16) * 4, 0, 12));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5000200, 0x00080200);
    COMBAT_DRAW_PAIR(0xF2000000 | COMBAT_DRAW_FIELD(column * 4, 12, 12) | COMBAT_DRAW_FIELD(row * 4, 0, 12),
                     COMBAT_DRAW_FIELD((column + 16) * 4, 12, 12) | COMBAT_DRAW_FIELD((row + 16) * 4, 0, 12));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    DRAW_STRIP(x * 4, y * 4, (x + 16) * 4, (y + 16) * 4, column, row);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Draw kind 1 text. Each cell advances 16 pixels less its two signed insets. */
void cutscene_caption_draw_atlas_text(u8 *initial_text, s32 x, s32 y)
{
    u8 *text = initial_text;
    Descriptor15TaskScene *scene = D_801B94B8;
    u32 character;
    COMBAT_DRAW_PAIR(0xFD100000, (u32)scene->fieldD0);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    while (*text != 0) {
        character = *text++;
        /*
         * Codes 0x41 through 0x7B index directly. Four other codes map to cells 0x7B
         * through 0x7E. Unsupported bytes leave an eight pixel gap.
         */
        if ((u32)(character - 'A') >= 0x3B) {
            if (character == '3') character = 0x7C;
            else if (character == '&') character = 0x7D;
            else if (character == '.') character = 0x7B;
            else if (character == ',') character = 0x7E;
            else {
                x += 8;
                continue;
            }
        }
        x -= D_801B942C[character - 'A'][0];
        cutscene_caption_draw_atlas_glyph(character, x, y);
        x += 16 - D_801B942C[character - 'A'][1];
    }
}

/* Draw the slot for kind 3 through 6 at x, y without checking the index. */
void cutscene_caption_draw_image(s32 kind, s32 x, s32 y)
{
    struct Descriptor15TaskSlot *slot;
    SizeCE *image;

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFC129A25, 0xFF37FFFF);
    slot = &D_801B94B8->slots[kind - 3];
    image = slot->data;
    /* The palette follows the eight byte header and the size 0 pixel data. */
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)image + (campaign_image_pixel_bytes(0, image->w, image->h) + 8)));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    campaign_draw_image_region(image, 0, 0, image->w, image->h, x, y);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Visit visible slots in order, using the low alpha byte for each entry. Kind zero
 * draws nothing. Cue markers must be handled before this pass.
 */
void cutscene_caption_draw_active_entries(Descriptor15Task *task)
{
    Descriptor15Sequence *sequence = (Descriptor15Sequence *)((u8 *)task + 0x18);
    s16 index;
    if (task != 0) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B94C0);
        for (index = 0; index < 20; index++) {
            Descriptor15Caption *entry = &sequence->captions[index];
            if (entry->flags & 1) {
                COMBAT_DRAW_PAIR(0xFB000000, 0xFFFFFF00 | (u8)entry->alpha);
                if (entry->kind == 1) {
                    cutscene_caption_draw_atlas_text(entry->text, entry->x, entry->y);
                } else if (entry->kind == 2) {
                    cutscene_caption_draw_record_text(entry->text, entry->x, entry->y);
                } else if (entry->kind != 0) {
                    cutscene_caption_draw_image(entry->kind, entry->x, entry->y);
                }
            }
        }
    }
}

/* === Slide playback === */

/* Return a finished callback slot to the head of the pool. */
static inline void release_task_slot(Descriptor15Task *task)
{
    task->callback = 0;
    task->waiting = 0;
    task->next = D_801BA5D8;
    D_801BA5D8 = task - D_801BA6E4;
}

/*
 * Run the secondary callback for the supplied state and return zero. The first level
 * controls a single slide, the second blends adjacent slides. Clearing scene->secondary
 * on release signals completion.
 */
s32 cutscene_slide_fade_task(u16 state, Descriptor15Task *task)
{
    s32 event;
    Descriptor15TaskScene *scene;
    Descriptor15Interpolation *fade_control;
    Descriptor15Fade *fade = (Descriptor15Fade *)((u8 *)task + 0x18);

    event = state;
    scene = D_801B94B8;
    fade_control = &scene->interpolation;
    if (event == 0x100) {
        goto start_fade;
    }
    if (event < 0x101) {
        if (event == 0x10) {
            goto start_task;
        }
        if (event == 0x11) {
            goto release_task;
        }
    } else {
        if (event == 0x102) {
            goto finish_fade;
        }
        if (event < 0x102) {
            goto advance_fade;
        }
    }
    return 0;

release_task:
    release_task_slot(task);
    scene->secondary = 0;
    goto done;

start_task:
    fade->index = 0;
    fade->delay = 34;
    fade->first = 0;
    fade->second = 0;
    task->state = 0x100;
    goto done;

start_fade:
    /*
     * The 34th visit starts the rise. Integer division gives one unit per step to 155.
     */
    if (--fade->delay <= 0) {
        fade->delay = 0;
        fade_control->value = &fade->first;
        fade_control->target = 155;
        fade_control->frames = 120;
        if (cutscene_caption_step_fade()) {
            u32 delay = D_801B94A8[fade->index];
            task->state = 0x101;
            fade->delay = delay;
        }
    }
    return 0;

advance_fade:
    /*
     * The dwell timer runs during blending. Each new index resets the blend and takes
     * its first step in this same call.
     */
    if (--fade->delay <= 0) {
        fade->second = 0;
        /*
         * Only indices 0 through 6 are read. Hold the last image at full blend for the
         * exit fade.
         */
        if (++fade->index == 7) {
            fade->index = 6;
            fade->first = 155;
            fade->second = 255;
            task->state = 0x102;
            goto done;
        }
        fade->delay = D_801B94A8[fade->index];
    }
    fade_control->value = &fade->first;
    fade_control->target = 155;
    fade_control->frames = 120;
    cutscene_caption_step_fade();
    /*
     * A step of 2 needs 128 updates to reach 255. Shorter delays can cut a blend short.
     */
    fade_control->value = &fade->second;
    fade_control->target = 255;
    fade_control->frames = 120;
    cutscene_caption_step_fade();
    goto done;

finish_fade:
    /* Fade 155 to zero in steps of 2, then release on the next callback. */
    fade_control->value = &fade->first;
    fade_control->target = 0;
    fade_control->frames = 120;
    if (cutscene_caption_step_fade()) {
        task->state = 0x11;
    }

done:
    return 0;
}

/* === Caption placement and timing === */

/*
 * Copy the current cue into a transparent slot at the given position without consuming
 * it.
 */
static inline void set_caption(Descriptor15Caption *caption, Descriptor15Sequence *sequence, s32 x, s32 y)
{
    u8 *text = D_801B8D00[sequence->index].text;
    caption->x = x;
    caption->y = y;
    caption->alpha = 0;
    caption->text = text;
    caption->kind = D_801B8D00[sequence->index].kind;
}

/* Activate a specified slot, place the cue and advance the cursor by one row. */
static inline void start_caption(Descriptor15Sequence *sequence, s32 slot, s32 x, s32 y)
{
    Descriptor15Caption *caption = &sequence->captions[slot];
    caption->flags |= 1;
    set_caption(caption, sequence, x, y);
    sequence->index++;
}

/* Move a visible slot up one pixel and adjust opacity from its new Y coordinate. */
static inline void scroll_caption(Descriptor15Sequence *sequence, s32 index)
{
    Descriptor15Caption *caption = &sequence->captions[index];
    if (caption->flags & 1) {
        s32 alpha = caption->alpha;
        /*
         * Below 40, lose 7. From 40 through 219, gain 5. At 220 or above, keep the old
         * alpha.
         */
        if (--caption->y < 40) {
            alpha -= 7;
            if (alpha < 0) {
                alpha = 0;
            }
        } else if (caption->y < 220) {
            alpha += 5;
            if (alpha > 255) {
                alpha = 255;
            }
        }
        caption->alpha = alpha;
        /* Reclaim the slot only after its origin has passed Y = -16. */
        if (caption->y < -16) {
            caption->flags ^= caption->flags;
        }
    }
}

/* Step caption alpha and report completion. A full fade takes 37 calls. */
static inline s16 fade_caption(Descriptor15Interpolation *control, Descriptor15Caption *caption, s16 target)
{
    control->target = target;
    control->frames = 34;
    control->value = &caption->alpha;
    return cutscene_caption_step_fade();
}

/* Suspend the callback for delay scans. The separate cue countdown stays intact. */
static inline void pause_sequence(Descriptor15Task *task, s16 delay, u16 next)
{
    task->delay = delay;
    task->resume_state = next;
    task->state = 0;
}

/*
 * Run the primary callback and return zero. A text pointer selects ordinary content in
 * state 0x103. A null pointer with kind 7 introduces a pair, and kind 0 starts the
 * closing sequence. Other null kinds leave the cursor in place.
 */
s32 cutscene_caption_sequence_task(u16 state, Descriptor15Task *task)
{
    Descriptor15TaskScene *scene = D_801B94B8;
    Descriptor15Interpolation *control = &scene->interpolation;
    Descriptor15Sequence *sequence = (Descriptor15Sequence *)((u8 *)task + 0x18);
    Descriptor15Caption *caption;
    Descriptor15Task *secondary;
    s16 index;
    u8 kind;

    switch (state) {
    case 0x11:
        resource_free(sequence->captions);
        release_task_slot(task);
        D_801B94B8->task = 0;
        break;
    case 0x10:
        sequence->captions = resource_alloc(20 * sizeof(Descriptor15Caption));
        sequence->index = 0;
        /*
         * D_801BA560 tracks the next slide to render independently of the displayed
         * index.
         */
        D_801BA560 = 4;
        for (index = 0; index < 20; index++) {
            caption = &sequence->captions[index];
            caption->flags ^= caption->flags;
        }
        task->state = 0x100;
        break;
    case 0x100:
        /*
         * Both starts advance the cursor. The second read leaves cue 2's delay intact
         * through the opening pauses.
         */
        start_caption(sequence, 18, 90, 100);
        sequence->delay = D_801B8D00[sequence->index].delay;
        start_caption(sequence, 19, 87, 125);
        sequence->delay = D_801B8D00[sequence->index].delay;
        pause_sequence(task, 60, 0x101);
        break;
    case 0x101:
        if (fade_caption(control, &sequence->captions[18], 255)) {
            /* Build the first four images once slot 18 reaches full opacity. */
            cutscene_slide_render_to_buffer(0);
            cutscene_slide_render_to_buffer(1);
            cutscene_slide_render_to_buffer(2);
            cutscene_slide_render_to_buffer(3);
            pause_sequence(task, 10, 0x102);
        }
        break;
    case 0x102:
        if (fade_caption(control, &sequence->captions[19], 255)) {
            /* Slide timing begins while the caption task pauses for another 80 scans. */
            secondary = start_task(cutscene_slide_fade_task);
            D_801B94B8->secondary = secondary;
            pause_sequence(task, 80, 0x103);
        }
        break;
    case 0x103:
        if (--sequence->delay <= 0) {
            sequence->delay = 0;
            if (D_801B8D00[sequence->index].text != 0) {
                /*
                 * Choose the first unused slot. If all 20 are occupied, overwrite slot
                 * zero.
                 */
                for (index = 0; index < 20; index++) {
                    caption = &sequence->captions[index];
                    if (caption->flags == 0) {
                        break;
                    }
                    if (index == 19) {
                        caption = sequence->captions;
                    }
                }
                kind = D_801B8D00[sequence->index].kind;
                /*
                 * Only kinds 1, 2 and 5 set fresh fields here. Other kinds still
                 * consume the row and set the visibility bit.
                 */
                if (kind == 1) {
                    set_caption(caption, sequence, 75, 240);
                } else if (kind == 2) {
                    set_caption(caption, sequence, 95, 240);
                } else if (kind == 5) {
                    set_caption(caption, sequence, 63, 240);
                }
                caption->flags |= 1;
                sequence->index++;
                sequence->delay = D_801B8D00[sequence->index].delay;
            } else if (D_801B8D00[sequence->index].kind == 7) {
                /*
                 * Skip the marker. The first row's delay applies to both rows, which
                 * must be kinds 1 or 2 for placement here.
                 */
                sequence->index++;
                sequence->delay = D_801B8D00[sequence->index].delay;
                for (index = 18; index < 20; index++) {
                    caption = &sequence->captions[index];
                    kind = D_801B8D00[sequence->index].kind;
                    if (kind == 1) {
                        set_caption(caption, sequence, 75, 120);
                    } else if (kind == 2) {
                        set_caption(caption, sequence, 95, 140);
                    }
                    caption->flags |= 1;
                    sequence->index++;
                }
                task->state = 0x104;
            } else if (D_801B8D00[sequence->index].kind == 0) {
                /*
                 * Consume the kind 0 marker and allow 68 updates before testing the
                 * next block.
                 */
                sequence->index++;
                sequence->delay = 68;
                task->state = 0x105;
            }
        }
        /* This scroll includes new entries and both members of a newly placed pair. */
        for (index = 0; index < 20; index++) {
            scroll_caption(sequence, index);
        }
        break;
    case 0x104:
        /* Hold slots 18 and 19 in place while the earlier slots continue to scroll. */
        if (--sequence->delay <= 0) {
            sequence->delay = 0;
            fade_caption(control, &sequence->captions[18], 255);
            /*
             * Only slot 19 gates the render. Resume cue processing with the delay still
             * zero.
             */
            if (fade_caption(control, &sequence->captions[19], 255)) {
                cutscene_slide_render_to_buffer(D_801BA560++);
                task->state = 0x103;
            }
        }
        for (index = 0; index < 18; index++) {
            scroll_caption(sequence, index);
        }
        break;
    case 0x105:
        if (--sequence->delay <= 0) {
            sequence->delay = 0;
            if (D_801B8D00[sequence->index].text != 0) {
                /*
                 * Only the first pointer is checked. Supply five consecutive rows, then
                 * a null marker to avoid replacing all five on the next visit.
                 */
                start_caption(sequence, 10, 70, 240);
                start_caption(sequence, 11, 119, 280);
                caption = &sequence->captions[12];
                caption->flags |= 1;
                caption->text = D_801B8D00[sequence->index].text;
                caption->x = 117;
                caption->y = 430;
                caption->alpha = 0;
                caption->kind = D_801B8D00[sequence->index].kind;
                sequence->index++;
                start_caption(sequence, 13, 99, 450);
                start_caption(sequence, 14, 109, 470);
                sequence->delay = 0;
            } else if (sequence->captions[12].y < 90) {
                /*
                 * This test uses Y before scrolling. The transition makes one last
                 * move, then state 0x106 holds the positions until the 102 count delay
                 * expires.
                 */
                sequence->delay = 102;
                task->state = 0x106;
            }
        }
        for (index = 0; index < 20; index++) {
            scroll_caption(sequence, index);
        }
        break;
    case 0x106:
        if (--sequence->delay <= 0) {
            sequence->delay = 0;
            /*
             * Positions now stay fixed. Any one of the last three completed fades
             * selects release.
             */
            for (index = 12; index < 15; index++) {
                caption = sequence->captions;
                caption += index;
                if (fade_caption(control, caption, 0)) {
                    task->state = 0x11;
                }
            }
        }
        break;
    }
    return 0;
}

/* === Scene lifetime and frame dispatch === */

/* Build the three slot free list, leaving its head at the incoming index. */
static inline void initialize_tasks(void)
{
    Descriptor15Task *task;
    s32 index;

    D_801BA5DA = 3;
    D_801B94BC = resource_alloc(3 * sizeof(Descriptor15Task));
    D_801BA6E4 = D_801B94BC;
    for (index = 0; index < D_801BA5DA; index++) {
        D_801BA6E4[index].callback = 0;
    }
    task = D_801BA6E4;
    for (index = 1; index < D_801BA5DA; index++) {
        task->next = index;
        task++;
    }
    task->next = 0xFFFF;
}

/* Prepare the scene, slide storage, atlas, record font and four caption images. */
void cutscene_caption_scene_init(void)
{
    s16 index;
    u8 **records;
    u8 *cursor;
    Descriptor15TaskScene *scene;

    cutscene_slide_prepare_arena();
    initialize_tasks();
    func_00003564(0, 1, 1, 0x200, 1, 0x800, 0x2000);
    D_801B94B8 = resource_alloc(sizeof(*D_801B94B8));
    bzero(D_801B94B8, sizeof(*D_801B94B8));
    cutscene_slide_alloc_buffers();
    func_0004ef60();
    {
        Descriptor15TaskScene *owner = D_801B94B8;
        void *texture = resource_load_decompressed(0x1DD375A);
        cursor = D_801B93F0;
        owner->fieldD0 = texture;
    }
    scene = D_801B94B8;
    /*
     * D_801B93F0 drives the loop to a zero byte. The allocation has room for 53 decoded
     * glyphs, each 14 rows of eight bytes.
     */
    scene->records = resource_alloc(53 * 0x70);
    records = &scene->records;
    for (index = 0; *cursor != 0; index++) {
        u8 *source = func_000507e8((s16)func_00050620(&cursor));
        if (source != 0) {
            /*
             * This project's memcpy takes the source first. Missing glyphs get blank
             * records.
             */
            memcpy(source, *records + index * 0x70, 0x70);
        } else {
            bzero(*records + index * 0x70, 0x70);
        }
    }
    func_001E0B60();
    func_801AAAC0();
}

/*
 * Release scene resources and restore the arena. The primary callback frees its own
 * caption array in state 0x11.
 */
void cutscene_caption_scene_cleanup(void)
{
    Descriptor15TaskScene *scene;
    s16 index;

    cutscene_slide_free_buffers();
    scene = D_801B94B8;
    if (scene->fieldD0 != 0) {
        resource_free(scene->fieldD0);
        scene->fieldD0 = 0;
    }
    scene = D_801B94B8;
    if (scene->records != 0) {
        resource_free(scene->records);
        scene->records = 0;
    }
    for (index = 0; index < 4; index++) {
        void **slot = &D_801B94B8->slots[index].data;
        if (*slot != 0) {
            resource_free(*slot);
            *slot = 0;
        }
    }
    func_0004f1bc();
    if (D_801B94BC != 0) {
        resource_free(D_801B94BC);
        D_801B94BC = 0;
    }
    resource_free(D_801B94B8);
    D_801B94B8 = 0;
    cutscene_slide_restore_arena();
}

/*
 * Request music ID 16 and start the primary task in state 2. Wait for both task
 * pointers to clear, pass through state 5 and return -1 in state 1. Other visits scan
 * the pool and return zero.
 */
s16 cutscene_caption_scene_update(void)
{
    Descriptor15Task *task;
    s32 index;

    switch (D_801B94B8->state) {
    case 1:
        return -1;
    case 0:
        D_801B94B8->task = 0;
        D_801B94B8->secondary = 0;
        D_801B94B8->state = 2;
        break;
    case 2:
        func_0003fb94(&g_bgm_sound_channel, 16);
        D_801B94B8->task = start_task(cutscene_caption_sequence_task);
        D_801B94B8->state = 4;
        break;
    case 4:
        if (D_801B94B8->task == 0 && D_801B94B8->secondary == 0) {
            D_801B94B8->state = 5;
        }
        break;
    case 5:
        D_801B94B8->state = 1;
        break;
    }
    /*
     * A new task in a later slot can run after its initial 0x10 call in this same
     * update.
     */
    task = D_801BA6E4;
    for (index = 0; index < D_801BA5DA; index++) {
        if (task->callback != 0) {
            if (task->state >= 0x10) {
                task->callback(task->state, task);
            } else if (task->state == 0 && task->delay != -1) {
                if (--task->delay <= 0) {
                    task->state = task->resume_state;
                }
            }
        }
        task++;
    }
    return 0;
}

/* Draw the current slide or blend, update the frame counts and overlay captions. */
void func_001E32E0(Descriptor15Frame *frame)
{
    Descriptor15Task *secondary;
    D_801969B0 = frame->matrices + gCardMatrixCount;
    D_80197178 = frame->vertices + D_800E79E0;
    COMBAT_DRAW_PAIR(0xDC080008, (u32)D_801B9508);
    secondary = D_801B94B8->secondary;
    if (secondary != 0) {
        /*
         * Halfwords 0, 4 and 5 of Descriptor15Fade hold the index, single alpha and
         * blend.
         */
        s16 *fade = (s16 *)((u8 *)secondary + 0x18);
        if (fade[0] == 0) {
            cutscene_slide_draw(0, fade[4]);
        } else if (fade[5] < 255) {
            /*
             * Blending fixes alpha at 200. A single slide uses the first level, which
             * peaks at 155.
             */
            cutscene_slide_draw_blend(fade[0] - 1, fade[0], 200, fade[5]);
        } else {
            cutscene_slide_draw(fade[0], fade[4]);
        }
    }
    gCardMatrixCount += D_801969B0 - (frame->matrices + gCardMatrixCount);
    D_800E79E0 += D_80197178 - (frame->vertices + D_800E79E0);
    cutscene_caption_draw_active_entries(D_801B94B8->task);
}
