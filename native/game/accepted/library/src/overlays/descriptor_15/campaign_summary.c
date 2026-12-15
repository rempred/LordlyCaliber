/*
 * Campaign summary for descriptor 15. The opening caption fades away before the title,
 * four labels and two campaign values appear. The finished display waits for held input
 * before fading out.
 *
 * D_801B989C points to DisplayState. Slot indices match archive records. Slots 0
 * through 3 hold labels, 4 holds Chaos Frame, 5 holds elapsed days and 6 holds the
 * title. Each draw reads the number captured on entry to the reveal.
 *
 * For display changes, edit the anchors, delays and samples in func_001EB608. For a
 * different starting date, check both initializers in calendar_and_play_time.c
 * alongside elapsed_days. That search uses the live campaign date as its cursor.
 */

#include "common/types.h"
#include "game/boot_archive_record.h"
#include "game/boot_memory_copy.h"
#include "game/boot_mode_message_fields.h"
#include "game/combat_draw_commands.h"
#include "game/descriptor_15_frame.h"
#include "game/descriptor_15_image_slots.h"
#include "game/descriptor_15_palette.h"
#include "game/loader_2447a0_texture.h"

/* === Display data and phase control === */

typedef struct { s16 x, y, opacity, delay; u8 flags; } Label;

typedef struct { s16 x, y, opacity, delay; s32 number; u8 flags; } Number;

typedef struct { u16 year; u8 month, day; } Date420;

typedef struct { s16 *value, target, frames; } Fade;

typedef struct { u8 *text; s16 x, y, alpha; u8 shown, flags; } Caption;

/* Each archive slot has an image, a palette and 0x20 bytes of display state. */
typedef struct {
    SizeCE *image;
    u16 *palette;
    union {
        Label label;
        Number number;
        PalettePosition label_draw;
        NumberPosition number_draw;
        u8 reserved[0x20];
    } position;
} DisplaySlot;

/*
 * The draw views read the low opacity byte at position offset 5. Visibility is bit 0 at
 * offset 8 for labels and offset 0x0C for numbers.
 */
typedef struct {
    Fade fade;
    SizeCE *font;
    u8 reserved_0C[0xC];
    DisplaySlot slots[7];
    Caption caption;
    u8 reserved_13C[0x14];
} DisplayState;

#define DISPLAY ((DisplayState *)D_801B989C)
#define DISPLAY_SLOTS { \
    &DISPLAY->slots[0], &DISPLAY->slots[1], &DISPLAY->slots[2], &DISPLAY->slots[3], \
    &DISPLAY->slots[4], &DISPLAY->slots[5], &DISPLAY->slots[6], 0 \
}

static const struct {
    u32 pad;
    ResourceArchiveTemplate archive;
} D_801BA4DC = { 0, {{ 0 }} };

extern s8 D_801B9820[][2];

/*
 * Mask 0x01 enables the caption and 0x02 enables the statistics. The display waits for
 * input with 0x04 set. Accepting input clears 0x04 and sets 0x08.
 */
static u16 D_801BA6C0;
/*
 * Points to the phase being stepped, D_801B98A8 for the caption or D_801B98A0 for the
 * statistics.
 */
static s16 *D_801BA6C4;

extern s16 D_801B98A0;
extern s32 D_801B98A4;
extern u8 g_chaos_frame;
extern Date420 g_calendar_date;
extern s16 D_801B98A8;
extern s32 D_801B98AC;
extern u8 D_801B98B0[];
extern u16 D_800E79B0;
extern CombatDrawCommand D_801B98B8[];
extern s16 D_801B9900;
extern s16 D_801B9902;
extern s16 D_801B9904;
extern s16 D_801B9906;
extern s16 D_801B9908;
extern u16 D_801B990C[];
extern s16 D_801B990A;
extern CombatDrawCommand D_801B9920[];
extern u8 D_801B9968[];

u32 resource_read_header_size(u32 handle);
void *resource_dma_read(void *destination, u32 handle);
void *resource_alloc(u32 size);
void *resource_free(void *allocation);
u32 campaign_image_pixel_bytes(s32 size, u32 width, s32 height);
s32 calendar_increment_day(Date420 *date);
void *resource_load_decompressed(u32 handle);
void bzero(void *destination, s32 bytes);
void cutscene_slide_prepare_arena(void);
void cutscene_slide_free_buffers(void);
void cutscene_slide_restore_arena(void);

/* === Summary artwork and caption font === */

/* Seed each archive input and request from the same template. */
static inline void init_archive(ResourceArchiveTemplate *destination) {
    *destination = D_801BA4DC.archive;
}

/*
 * Load records 0 through 6 from archive 0x374CBA. Each image gets a private palette so
 * the labels and digits can cycle colors independently.
 */
static void func_001EAE50(void) {
    DisplaySlot *slots[] = DISPLAY_SLOTS;
    s16 index;
    for (index = 0; slots[index] != 0; index++) {
        DisplaySlot *slot = slots[index];
        ResourceArchiveTemplate arc;
        ResourceArchiveTemplate req;
        s32 size;
        u8 *raw;
        SizeCE *image;
        init_archive(&arc);
        init_archive(&req);
        req.request.record_index = index;
        size = resource_read_header_size(0x374CBA);
        raw = resource_alloc(size);
        resource_dma_read(raw, 0x374CBA);
        arc.input.size = size;
        arc.input.buffer = raw;
        boot_resource_archive_load_many(&arc.input, &req.request, 1);
        resource_free(raw);
        slot->image = (SizeCE *)req.request.buffer;
        slot->palette = resource_alloc(0x20);
        image = slot->image;
        /* Copy 16 halfwords after the eight byte header and padded size 0 pixels. */
        memcpy_aligned(slot->palette, (u8 *)image + (campaign_image_pixel_bytes(0, image->w, image->h) + sizeof(*image)), 0x20);
    }
}

/* Draw one 16 by 16 atlas cell relative to the code for A. */
void campaign_summary_draw_glyph(s32 character, s32 x, s32 y)
{
    DisplayState *state = DISPLAY;
    s32 index = character - 'A';
    s32 column = (index % 16) * 16;
    s32 row = (index / 16) * 16;
    {
        u8 *pixels;
        CombatDrawCommand *command = g_display_list_cursor;
        command->first = 0xFD08007F;
        pixels = (u8 *)state->font;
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
}

/* Draw the zero terminated caption from x, y using the signed insets in D_801B9820. */
static void func_001EB308(u8 *string, s32 x, s32 y)
{
    DisplayState *state = DISPLAY;
    u8 *text;
    s32 character, index;
    text = string;
    {
        u8 *pixels;
        CombatDrawCommand *command = g_display_list_cursor;
        command->first = 0xFD100000;
        pixels = (u8 *)state->font;
        g_display_list_cursor = command + 1;
        command->second = (u32)pixels;
    }
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);

    while (*text) {
        character = *text;
        text++;
        /*
         * Codes 0x41 through 0x7B are direct. Map 3 and & to 0x7C and 0x7D. Skip eight
         * pixels for other unsupported bytes.
         */
        if (character < 'A' || character > '{') {
            if (character == '3') character = '|';
            else if (character == '&') character = '}';
            else {
                x += 8;
                continue;
            }
        }
        index = character - 'A';
        x -= D_801B9820[index][0];
        campaign_summary_draw_glyph(character, x, y);
        x += 16 - D_801B9820[index][1];
    }
}

/* === Fade arithmetic and campaign values === */

/*
 * Step the selected opacity and return 1 when it reaches the target, or 0 otherwise.
 * The frames field divides the distance from an endpoint, so it must be nonzero.
 */
static s32 func_001EB4D8(void)
{
    s16 *current = DISPLAY->fade.value;
    s16 target = DISPLAY->fade.target;
    s16 step = DISPLAY->fade.frames;
    s16 delta;
    s16 distance = target - *current;
    if (distance == 0) {
        return 1;
    }
    /*
     * For a full fade, divisor 60 gives a step of 4 and takes 64 calls. Divisor 90
     * gives a step of 2 and takes 128 calls.
     */
    if (distance > 0) {
        delta = target / step;
    } else {
        delta = -((0xFF - target) / step);
    }
    *current += delta;
    /* A step rounded to zero stalls below target and clamps immediately from above. */
    if (delta < 0) {
        if (*current <= target) {
            *current = target;
            return 1;
        }
    } else if (*current >= target) {
        *current = target;
        return 1;
    }
    return 0;
}

/*
 * Return the index of the first forward step that reaches the saved date. The first
 * step has index zero. The last possible match returns 9998.
 *
 * A match brings g_calendar_date back to the saved date. If all 9999 steps miss, the
 * function returns 9999 and leaves the live date at the last step. There is no separate
 * restore.
 */
static inline s32 elapsed_days(void)
{
    s32 year = g_calendar_date.year;
    s32 month = g_calendar_date.month;
    s32 day = g_calendar_date.day;
    s32 elapsed = 0;

    /* Start at year 251, month 4, day 1. The baseline itself is never tested. */
    g_calendar_date.year = 251;
    g_calendar_date.month = 4;
    g_calendar_date.day = 1;
    for (; elapsed < 9999; elapsed++) {
        /*
         * Use the game's month lengths and leap rule. A saved date of year 251, month
         * 4, day 2 already matches on this first increment.
         */
        calendar_increment_day(&g_calendar_date);
        if (year == g_calendar_date.year && month == g_calendar_date.month && day == g_calendar_date.day) break;
    }
    return elapsed;
}

/* === Statistics reveal and confirmation === */

/*
 * With flag 0x02 set, sample the campaign values once, reveal seven slots, wait for
 * confirmation and fade them together. Return 1 only in state 6.
 */
static s16 func_001EB608(void)
{
    Label *labels[] = {
        &DISPLAY->slots[0].position.label, &DISPLAY->slots[1].position.label,
        &DISPLAY->slots[2].position.label, &DISPLAY->slots[3].position.label, 0
    };
    Number *numbers[] = {&DISPLAY->slots[4].position.number, &DISPLAY->slots[5].position.number, 0};
    Label *title = &DISPLAY->slots[6].position.label;
    Fade *fade;
    s16 index;
    u8 complete;

    if (D_801BA6C0 & 2) {
        D_801BA6C4 = &D_801B98A0;
        switch (*D_801BA6C4) {
        case 0:
            for (index = 0; labels[index]; index++) {
                labels[index]->flags &= ~1;
            }
            for (index = 0; numbers[index]; index++) {
                numbers[index]->flags &= ~1;
            }
            title->flags &= ~1;
            /*
             * Delays start after the shared wait. Label 0 starts after 150 visits and
             * label 1 after 240.
             */
            labels[0]->x = 0x60;
            labels[0]->y = 0x25;
            labels[0]->opacity = 0;
            labels[0]->delay = 0x96;
            labels[0]->flags |= 1;
            /* Pair label 2 and the Chaos Frame digits at (208, 77) with delay 180. */
            labels[2]->x = 0xD0;
            labels[2]->y = 0x4D;
            labels[2]->opacity = 0;
            labels[2]->delay = 0xB4;
            labels[2]->flags |= 1;
            numbers[0]->x = 0xD0;
            numbers[0]->y = 0x4D;
            numbers[0]->opacity = 0;
            numbers[0]->delay = 0xB4;
            /*
             * Display the low seven bits without writing back. Raw 0x80 displays 0 and
             * 0xFF displays 127. The separate chaos_frame_adjust routine clamps its
             * updates to 0 through 100.
             */
            numbers[0]->number = g_chaos_frame & 0x7F;
            numbers[0]->flags |= 1;
            labels[1]->x = 0x96;
            labels[1]->y = 0x85;
            labels[1]->opacity = 0;
            labels[1]->delay = 0xF0;
            labels[1]->flags |= 1;
            /* Label 3 and the day count share (224, 173) and the longest delay, 270. */
            labels[3]->x = 0xE0;
            labels[3]->y = 0xAD;
            labels[3]->opacity = 0;
            labels[3]->delay = 0x10E;
            labels[3]->flags |= 1;
            numbers[1]->x = 0xE0;
            numbers[1]->y = 0xAD;
            numbers[1]->opacity = 0;
            numbers[1]->delay = 0x10E;
            /* Count calendar steps independently of the play time counter. */
            numbers[1]->number = elapsed_days();
            numbers[1]->flags |= 1;
            title->flags |= 1;
            title->opacity = 0;
            title->delay = 0;
            title->x = 16;
            title->y = 80;
            /* The test in state 2 is strictly below zero, so 90 takes 91 visits. */
            D_801B98A4 = 90;
            *D_801BA6C4 = 2;
            break;
        case 2:
            if (--D_801B98A4 < 0) *D_801BA6C4 = 3;
            break;
        case 3:
            /*
             * Recount finished slots on every visit. A delay reaching zero here allows
             * the first opacity step on the following visit.
             */
            complete = 0;
            index = 0;
            fade = &DISPLAY->fade;
            for (; labels[index]; index++) {
                if (labels[index]->delay > 0) {
                    labels[index]->delay--;
                } else {
                    fade->value = &labels[index]->opacity;
                    fade->target = 255;
                    fade->frames = 60;
                    complete += func_001EB4D8();
                }
            }
            for (index = 0; numbers[index]; index++) {
                if (numbers[index]->delay > 0) {
                    numbers[index]->delay--;
                } else {
                    fade->value = &numbers[index]->opacity;
                    fade->target = 255;
                    fade->frames = 60;
                    complete += func_001EB4D8();
                }
            }
            /*
             * The title starts immediately and uses the slower divisor 90 during the
             * reveal.
             */
            if (title->delay > 0) {
                title->delay--;
            } else {
                fade->value = &title->opacity;
                fade->target = 255;
                fade->frames = 90;
                complete += func_001EB4D8();
            }
            /*
             * The last pair needs 270 delay visits plus 64 fade steps. All seven must
             * report completion together before input can release the display.
             */
            if (complete == 7) {
                D_801B98A4 = 0;
                D_801BA6C0 |= 4;
                *D_801BA6C4 = 4;
            }
            break;
        case 4:
            /*
             * Flag 0x04 freezes this timer. Once released, zero drops to -1 on the
             * first test.
             */
            if (!(D_801BA6C0 & 4) && --D_801B98A4 < 0) *D_801BA6C4 = 5;
            break;
        case 5:
            /* All delays have expired. Even the title now uses divisor 60. */
            complete = 0;
            index = 0;
            fade = &DISPLAY->fade;
            for (; labels[index]; index++) {
                if (labels[index]->delay > 0) {
                    labels[index]->delay--;
                } else {
                    fade->value = &labels[index]->opacity;
                    fade->target = 0;
                    fade->frames = 60;
                    complete += func_001EB4D8();
                }
            }
            for (index = 0; numbers[index]; index++) {
                if (numbers[index]->delay > 0) {
                    numbers[index]->delay--;
                } else {
                    fade->value = &numbers[index]->opacity;
                    fade->target = 0;
                    fade->frames = 60;
                    complete += func_001EB4D8();
                }
            }
            if (title->delay > 0) {
                title->delay--;
            } else {
                fade->value = &title->opacity;
                fade->target = 0;
                fade->frames = 60;
                complete += func_001EB4D8();
            }
            if (complete == 7) {
                D_801B98A4 = 0;
                *D_801BA6C4 = 6;
            }
            break;
        case 6:
            D_801BA6C0 &= ~2;
            return 1;
        }
    }
    return 0;
}

/* === Opening caption and scene lifetime === */

/*
 * Run the caption while flag 0x01 is set. This routine always returns zero. State 6
 * hands control to the statistics by replacing 0x01 with 0x02.
 */
static s32 func_001EBD5C(void)
{
    if (D_801BA6C0 & 1) {
        D_801BA6C4 = &D_801B98A8;
        switch (*D_801BA6C4) {
        case 0: {
            Caption *caption;
            DISPLAY->caption.flags &= ~1;
            caption = &DISPLAY->caption;
            caption->shown = 1;
            caption->flags |= 1;
            caption->alpha = 0;
            caption->text = D_801B98B0;
            caption->x = 120;
            caption->y = 112;
            *D_801BA6C4 = 2;
            /* Wait 91 visits, fade in for 64, hold for 61 and fade out for 64. */
            D_801B98AC = 90;
            break;
        }
        case 2:
            if (--D_801B98AC < 0) *D_801BA6C4 = 3;
            break;
        case 3: {
            DisplayState *state = DISPLAY;
            state->fade.value = &state->caption.alpha;
            state->fade.target = 255;
            state->fade.frames = 60;
            if ((s16)func_001EB4D8()) {
                D_801B98AC = 60;
                *D_801BA6C4 = 4;
            }
            break;
        }
        case 4:
            if (--D_801B98AC < 0) *D_801BA6C4 = 5;
            break;
        case 5: {
            DisplayState *state = DISPLAY;
            state->fade.value = &state->caption.alpha;
            state->fade.target = 0;
            state->fade.frames = 60;
            if ((s16)func_001EB4D8()) {
                *D_801BA6C4 = 6;
                D_801B98AC = 0;
            }
            break;
        }
        case 6:
            /*
             * The draw flag stays set. The caption has reached zero alpha at this
             * point.
             */
            D_801BA6C0 = (D_801BA6C0 & ~1) | 2;
            break;
        }
    }
    return 0;
}

/*
 * Allocate and clear DisplayState, load the font and slot artwork, then enable the
 * caption. The two external phase variables lie outside the cleared block.
 */
void campaign_summary_init(void) {
    DisplayState *state;
    cutscene_slide_prepare_arena();
    func_00003564(0, 1, 1, 0x200, 1, 0x800, 0x2000);
    D_801B989C = resource_alloc(sizeof(DisplayState));
    bzero(D_801B989C, sizeof(DisplayState));
    state = DISPLAY;
    state->font = resource_load_decompressed(0x1DD375A);
    func_001EAE50();
    D_801BA6C0 = (D_801BA6C0 ^ D_801BA6C0) | 1;
}

/* Release each loaded slot's image and palette together and clear both pointers. */
static inline void release_slots(void)
{
    s16 index;
    DisplaySlot *slots[] = DISPLAY_SLOTS;

    for (index = 0; slots[index]; index++) {
        DisplaySlot *slot = slots[index];
        if (slot->image) {
            resource_free(slot->image);
            resource_free(slot->palette);
            slot->image = 0;
            slot->palette = 0;
        }
    }
}

/*
 * Release slide buffers, font, slot assets and display storage before restoring the
 * arena.
 */
void campaign_summary_cleanup(void)
{
    DisplayState *state;

    cutscene_slide_free_buffers();
    state = DISPLAY;
    if (state->font) {
        resource_free(state->font);
        state->font = 0;
    }
    release_slots();
    resource_free(D_801B989C);
    D_801B989C = 0;
    cutscene_slide_restore_arena();
}

/*
 * Test held input first, then advance the caption and statistics in that order. Return
 * 1 when the statistics finish. A caption handoff can initialize the statistics in the
 * same call.
 */
s16 campaign_summary_update(void) {
    u16 flags = D_801BA6C0;
    /*
     * Holding 0x8000 through the reveal suffices. A press released before flag 0x04
     * appears is lost. The first eligible test comes one update after the flag is set.
     */
    if ((flags & 4) && (D_800E79B0 & 0x8000)) {
        D_801BA6C0 = (flags & 0xFFFB) | 8;
    }
    func_001EBD5C();
    return func_001EB608() != 0;
}

/* === Caption and label drawing === */

#define LOAD_SLOT_PALETTE(address) { \
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(address)); \
    COMBAT_DRAW_PAIR(0xE8000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

/* Draw the opening text when flag bit 0 is set, using the low byte of caption alpha. */
static void func_001EC184(void) {
    DisplayState *state = DISPLAY;
    SizeCE *image = state->font;
    if (!(state->caption.flags & 1)) {
        return;
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B98B8);
    LOAD_SLOT_PALETTE((u8 *)image + (campaign_image_pixel_bytes(0, image->w, image->h) + 8));
    COMBAT_DRAW_PAIR(0xFB000000, (u8)state->caption.alpha | 0xEFEFEF00);
    func_001EB308(state->caption.text, state->caption.x, state->caption.y);
}

/* Draw label 0 with its own palette and opacity. */
static void func_001EC2E8(void)
{
    DisplayState *state = DISPLAY;
    SizeCE *image = state->slots[0].image;
    u16 *palette = state->slots[0].palette;
    PalettePosition *position = &state->slots[0].position.label_draw;
    if (!(position->flags & 1)) return;
    /*
     * From zero, every fourth enabled draw moves color 15 to 9 and shifts 9 through 14
     * up one. Slots 1 through 5 each keep a separate counter.
     */
    if (D_801B9900++ >= 3) {
        D_801B9900 = 0;
        rotate_palette(palette, 9, 15);
    }
    LOAD_SLOT_PALETTE(palette);
    COMBAT_DRAW_PAIR(0xFB000000, 0xFFFFFF00 | position->alpha);
    campaign_draw_image_region(image, 0, 0, image->w, image->h, position->x, position->y);
}

/* Draw label 1 with the palette cycle tracked by D_801B9902. */
static void func_001EC480(void)
{
    DisplayState *state = DISPLAY;
    SizeCE *image = state->slots[1].image;
    u16 *palette = state->slots[1].palette;
    PalettePosition *position = &state->slots[1].position.label_draw;
    if (!(position->flags & 1)) return;
    if (D_801B9902++ >= 3) {
        D_801B9902 = 0;
        rotate_palette(palette, 9, 15);
    }
    LOAD_SLOT_PALETTE(palette);
    COMBAT_DRAW_PAIR(0xFB000000, 0xFFFFFF00 | position->alpha);
    campaign_draw_image_region(image, 0, 0, image->w, image->h, position->x, position->y);
}

/* Draw label 2 at the Chaos Frame anchor. */
static void func_001EC618(void)
{
    DisplayState *state = DISPLAY;
    SizeCE *image = state->slots[2].image;
    u16 *palette = state->slots[2].palette;
    PalettePosition *position = &state->slots[2].position.label_draw;
    if (!(position->flags & 1)) return;
    if (D_801B9904++ >= 3) {
        D_801B9904 = 0;
        rotate_palette(palette, 9, 15);
    }
    LOAD_SLOT_PALETTE(palette);
    COMBAT_DRAW_PAIR(0xFB000000, 0xFFFFFF00 | position->alpha);
    campaign_draw_image_region(image, 0, 0, image->w, image->h, position->x, position->y);
}

/* Draw label 3 at the elapsed day anchor. */
static void func_001EC7B0(void)
{
    DisplayState *state = DISPLAY;
    SizeCE *image = state->slots[3].image;
    u16 *palette = state->slots[3].palette;
    PalettePosition *position = &state->slots[3].position.label_draw;
    if (!(position->flags & 1)) return;
    if (D_801B9906++ >= 3) {
        D_801B9906 = 0;
        rotate_palette(palette, 9, 15);
    }
    LOAD_SLOT_PALETTE(palette);
    COMBAT_DRAW_PAIR(0xFB000000, 0xFFFFFF00 | position->alpha);
    campaign_draw_image_region(image, 0, 0, image->w, image->h, position->x, position->y);
}

/* === Decimal layout and frame composition === */

/*
 * Draw the captured Chaos Frame most significant digit first. The anchor is the right
 * edge of a row of 16 pixel cells.
 */
static void func_001EC948(void)
{
    DisplayState *state = DISPLAY;
    SizeCE *image = state->slots[4].image;
    u16 *palette = state->slots[4].palette;
    NumberPosition *position = &state->slots[4].position.number_draw;
    s16 digits;
    s16 place;
    s16 value;
    if (!(position->flags & 1)) return;
    if (D_801B9908++ >= 3) {
        D_801B9908 = 0;
        rotate_palette(palette, 9, 15);
    }
    LOAD_SLOT_PALETTE(palette);
    COMBAT_DRAW_PAIR(0xFB000000, 0xFFFFFF00 | position->alpha);
    /*
     * Count at least one digit so zero is visible. Both number routines narrow the
     * stored s32 to s16 for decimal extraction.
     */
    digits = 1;
    value = position->number;
    while (value >= 10) {
        value /= 10;
        digits++;
    }

    for (; digits > 0; digits--) {
        value = position->number;
        for (place = 1; place < digits; place++) value /= 10;
        value %= 10;
        /* Tiles 0 through 8 represent digits 1 through 9. Zero occupies tile 9. */
        if (value > 0) value--;
        else value = 9;
        campaign_draw_image_region(image, value * 16, 0, 16, 16, position->x - digits * 16, position->y);
    }
}

/*
 * Draw the captured day count. The first digit uses the full cell width estimate, then
 * D_801B990C controls the advance after each tile.
 */
static void func_001ECC28(void)
{
    DisplayState *state = DISPLAY;
    SizeCE *image = state->slots[5].image;
    u16 *palette = state->slots[5].palette;
    NumberPosition *position = &state->slots[5].position.number_draw;
    s16 digits;
    s16 place;
    s16 value;
    s16 offset;
    if (!(position->flags & 1)) return;
    if (D_801B990A++ >= 3) {
        D_801B990A = 0;
        rotate_palette(palette, 9, 15);
    }
    LOAD_SLOT_PALETTE(palette);
    COMBAT_DRAW_PAIR(0xFB000000, 0xFFFFFF00 | position->alpha);
    digits = 1;
    value = position->number;
    while (value >= 10) {
        value /= 10;
        digits++;
    }
    /*
     * At most four digits are needed, so the leftmost cell starts at most 64 pixels
     * before the anchor.
     */
    offset = digits * 16;
    for (; digits > 0; digits--) {
        value = position->number;
        for (place = 1; place < digits; place++) value /= 10;
        value %= 10;
        if (value > 0) value--;
        else value = 9;
        campaign_draw_image_region(image, value * 16, 0, 16, 16, position->x - offset, position->y);
        /* Index the spacing table by the remapped tile, so zero uses entry 9. */
        offset -= D_801B990C[value];
    }
}

/* Draw the title without palette rotation, followed by four labels and both numbers. */
static void func_001ECF34(void)
{
    DisplayState *state = DISPLAY;
    SizeCE *image;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9920);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xE3001001, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCFA7D);
    image = state->slots[6].image;
    if (state->slots[6].position.label_draw.flags & 1) {
        COMBAT_DRAW_PAIR(0xFB000000, 0xFFFFFF00 | state->slots[6].position.label_draw.alpha);
        campaign_draw_image_region(image, 0, 0, image->w, image->h, state->slots[6].position.label.x, state->slots[6].position.label.y);
    }
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFC129A25, 0xFF37FFFF);
    func_001EC2E8();
    func_001EC480();
    func_001EC618();
    func_001EC7B0();
    func_001EC948();
    func_001ECC28();
}

/* Set the frame cursors and draw the opening caption before the summary artwork. */
void func_001ED108(Descriptor15Frame *buffers)
{
    D_801969B0 = buffers->matrices + gCardMatrixCount;
    D_80197178 = buffers->vertices + D_800E79E0;
    COMBAT_DRAW_PAIR(0xDC080008, (u32)D_801B9968);
    gCardMatrixCount += D_801969B0 - (buffers->matrices + gCardMatrixCount);
    D_800E79E0 += D_80197178 - (buffers->vertices + D_800E79E0);
    func_001EC184();
    func_001ECF34();
}
