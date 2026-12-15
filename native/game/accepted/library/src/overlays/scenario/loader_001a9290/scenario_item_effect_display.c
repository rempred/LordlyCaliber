/*
 * Item use feedback on the squad formation. D_80214EC0 interleaves a sprite and a value
 * label for each target. Each ScenarioItemEffect occupies 0x0E bytes. D_80214ECE starts
 * at the first label. Target mode 2 uses five pairs, other modes use one.
 *
 * The first pair's two enabled bytes control their respective tracks for every row.
 * When changing timing, keep the label enabled through completion. In state 0x8000
 * scenario_update_item_use_menu waits for that byte and a clear D_80214F68 before
 * spending the item and applying the final effect.
 */

#include "game/scenario_1a9290.h"
#include "game/scenario_item_effect.h"
#include "game/scenario_loader_draw.h"

typedef struct { s16 x, y; } ScenarioPosition;

extern u8 D_80213648[];
extern u8 *D_80214EAC;
extern u8 *D_80214A6C;
extern u8 D_80210320[];
extern ScenarioItemEffect D_80214ECE[];
/* Define the table after the copy to retain both KMC alignment paths. */
static const ScenarioPosition D_8021E330[9];
extern u8 D_801971F7[][25];

void *__builtin_memcpy(void *dest, const void *src, u32 count);

/* === Effect drawing === */

/* Pack the clipped coordinates of a 16 by 7 label rectangle in quarter pixels. */
#define PAIR COMBAT_DRAW_PAIR
#define CLIP4(v) (((u32)(v) * 4) & (u32)(~(s32)(s16)((u32)(v) * 4) >> 31) & 0xFFC)
#define START_LABEL_RECT(commands, texture, wrapped_x, x, y) { \
    g_display_list_cursor = (commands) + 1; \
    (commands)[0].first = 0xE7000000; \
    (commands)[0].second = 0; \
    g_display_list_cursor = (commands) + 2; \
    (commands)[1].first = (CLIP4(x + 16) << 12) | ((CLIP4(y + 7) | 0xE4000000) & 0xFF000FFFU); \
    wrapped_x = (s16)((u32)x << 2); \
    (commands)[1].second = (CLIP4(x) << 12) | CLIP4(y); \
    texture = (commands) + 2; \
    g_display_list_cursor = (commands) + 3; \
    texture->first = 0xE1000000; \
}

/* Draw active sprite rows, then the healing numbers or the first signed result label. */
void scenario_draw_item_effects(void)
{
    u16 item;
    s32 x, y;
    /* Eight local bytes belong to the observed 0x50-byte frame. */
    u32 frame_storage[2];
    ScenarioItemEffect *effect;
    s32 i;
    u8 texture_frame;
    u8 rows;
    if (!D_80214F68) return;
    effect = D_80214EC0;
    if (effect->enabled) {
        PAIR(0xDE000000, (u32)D_80213648);
        PAIR(0xE200001C, 0x00504240);
        PAIR(0xFC119623, 0xFF2FFFFF);
        PAIR(0xE3000C00, 0);
        item = effect->item;
        /* Items 6 and 7 use the palette at byte offset 96. */
        if ((u32)(item - 6) < 2U) stage_map_load_palette_16((u32)(D_80214EAC + 96));
        else stage_map_load_palette_16((u32)D_80214EAC);
        rows = item_get_target_mode(item) == 2 ? 5 : 1;
        for (i = 0; i < rows; i++) {
            effect = &D_80214EC0[i * 2];
            if (effect->value != 0x7FFF) {
                x = (u16)effect->x;
                y = (u16)effect->y;
                texture_frame = effect->frame;
                PAIR(0xFA000000, 0xFFFFFF00 | (u8)effect->intensity);
                /* Each frame occupies 0x200 bytes in the sprite bank. */
                PAIR(0xFD500000, (u32)(D_80214A6C + texture_frame * 512));
                PAIR(0xF5500000, 0x07080200);
                PAIR(0xE6000000, 0);
                PAIR(0xF3000000, 0x070FF400);
                PAIR(0xE7000000, 0);
                PAIR(0xF5400400, 0x00080200);
                PAIR(0xF2000000, 0x0007C07C);
                stage_map_draw_icon((s16)x, (s16)y, 0x4F);
            }
        }
    }
    effect = D_80214ECE;
    if (effect->enabled) {
        item = effect->item;
        /* Draw each healing gain twice with a one pixel offset for the shadow. */
        if (item < 4U) {
            rows = item_get_target_mode(item) == 2 ? 5 : 1;
            for (i = 0; i < rows; i++) {
                effect = &D_80214ECE[i * 2];
                if (effect->value != 0x7FFF) {
                    x = (u16)effect->x;
                    y = (u16)effect->y;
                    PAIR(0xE7000000, 0);
                    PAIR(0xFA000000, 0xFFFFFF00 | (u8)effect->intensity);
                    stage_map_load_digit_sheet();
                    stage_map_load_palette_16((u32)D_80210320);
                    stage_map_draw_signed_digits((s16)x - 1, (s16)y - 1, effect->value, 0);
                    stage_map_load_palette_16((u32)(D_80210320 - 32));
                    stage_map_draw_signed_digits((s16)x, (s16)y, effect->value, 0);
                }
            }
        } else if (item >= 9U) {
            /* IDs 9 and up use only the first label. A zero result draws neither sign. */
            x = (u16)D_80214ECE[0].x;
            y = (u16)D_80214ECE[0].y;
            PAIR(0xE7000000, 0);
            PAIR(0xFA000000, 0xFFFFFF00 | (u8)D_80214ECE[0].intensity);
            if (D_80214ECE[0].value > 0) {
                stage_map_load_icon_texture(D_80214EAC + 32, D_80214A6C + 0x800, 16, 77, 1);
                {
                    u32 texture_s, texture_t;
                    CombatDrawCommand *commands = g_display_list_cursor;
                    CombatDrawCommand *texture;
                    s32 wrapped_x, scaled;
                    u32 origin;
                    START_LABEL_RECT(commands, texture, wrapped_x, x, y);
                    texture_s = 0;
                    /*
                     * Positive labels stack vertically in seven pixel steps at 32
                     * texture units per pixel. Adjust the texture origin for clipping
                     * at the left and top.
                     */
                    texture_t = (item - 9) * 224;
                    if (wrapped_x < 0) {
                        scaled = wrapped_x * 8;
                        if (scaled > 0) scaled = 0;
                        scaled = texture_s - scaled;
                        origin = (u32)scaled << 16;
                    } else {
                        origin = (u32)(u16)texture_s << 16;
                    }
                    if ((s16)y < 0) {
                        s32 clamped, mask;
                        clamped = (s32)((u32)y << 18) >> 13;
                        mask = -(clamped <= 0);
                        clamped &= mask;
                        clamped = texture_t - clamped;
                        texture->second = origin | (u16)clamped;
                    } else {
                        texture->second = origin | (u16)texture_t;
                    }
                    PAIR(0xF1000000, 0x04000400);
                    PAIR(0xE7000000, 0);
                }
                stage_map_draw_icon((s16)x, (s16)y + 7, 0x59);
            } else if (D_80214ECE[0].value < 0) {
                stage_map_load_icon_texture(D_80214EAC + 64, D_80214A6C + 0xA68, 32, 13, 1);
                {
                    u32 texture_s, texture_t;
                    s32 label_y, shifted_y;
                    CombatDrawCommand *commands = g_display_list_cursor;
                    CombatDrawCommand *texture;
                    s32 wrapped_x, scaled;
                    u32 origin;
                    START_LABEL_RECT(commands, texture, wrapped_x, x, y);
                    /*
                     * Negative labels start at ID 18 and advance horizontally by 16
                     * pixels.
                     */
                    texture_s = (item - 18) * 512;
                    texture_t = 0;
                    if (wrapped_x < 0) {
                        scaled = wrapped_x * 8;
                        if (scaled > 0) scaled = 0;
                        scaled = texture_s - scaled;
                        origin = (u32)scaled << 16;
                    } else {
                        origin = (u32)(u16)texture_s << 16;
                    }
                    texture->second = origin;
                    shifted_y = (s32)((u32)y << 16);
                    label_y = shifted_y >> 16;
                    if (shifted_y < 0) {
                        s32 clamped, mask;
                        clamped = (s32)((u32)y << 18) >> 13;
                        mask = -(clamped <= 0);
                        clamped &= mask;
                        clamped = texture_t - clamped;
                        texture->second = origin | (u16)clamped;
                    }
                    PAIR(0xF1000000, 0x04000400);
                    PAIR(0xE7000000, 0);
                    stage_map_draw_icon((s16)x, label_y + 7, 0x5A);
                }
            }
        }
    }
}

#undef PAIR
#undef CLIP4
#undef START_LABEL_RECT

/* === Animation and completion === */

/*
 * Advance each active pair once. Ticks below are tested before incrementing. The menu
 * starts the sprite track and the first sprite fade out starts the labels. A label
 * reaching tick 64 clears the shared activity flag.
 */
void scenario_advance_item_effects(void)
{
    ScenarioItemEffect *effects = D_80214EC0;
    u8 count = item_get_target_mode(effects[0].item) == 2 ? 5 : 1;
    s32 i;
    for (i = 0; i < count; i++) {
        ScenarioItemEffect *effect;
        u8 tick;
        if (D_80214EC0[0].enabled) {
            effect = &D_80214EC0[i * 2];
            /* An inactive sprite skips the entire pair, including its label. */
            if (effect->value == 0x7FFF) continue;
            tick = effect->tick;
            /*
             * Fade up by 16 on ticks 0 through 15 and down by 16 on 32 through 47. Only
             * odd ticks below 24 move the sprite down.
             */
            if (tick < 48U) {
                if (tick < 16U) {
                    effect->intensity = effect->intensity + 16 < 256 ? (u16)effect->intensity + 16 : 255;
                } else if (tick >= 32U) {
                    effect->intensity = effect->intensity - 16 >= 0 ? (u16)effect->intensity - 16 : 0;
                }
                if (tick < 24U) effect->y += effect->tick % 2U;
                else if (tick >= 32U) D_80214EC0[1].enabled = 1;
            }
            /* Cycle four frames at three ticks per frame, even after the fade. */
            effect->frame = ((u32)effect->tick / 3) & 3;
            effect->tick++;
        }
        /* Label tick zero can run in the same call as sprite tick 32. */
        if (D_80214EC0[1].enabled) {
            effect = &D_80214EC0[i * 2 + 1];
            if (effect->value == 0x7FFF) continue;
            tick = effect->tick;
            /*
             * Raise intensity by 22 for twelve ticks. Hold through tick 48, then
             * subtract 16 per tick until the completion test.
             */
            if (tick < 64U) {
                if (tick < 12U) {
                    effect->intensity = effect->intensity + 22 < 256 ? (u16)effect->intensity + 22 : 255;
                } else if (tick >= 49U) {
                    effect->intensity = effect->intensity - 16 >= 0 ? (u16)effect->intensity - 16 : 0;
                }
                /*
                 * Numbers rise ten pixels and settle back two. Other labels move on odd
                 * ticks, reversing after tick 11 with direction set by the sign.
                 */
                if (effect->item < 4U) {
                    if (tick < 10U) effect->y--;
                    else if (tick < 12U) effect->y++;
                } else if (tick < 12U) {
                    if (effect->value <= 0) effect->y += tick % 2U;
                    else effect->y -= tick % 2U;
                } else if (tick < 16U) {
                    if (effect->value > 0) effect->y += tick % 2U;
                    else effect->y -= tick % 2U;
                }
                /* Request the panel transition before the label finishes fading. */
                if (tick == 48) D_80214F50 = 18;
            } else {
                /* Leave the label enable byte set for the menu's completion test. */
                D_80214F68 = 0;
            }
            effect->tick++;
        }
    }
}

/* === Formation placement === */

/*
 * Set up the sprite and signed value for item in pair slot. The member argument indexes
 * a squad position in group. For a single target the pair is always 0, even when the
 * chosen member occupies another squad slot.
 */
void scenario_init_item_effect_pair(u16 item, s32 group, s32 value, s32 slot, u8 member)
{
    ScenarioPosition positions[9];
    ScenarioPosition *position;
    u8 *members;
    s16 x, y;
    s32 index;
    __builtin_memcpy(positions, D_8021E330, sizeof(positions));
    index = slot * 2;
    D_80214EC0[index].item = item;
    D_80214EC0[index + 1].item = item;

    /*
     * A missing or blocked member marks both records with the skip value. This path
     * leaves the enable bytes and global activity flag alone.
     */
    if (member == 0xFF) {
        D_80214EC0[index].value = 0x7FFF;
        D_80214EC0[index + 1].value = 0x7FFF;
        return;
    }
    /* D_801971F7 points to the five position bytes at +7 in each 25 byte squad row. */
    members = D_801971F7[group];
    D_80214EC0[index].frame = 0;
    D_80214EC0[index].intensity = 0;
    D_80214EC0[index].tick = 0;
    D_80214EC0[index].enabled = 0;
    D_80214EC0[index].value = 0;
    D_80214EC0[index + 1].frame = 10;
    D_80214EC0[index + 1].intensity = 0;
    D_80214EC0[index + 1].tick = 0;
    D_80214EC0[index + 1].enabled = 0;
    D_80214EC0[index + 1].value = value;
    /*
     * The stored cell selects one of nine screen positions. Group effects start 11
     * pixels lower than individual effects.
     */
    position = (ScenarioPosition *)((u32)members[member] * sizeof(*positions) + (u32)positions);
    x = position->x + 93;
    if (item_get_target_mode(item) == 2)
        y = position->y + 68;
    else
        y = position->y + 57;
    D_80214EC0[index].x = x;
    D_80214EC0[index].y = y;
    D_80214EC0[index + 1].x = x + 8;
    D_80214EC0[index + 1].y = value > 0 ? y + 10 : y + 4;
    /* Center the healing digits by magnitude and give them a common baseline. */
    if (item < 4U) {
        if (value >= 100) D_80214EC0[index + 1].x -= 2;
        else if (value >= 10) D_80214EC0[index + 1].x += 2;
        else D_80214EC0[index + 1].x += 5;
        D_80214EC0[index + 1].y = y + 18;
    }
    D_80214F68 = 1;
}

static u32 s_entry_padding[3] = { 0 };

const s8 D_8021E31C[4] = "%s";
/* The leading format string is four bytes. Both doubles land on eight-byte VRAM boundaries. */
const double D_8021E320 __attribute__((aligned(4))) = 6.283185307179586;
const double D_8021E328 __attribute__((aligned(4))) = 175.0;
static const ScenarioPosition D_8021E330[9] = {
    { 0, 0 }, { -19, 6 }, { -38, 12 }, { 10, 15 }, { -9, 21 },
    { -28, 27 }, { 20, 30 }, { 1, 36 }, { -18, 42 },
};
static const u32 s_effect_padding[3] = { 0 };
