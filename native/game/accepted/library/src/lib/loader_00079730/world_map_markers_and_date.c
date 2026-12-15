/*
 * World map date, labels, traveler and route graphics. D_80197AF8 supplies the current
 * frame, selected node and animation state. D_801A7510 supplies physical positions and
 * label text. The display remap changes the label lookup while the icons use physical rows.
 *
 * To edit route graphics, keep D_801A70B0 in sync with the travel code. Each nonzero x adds
 * a waypoint there. Drawing also advances the active path step over empty slots, so the
 * point layout affects both travel time and the reveal sequence.
 */

#include "common/types.h"
#include "game/cold_boot_loader_79730.h"
#include "game/combat_draw_commands.h"

typedef struct { void *digits[10]; } DigitTable;

typedef struct { u8 values[4]; } LoaderFrameOrder;

typedef struct { u8 values[10]; } NodeList;

const double D_801A8190 = 0.6;
const double D_801A8198 = 0.4;
const char D_801A81A0[4] = "";
const char D_801A81A4[4] = "\201F";
const char D_801A81A8[4] = "%s";
const char D_801A81AC[16] = "\016%s\020cScene %d\017";
const char D_801A81BC[8] = "\016%s\017";
static const u16 s_digit_text[10][2] = {
    { 0x824F, 0x0000 }, { 0x8250, 0x0000 }, { 0x8251, 0x0000 },
    { 0x8252, 0x0000 }, { 0x8253, 0x0000 }, { 0x8254, 0x0000 },
    { 0x8255, 0x0000 }, { 0x8256, 0x0000 }, { 0x8257, 0x0000 },
    { 0x8258, 0x0000 },
};
static const DigitTable D_801A81EC = { {
    (void *)s_digit_text[0], (void *)s_digit_text[1], (void *)s_digit_text[2],
    (void *)s_digit_text[3], (void *)s_digit_text[4], (void *)s_digit_text[5],
    (void *)s_digit_text[6], (void *)s_digit_text[7], (void *)s_digit_text[8],
    (void *)s_digit_text[9],
} };
static const LoaderFrameOrder D_801A8214 = { { 0, 1, 0, 2 } };
static const NodeList D_801A8218 = { { 7, 11, 17, 18, 20, 22, 27, 31, 36, 39 } };
static const LoaderFrameOrder D_801A8224 = { { 1, 1, 2, 2 } };
const u8 D_801A8228 = 0;
static const u8 s_frame_padding[4] = { 0 };

extern u8 D_80196A32;
extern u8 D_80196A33;
extern u8 D_801A7888[];
extern u8 D_801A78D4[];
extern u8 *D_801A7898[];
extern u8 D_80196A86[];
extern u8 D_80196A93[];
extern u16 D_801A70B0[][14];
extern u8 D_80196A81[];

int __builtin_abs(int);
void world_map_draw_font_text(s32 x, s32 y, u8 *text);
void func_0004ef34(void *text, s32 x, s32 y);
s32 func_0005148c(void *text);

#define COORD(v) ((short)((v) * 4))
#define CLAMPED(v) (COORD(v) > 0 ? COORD(v) : 0)
#define CORNER(x, y) (COMBAT_DRAW_FIELD(CLAMPED(x), 12, 12) | COMBAT_DRAW_FIELD(CLAMPED(y), 0, 12))
#define MIN_ZERO(v) ((v) < 0 ? (v) : 0)
#define CLIP_OFFSET(v) MIN_ZERO(((int)COORD(v) * 1024) >> 7)
#define EDGE(v) ((u32)(COORD(v) > 0 ? COORD(v) : 0) & 0xFFF)
#define STEP(v) (((s32)COORD(v) * 1024) >> 7)
/* Convert the highlighted array index to a node number before applying the label remap. */
#define LABEL (D_801A7510[D_80197AF8->nodes[1 + D_80197AF8->pathIndex] - 1].text)
#define TILE_COORD(p) (((u32)(p) * 4) & 0xFFF)
#define ST(tile) (((u32)(tile)->s << 21) | (((u32)(tile)->t << 5) & 0xFFFF))
#define IMAGE(n) ((u32)(D_80197AF8->buffer04 + ((n) * 0xC00 + 0x1888)))

/* === Date and node label === */

/* Draw the magnitude in seven pixel cells, starting with the units at the right. */
void world_map_draw_small_digits(int left, int y, int number, int digits)
{
    int suppress = 0;
    int magnitude;
    int index, digit, x;
    magnitude = __builtin_abs(number);
    /* Zero width chooses at most three digits. Negative width leaves leading cells blank. */
    if (digits == 0) {
        if (magnitude < 10) digits = 1;
        else if (magnitude < 100) digits = 2;
        else digits = 3;
    } else if (digits < 0) {
        digits = -digits;
        suppress = 1;
    }
    number = magnitude;
    x = left + (digits - 1) * 7;
    for (index = 0; index < digits; number /= 10, x -= 7, index++) {
        digit = number % 10;
        if (suppress && number == 0 && index != 0) {
            continue;
        }
        {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(CLAMPED(x + 7), 12, 12)) | COMBAT_DRAW_FIELD(CLAMPED(y + 9), 0, 12), CORNER(x, y));
            COMBAT_DRAW_PAIR(0xE1000000,
                COMBAT_DRAW_FIELD((digit * 224) -
                    (COORD(x) < 0 ? CLIP_OFFSET(x) : 0), 16, 16) |
                COMBAT_DRAW_FIELD(0 -
                    (y * 4 < 0 ? CLIP_OFFSET(y) : 0), 0, 16));
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Place the calendar plate at (x,y). The month byte selects both text and its horizontal
 * offset. The day occupies two right aligned places with no leading zero. The year is
 * omitted.
 */
void world_map_draw_calendar_date(s32 x, s32 y)
{
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    world_map_load_paletted_tile(D_80197AF8->buffer04 + 0x200, D_80197AF8->buffer04 + 0x11C8, 0x90, 0x18, 0);
    world_map_draw_tile(x, y, 12);
    world_map_draw_font_text(x + D_801A7888[D_80196A32 - 1], y + 3, D_801A7898[D_80196A32 - 1]);
    world_map_load_paletted_tile(D_801A78D4, D_80197AF8->buffer28, 0x50, 0x11, 0);
    /* The units position stays fixed at x + 119 for single and double digit days. */
    world_map_draw_small_digits(x + 112, y + 6, D_80196A33, -2);
}

/* Draw the low digits of the magnitude with text glyphs spaced twelve pixels apart. */
void world_map_draw_text_digits(s32 left, s32 y, s32 value, s32 digits)
{
    DigitTable table = D_801A81EC;
    s32 suppress = 0;
    s32 i, digit, remaining, x, width;

    value = __builtin_abs(value);
    if (digits == 0) {
        width = value < 10 ? 1 : value < 100 ? 2 : 3;
    } else if (digits < 0) {
        width = -digits;
        suppress = 1;
    } else width = digits;
    remaining = value;
    x = left + (width - 1) * 12;
    for (i = 0; i < width; i++, remaining /= 10, x -= 12) {
        digit = remaining % 10;
        if (suppress && remaining == 0 && i != 0) {
            continue;
        }
        func_0004ef34(table.digits[digit], x, y);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Size the label at (x,y) from the remapped node text. The caller supplies a valid
 * highlight through pathIndex. The two end tiles flank the variable width strip.
 */
void world_map_draw_node_label(s32 x, s32 y)
{
    s32 right;
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80197AF8->buffer04);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_80197AF8->buffer04 + 0x6F0));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000260);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x072DF100);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5481000, 0x260);
    COMBAT_DRAW_PAIR(0xF2000000, 0xFC058);
    /* The measured width determines the right cap. The text itself starts 12 pixels in. */
    right = x + func_0005148c(LABEL);
    world_map_draw_tile(x, y, 7);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | (EDGE(right) << 12) | EDGE(y + 23), (EDGE(x + 24) << 12) | EDGE(y));
    COMBAT_DRAW_PAIR(0xE1000000,
        ((u32)(0x7E0 - (COORD(x + 24) < 0 ? MIN_ZERO(STEP(x + 24)) : 0)) << 16) |
        ((0 - (y * 4 < 0 ? MIN_ZERO(STEP(y)) : 0)) & 0xFFFF));
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    world_map_draw_tile(right, y, 8);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_0004ef34(LABEL, x + 12, y + 4);
}

/* === Traveler and map symbols === */

/*
 * Anchor the traveler at (x,y). Each direction has three images and a four step playback
 * order. Changing the six frame divisor here changes the walking animation only.
 */
void world_map_draw_traveler(s32 x, s32 y)
{
    LoaderFrameOrder order = D_801A8214;
    s32 tile = D_80197AF8->direction * 3 + order.values[(D_80197AF8->frame / 6) % 4];

    COMBAT_DRAW_PAIR(0xE3001001, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xFD180000, (u32)(D_80197AF8->buffer04 + 0x1068));
    COMBAT_DRAW_PAIR(0xF5180000, 0x07000130);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x07057200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5180400, 0x130);
    COMBAT_DRAW_PAIR(0xF2000000, 0x1C028);
    world_map_draw_tile(x - 8, y, 11);
    /* Each expanded traveler image occupies 0x1000 bytes in buffer34. */
    COMBAT_DRAW_PAIR(0xFD180000, (u32)((u8 *)D_80197AF8->buffer34 + (tile << 12)));
    COMBAT_DRAW_PAIR(0xF5180000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5181000, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C07C);
    world_map_draw_tile(x - 16, y - 24, 10);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
}

/* Clip a 16 pixel wide node rectangle to the top and left edges. */
static inline void draw_node(s32 x, s32 y, s32 height)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | (EDGE(x + 16) << 12) | EDGE(y + height), (EDGE(x) << 12) | EDGE(y));
    COMBAT_DRAW_PAIR(0xE1000000,
        ((u32)(0 - (COORD(x) < 0 ? MIN_ZERO(STEP(x)) : 0)) << 16) |
        ((0 - (y * 4 < 0 ? MIN_ZERO(STEP(y)) : 0)) & 0xFFFF));
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Offset physical node coordinates by (left,top). Rows with x equal to zero draw nothing.
 * Kinds 1 and 2 supply base icons. The ten node numbers in D_801A8218 use alternate art and
 * a different marker offset.
 */
void world_map_draw_nodes_and_markers(s32 left, s32 top)
{
    NodeList list = D_801A8218;
    LoaderFrameOrder frames = D_801A8224;
    s32 i, j, x, y;
    u8 kind;
    s32 listed;
    u8 *image, *palette;
    for (i = 0; i < 40; i++) {
        if (D_801A7510[i].x) {
            listed = 0;
            for (j = 0; j < 10; j++) {
                if (list.values[j] - 1 == i) {
                    listed++;
                    break;
                }
            }
            x = left + D_801A7510[i].x - 4;
            y = top + D_801A7510[i].y - 8;
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
            COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
            /* The low pair in each byte describes the first of four consecutive nodes. */
            switch (kind = (D_80196A86[i / 4] >> ((i & 3) * 2)) & 3) {
            case 0: break;
            case 1:
                if (listed) {
                    palette = D_80197AF8->buffer04 + 0x140;
                    image = D_80197AF8->buffer04 + 0xF68;
                } else {
                    palette = D_80197AF8->buffer04 + 0x100;
                    /* Stagger the three images by node index, changing every six frames. */
                    image = D_80197AF8->buffer04 + (0xCB0 + ((i + D_80197AF8->frame / 6) % 3) * 128);
                }
                world_map_load_paletted_tile(palette, image, 16, 16, 0);
                draw_node(x, y, 16);
                break;
            case 2:
                {
                    s32 height = 16;
                    if (listed) {
                        palette = D_80197AF8->buffer04 + 0x160;
                        image = D_80197AF8->buffer04 + 0xFE8;
                    } else {
                        u32 phase;
                        palette = D_80197AF8->buffer04 + 0x120;
                        image = D_80197AF8->buffer04 + 0xE30;
                        phase = D_80197AF8->frame;
                        /*
                         * Only the first four frames of each 90 use the frame table for
                         * this 13 pixel icon.
                         */
                        phase %= 90;
                        if (phase < 4) image += frames.values[phase] * 104;
                        height = 13;
                    }
                    world_map_load_paletted_tile(palette, image, 16, height, 0);
                    draw_node(x, y, height);
                }
                break;
            }
            /*
             * Marker bits are independent. Kind 0 can show tile 21 alone. Kind 3 suppresses
             * it.
             */
            if (kind != 3 && ((D_80196A93[i / 8] >> (i & 7)) & 1)) {
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE3001001, 0);
                COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
                COMBAT_DRAW_PAIR(0xFD180000, (u32)(D_80197AF8->buffer04 + 0x4888));
                COMBAT_DRAW_PAIR(0xF5180000, 0x07000100);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x0727F080);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5181000, 0x100);
                COMBAT_DRAW_PAIR(0xF2000000, 0x7C04C);
                if (listed) world_map_draw_tile(x + 10, y + 4, 21);
                else if (kind == 1) world_map_draw_tile(x + 8, y + 4, 21);
                else world_map_draw_tile(x + 8, y, 21);
            }
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    }
}

/* === Path visibility === */

/*
 * Draw tile 5 at path points relative to (x,y). Each row holds seven x,y pairs. A matching
 * active animation overrides the stored visibility bit and updates the shared step as it
 * scans.
 */
void world_map_draw_paths(s32 x, s32 y)
{
    s32 pair, i, end;
    s32 start;
    u16 *points;
    world_map_load_paletted_tile(D_80197AF8->buffer04 + 0xA0, D_80197AF8->buffer04 + 0x4C0, 16, 6, 0);
    for (pair = 0; pair < 40; pair++) {
        Loader79730Path *path;
        points = D_801A70B0[pair];
        if (D_80197AF8->path.active && D_80197AF8->path.pair - 1 == pair) {
            path = &D_80197AF8->path;
            if (path->reverse) {
                /*
                 * Reverse scanning assumes a nonzero x at or below step. There is no lower
                 * bound test.
                 */
                while (!points[path->step * 2]) path->step--;
                /*
                 * Both reverse ranges include step. Revealing keeps the high end of the
                 * row.
                 */
                if (path->visible) { start = path->step; end = 6; }
                else { start = 0; end = path->step; }
            } else {
                /*
                 * Forward scanning stops at slot 6. Hiding starts just beyond the current
                 * step.
                 */
                while (!points[path->step * 2] && path->step != 6) path->step++;
                if (path->visible) { start = 0; end = path->step; }
                else { start = path->step + 1; end = 6; }
            }
            i = start;
            points += i * 2;
            for (; i <= end; i++) {
                s16 dx = *points++;
                s16 dy = *points++;
                /*
                 * Drawing ends at the first hole in this range. Travel collects later
                 * nonzero points too.
                 */
                if (!dx) break;
                world_map_draw_tile(dx + x, dy + y, 5);
            }
        } else if ((D_80196A81[pair / 8] >> (pair & 7)) & 1) {
            /* The permanent enable bit selects the full row outside its animation. */
            for (i = 0; i < 7; i++) {
                s16 dx = *points++;
                s16 dy = *points++;
                if (!dx) break;
                world_map_draw_tile(dx + x, dy + y, 5);
            }
        }
    }
}

/* === Menu numbers and scroll indicators === */

/* Draw seven pixel menu digits, with digits 1 through 9 on one row and zero on another. */
void world_map_draw_menu_digits(int left, int y, int number, int digits)
{
    int suppress = 0;
    int magnitude;
    int index, digit, column, x;
    magnitude = __builtin_abs(number);
    if (digits == 0) {
        if (magnitude < 10) digits = 1;
        else if (magnitude < 100) digits = 2;
        else digits = 3;
    } else if (digits < 0) {
        digits = -digits;
        suppress = 1;
    }
    number = magnitude;
    x = left + (digits - 1) * 7;
    for (index = 0; index < digits; number /= 10, x -= 7, index++) {
        digit = number % 10;
        column = digit;
        /* Digits 1 through 9 occupy columns 0 through 8. Zero uses column 0 at t = 0x340. */
        if (digit != 0) --column;
        if (suppress && number == 0 && index != 0) {
            continue;
        }
        {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(CLAMPED(x + 7), 12, 12)) | COMBAT_DRAW_FIELD(CLAMPED(y + 9), 0, 12), CORNER(x, y));
            COMBAT_DRAW_PAIR(0xE1000000,
                COMBAT_DRAW_FIELD((column * 224) -
                    (COORD(x) < 0 ? CLIP_OFFSET(x) : 0), 16, 16) |
                COMBAT_DRAW_FIELD((digit ? 0x200 : 0x340) -
                    (y * 4 < 0 ? CLIP_OFFSET(y) : 0), 0, 16));
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Exchange tile width and height for the horizontal scroll indicators. */
static inline void draw_flipped(s32 index, s32 x, s32 y)
{
    Loader79730Tile *rect = &D_801A6FB8[index];

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE5000000 | (TILE_COORD((s16)rect->height + x) << 12) | TILE_COORD((s16)rect->width + y),
                     (TILE_COORD(x) << 12) | TILE_COORD(y));
    COMBAT_DRAW_PAIR(0xE1000000, ST(rect));
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Advance the scroll indicator fade and both sprite sequences. Clamp alpha at either
 * endpoint and stop its signed step. Each sequence drives a pair of opposite edges.
 */
void func_00082924(void)
{
    SpriteSequence *animation;
    s32 alpha;
    s32 frame;
    s32 tile;

    alpha = D_80197AF8->alpha;
    alpha += D_80197AF8->alphaStep;
    if (alpha >= 255) {
        alpha = 255;
        D_80197AF8->alphaStep = 0;
    } else if (alpha <= 0) {
        alpha = 0;
        D_80197AF8->alphaStep = 0;
    }
    D_80197AF8->alpha = alpha;
    COMBAT_DRAW_PAIR(0xE3001001, 0);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
    animation = &D_80197AF8->frames[0];
    func_0006e660(animation);
    /* The low bit selects the tile within an image. The remaining bits select the image. */
    frame = animation->frame >> 1;
    COMBAT_DRAW_PAIR(0xFD180000, IMAGE(frame));
    COMBAT_DRAW_PAIR(0xF5180000, 0x07040000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x072FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5181000, 0x40000);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C05C);
    world_map_draw_tile(152, 33, (animation->frame & 1) + 13);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD180000, IMAGE(frame + 2));
    COMBAT_DRAW_PAIR(0xF5180000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x072FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5181000, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C05C);
    world_map_draw_tile(152, 179, (animation->frame & 1) + 13);
    /* The second sequence uses flipped rectangles at the left and right edges. */
    animation = &D_80197AF8->frames[1];
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_0006e660(animation);
    frame = animation->frame >> 1;
    COMBAT_DRAW_PAIR(0xFD180000, IMAGE(frame));
    COMBAT_DRAW_PAIR(0xF5180000, 0x07040000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x072FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5181000, 0x40000);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C05C);
    draw_flipped((animation->frame & 1) + 15, 33, 108);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD180000, IMAGE(frame + 2));
    COMBAT_DRAW_PAIR(0xF5180000, 0x07040000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x072FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5181000, 0x40000);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C05C);
    draw_flipped((animation->frame & 1) + 15, 263, 108);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFA000000, -1);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
