/*
 * Campaign name and birthday panels and Controller Pak directory display. NameMenu and
 * Directory are views into the state at D_801951AC and D_8019780C. Panel callbacks use the
 * supplied slot or index for the panel alpha. The fade and cursor helpers also advance
 * animation state.
 *
 * When changing the keyboard, keep its glyph pages and cursor pitch aligned with the input
 * grid. For Pak layout edits, distinguish the four export rows from the scrolling
 * directory. The two internal previews and the cached notes use the same 26 byte save
 * summary.
 */

#include "game/panel_display_values.h"
#include "common/bcopy.h"
#include "common/ob64_runtime_strings.h"
#include "common/types.h"
#include "game/cold_boot_071280.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/scenario_panel_rect.h"

typedef struct {
    u16 w;
    u16 h;
    s16 s;
    s16 t;
} Icon151;

typedef struct {
    u8 pad[0x10];
    u8 *vertices;
} VertexBuffer;

/* The Pak view starts at the menu base. The name view adds 0x60 before this layout. */
typedef struct {
    u8 pad[0x28];
    s32 alpha;
    s8 step;
} Fade712;

typedef struct {
    const char *names[12];
} MonthNames;

typedef struct {
    u16 x[3];
} DateColumnPositions;

typedef struct {
    s16 x[7];
} GlyphColumnPositions;

typedef struct {
    u8 v[29];
} Cycle712;

typedef struct {
    u16 *text;
    s32 last_row;
} TextPage;

typedef struct {
    s16 phase;
    u8 timer, flags, frame, pad05[0x1F];
    u8 *texture;
    u8 pad28[0x48];
    u8 page, pad71[3], tab, pad75[7];
    s32 first_row, saved_row, saved_column, alpha;
    s8 step;
    u8 pad8D[3];
    s32 row, visible_rows, last_row, column, last_column;
} NameMenu;

typedef struct {
    const char *labels[15];
} LabelTable;

typedef struct {
    u32 size;
    u8 pad4[4];
    u16 marker;
    u8 extension[4], name[16], pad1E[2];
} NoteRecord;

/* row_slots contains directory indices for the fixed export rows. A negative one is empty. */
typedef struct {
    u8 prefix00[0x1C];
    u32 texture;
    u8 pad20[4];
    s32 first_row;
    u8 pad28[8];
    s32 visible_rows, row_count, last_column, mode, column, selected_note, slot, field4C,
        selected_row;
    NoteRecord records[16];
    u8 pad254[0x450 - 0x254];
    s32 row_slots[4];
    u8 pad460[0x18];
    s32 free_bytes;
} Directory;

typedef struct {
    s16 x[4];
} HeaderPositions;

typedef struct {
    signed char *a;
    signed char *b;
} Help2_712;

typedef struct {
    signed char *s[4];
} Help712;

static u8 D_801A1930[64] = {
    0xFF, 0x60, 0xFF, 0x88, 0x00, 0x00, 0x00, 0x00,
    0x6F, 0xC0, 0x53, 0xC0, 0x00, 0x00, 0x00, 0x3F,
    0xFF, 0x60, 0x00, 0x78, 0x00, 0x00, 0x00, 0x00,
    0x6F, 0xC0, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF,
    0x00, 0xA0, 0x00, 0x78, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF,
    0x00, 0xA0, 0xFF, 0x88, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x53, 0xC0, 0x00, 0x00, 0x00, 0x3F,
};

static Icon151 D_801A1970[] = {
    { 8, 8, 0, 0 },
    { 8, 8, 8, 0 },
    { 6, 12, 0, 0 },
    { 6, 12, 7, 0 },
    { 18, 12, 14, 0 },
    { 14, 12, 50, 0 },
    { 18, 12, 32, 0 },
    { 22, 12, 64, 0 },
    { 22, 8, 0, 0 },
    { 22, 8, 22, 0 },
    { 45, 8, 0, 0 },
};

static char s_chapter_prologue[12] = "Prologue";
static char s_chapter_one[12] = "Chapter One";
static char s_chapter_two[12] = "Chapter Two";
static char s_chapter_three[16] = "Chapter Three";
static char s_chapter_final[16] = "Final Chapter";

static const Cycle712 D_801A2468 = { {
    0, 0, 1, 1, 2, 2, 3, 3, 3, 3, 3, 3, 2, 2, 1, 1,
    99, 4, 5, 6, 8, 8, 6, 5, 4, 3, 2, 1, 99,
} };
static const char s_month_jan[8] = "Jan.";
static const char s_month_feb[8] = "Feb.";
static const char s_month_mar[8] = "Mar.";
static const char s_month_apr[8] = "Apr.";
static const char s_month_may[8] = "May.";
static const char s_month_jun[8] = "Jun.";
static const char s_month_jul[8] = "Jul.";
static const char s_month_aug[8] = "Aug.";
static const char s_month_sep[8] = "Sep.";
static const char s_month_oct[8] = "Oct.";
static const char s_month_nov[8] = "Nov.";
static const char s_month_dec[8] = "Dec.";
static const MonthNames s_month_names = { {
    s_month_jan, s_month_feb, s_month_mar,
    s_month_apr, s_month_may, s_month_jun,
    s_month_jul, s_month_aug, s_month_sep,
    s_month_oct, s_month_nov, s_month_dec,
} };
static const DateColumnPositions D_801A2518 = { { 8, 46, 57 } };
static const char s_format_date_digit[4] = "%d";
static const u8 s_cursor_underscore[4] = "_";
static const GlyphColumnPositions D_801A2528 = { { 20, 54, 88, 122, 156, 190, 0 } };

static const char s_label_deus[8] = "Deus  ";
static const char s_label_tierra[8] = "Tierra";
static const char s_label_agua[8] = "Agua  ";
static const char s_label_sombra[8] = "Sombra";
static const char s_label_branca[8] = "Branca";
static const char s_label_flama[8] = "Flama ";
static const char s_label_vento[8] = "Vento ";
static const char s_label_ouro[8] = "Ouro  ";
static const char s_label_trueno[8] = "Trueno";
static const char s_label_trevas[8] = "Trevas";
static const char s_label_oceano[8] = "Oceano";
static const char s_label_preta[8] = "Preta ";
static const char s_label_gemeo[8] = "Gemeo ";
static const char s_label_fogo[8] = "Fogo  ";
static const char s_label_raio[8] = "Raio  ";
static const LabelTable s_calendar_labels = { {
    s_label_deus, s_label_tierra, s_label_agua,
    s_label_sombra, s_label_branca, s_label_flama,
    s_label_vento, s_label_ouro, s_label_trueno,
    s_label_trevas, s_label_oceano, s_label_preta,
    s_label_gemeo, s_label_fogo, s_label_raio,
} };

static const char s_format_converted_date[12] = "%s{X60}%2d";
static const char s_color_2[8] = "{C2}";
static const char s_color_1[8] = "{C1}";
static const char s_color_0[8] = "{C0}";
static const char s_label_exit[8] = "Exit";
static const char s_label_erase[8] = "Erase";
static const char s_label_load[8] = "Load";
static const char s_label_save[8] = "Save";
static const char s_label_controller_pak_menu[20] = "Controller Pak Menu";
static const HeaderPositions D_801A2644 = { { 20, 74, 130, 190 } };
static const char s_format_string[4] = "%s";
static const char s_format_colored_label[12] = "%s%s{C0}";

/* OB64 text uses \016 (0x0E) to start the narrow font and \017 (0x0F) to end it.
 * The {C13} and {C0} color codes sit outside the narrow text. */
static const char s_label_ogre_battle_game_notes[36] = "{C13}\016OgreBattle Game Notes\017{C0}";
static const char s_label_game_notes[20] = "{C13}\016Game Notes\017";
static const char s_label_pages[12] = "\016Pages\017{C0}";
static const char s_format_color_space[4] = "%s ";
static const char s_label_colon[4] = ":";
static const char s_format_ogre_battle_64_slot[16] = "OGREBATTLE64 %d";
static const char s_label_no_data[8] = "No Data";
static const char s_label_digit_one[4] = "1";
static const char s_format_name_extension[8] = "%s.%s";
static const char s_format_page_count[4] = "%3d";
static const char s_label_left[8] = "Left";

extern signed char D_801A294C[];
extern signed char D_801A2970[];
extern signed char D_801A2988[];
extern signed char D_801A2998[];
extern signed char D_801A29A8[];
extern signed char D_801A29C8[];
extern signed char D_801A29D8[];
extern signed char D_801A29E8[];
extern signed char D_801A2A0C[];
extern signed char D_801A2A1C[];
extern signed char D_801A2A38[];
extern signed char D_801A2A5C[];
extern signed char D_801A2A90[];
extern signed char D_801A2AC0[];
extern signed char D_801A2ADC[];
extern signed char D_801A2AEC[];
extern signed char D_801A2B08[];
extern signed char D_801A2B24[];
extern signed char D_801A2B3C[];
extern signed char D_801A2B5C[];
extern signed char D_801A2B6C[];
extern signed char D_801A2B7C[];
extern signed char D_801A2BA8[];
extern signed char D_801A2BC8[];
extern signed char D_801A2BD8[];
extern signed char D_801A2BE8[];

static char *s_chapter_labels[] = {
    s_chapter_prologue, s_chapter_one, s_chapter_two,
    s_chapter_three, s_chapter_final,
};
static const char *s_label_colors[] = {
    s_color_0, s_color_1, s_color_2,
};
static const char *s_pak_menu_labels[] = {
    s_label_save, s_label_load,
    s_label_erase, s_label_exit,
};
static Help2_712 s_pak_help_messages[] = {
    { 0, 0 },
    { D_801A2B3C, 0 },
    { D_801A2B24, 0 },
    { D_801A2B08, 0 },
    { D_801A2AEC, 0 },
    { D_801A2ADC, 0 },
    { D_801A2AC0, 0 },
    { D_801A2A90, D_801A2A5C },
    { D_801A2A38, D_801A2A1C },
    { D_801A2A0C, D_801A29E8 },
    { D_801A2A0C, D_801A29E8 },
    { D_801A29D8, D_801A29E8 },
    { D_801A29C8, D_801A29A8 },
    { D_801A2998, D_801A29A8 },
    { D_801A2988, D_801A29A8 },
    { D_801A2970, 0 },
    { D_801A2A38, D_801A2A1C },
    { D_801A294C, D_801A2A1C },
};

/* The second four-line record ends with the null word in the following row. */
static signed char *s_pak_recovery_lines[] = {
    D_801A2BE8, D_801A2BD8, D_801A2BC8, D_801A2BA8,
    D_801A2B7C, D_801A2B6C, D_801A2B5C,
};

extern u8 *D_801951AC;
extern u8 *D_8019780C;
extern VertexBuffer *g_active_frame_buffers;
extern u16 D_800E79E0;
extern u8 D_801939D1;
extern u16 D_800E79B0[];
extern TextPage D_801A2C50[];
extern const char D_801A28B4[];
extern u8 D_801A28C8[];
extern u8 D_801A28CC[];
extern u8 D_801A28D4[];
extern u8 D_801A28E4[];
extern u8 D_801A28F8[];
extern u8 D_801A2910[];
extern signed char D_801A291C[];
extern signed char D_801A2934[];
extern const char D_801A2C24[];
extern const char D_801A2C34[];
extern char D_801A2C44[];

void func_000523b4(int);
void func_0004ef34(void *, s32, s32);
int sprintf(char *, const char *, ...);
u8 func_0004f2e4(u8, s32);
void panel_draw_horizontal_strip(s32, s32, s32);
void panel_draw_selection_cursor(s32, s32);
void decode_glyph_to_ascii(const u8 *glyphs, u8 *output, u32 length);
s32 save_menu_pak_note_matches_codes(s32, void *, void *);
s32 strlen(const s8 *);

static void func_0007819c(s32 x, s32 y, u8 cycle);
static void func_0007828c(u8 *s, u8 *tmp);
static void func_00078344(u8 *src, u8 *dst, s32 n);

#define NAME_MENU ((NameMenu *)D_801951AC)
/* The first word combines phase, timer and flags. Cursor tests mask out the timer. */
#define NAME_MENU_FLAGS (*(u32 *)D_801951AC)
#define DIRECTORY_MENU ((Directory *)D_8019780C)
#define DIRECTORY_MENU_FLAGS (*(u32 *)D_8019780C)

/* === Shared art and entry fade === */

/* Draw icon index at (x,y) using the size and texture origin in D_801A1970. */
static void func_00075300(s32 x, s32 y, s32 index)
{
    Icon151 *icon = &D_801A1970[(u16)index];

    PANEL_RECT(x, y, x + icon->w, y + icon->h, icon->s, icon->t);
}

/*
 * Submit four background vertices with the name texture for source 0 or the Pak texture
 * otherwise.
 */
void campaign_draw_name_and_pak_background(s32 source)
{
    u32 texture;
    if (source == 0) {
        texture = (u32)NAME_MENU->texture;
    } else {
        texture = DIRECTORY_MENU->texture;
    }

    COMBAT_DRAW_PAIR(0xDA380007, (u32)g_panel_list + (PANEL_KSEG0_BASE + 0x08));
    COMBAT_DRAW_PAIR(0xDA380005, (u32)g_panel_list + (PANEL_KSEG0_BASE + 0x48));
    COMBAT_DRAW_PAIR(0xDA380003, (u32)g_panel_list + (PANEL_KSEG0_BASE + 0x88));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xD9000000, 0);
    COMBAT_DRAW_PAIR(0xD9FFFFFF, 0x200404);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A4000);
    COMBAT_DRAW_PAIR(0xFC121824, 0xFF33FFFF);
    COMBAT_DRAW_PAIR(0xE3000C00, 0x80000);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xD7000002, PANEL_TEXTURE_SCALE);
    COMBAT_DRAW_PAIR(0xFD100000, texture + 0x80);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, texture + 0x4A0);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07018060);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0x18060);
    COMBAT_DRAW_PAIR(0xF2000000, 0xFC0FC);
    bcopy(D_801A1930, g_active_frame_buffers->vertices + D_800E79E0 * 16, 64);
    COMBAT_DRAW_PAIR(0x01004008, (u32)(g_active_frame_buffers->vertices + D_800E79E0 * 16));
    COMBAT_DRAW_PAIR(0x06000204, 0x406);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    D_800E79E0 += 4;
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Advance the name overlay at +0x88 by its signed step. Only the zero endpoint clears the
 * step. The controller detects exit at alpha 255.
 */
void campaign_draw_name_and_date_fade(struct Panel *panel, int slot) {
    Fade712 *fade = (Fade712 *)(D_801951AC + 0x60);

    if (fade->step != 0) {
        fade->alpha += fade->step;
        if (fade->alpha >= 255) {
            fade->alpha = 255;
        } else if (fade->alpha <= 0) {
            fade->alpha = 0;
            fade->step = 0;
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3000A01, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xE200001C, 0x5041C8);
        /* Byte +0x8B holds the low byte of the clamped alpha word. */
        COMBAT_DRAW_PAIR(0xFA000000, D_801951AC[0x8B]);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE45003C0, 0);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

/* === Birthday and name display === */

/* Apply the panel alpha and inset the converted preview twelve pixels on each axis. */
void campaign_draw_converted_date_panel(struct Panel *panel, s32 index) {
    s16 *entry = (s16 *)(index * 2 + (s32)panel);
    s32 x = panel->field2C;
    s32 y = panel->field30;
    func_000523b4(entry[0xC]);
    campaign_draw_converted_date(x + 0xC, y + 0xC);
}

/*
 * Draw the editable Gregorian month, day tens and day units. D_801A2518 sets all three
 * horizontal positions, including the marker for the current caret.
 */
void campaign_draw_date_input_panel(Panel *panel, s32 slot)
{
    char text[16];
    MonthNames months = s_month_names;
    DateColumnPositions columns = D_801A2518;
    s32 x = panel->field2C;
    s32 y = panel->field30;

    func_000523b4(((s16 *)((u32)panel + (u32)slot * 2))[12]);
    /* Read the original month and day at +0xAA and +0xAB. Month numbers start at one. */
    strcpy_0002c950((unsigned char *)text, (const unsigned char *)months.names[D_801951AC[0xAA] - 1]);
    func_0004ef34(text, x + columns.x[0], y + 4);
    sprintf(text, s_format_date_digit, (u8)(D_801951AC[0xAB] / 10U));
    func_0004ef34(text, x + columns.x[1], y + 4);
    sprintf(text, s_format_date_digit, (u8)(D_801951AC[0xAB] % 10U));
    func_0004ef34(text, x + columns.x[2], y + 4);
    /* The caret byte at +0x75 selects one of the same three column origins. */
    func_0004ef34((void *)s_cursor_underscore, x + columns.x[D_801951AC[0x75]], y + 6);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x00008000);
    COMBAT_DRAW_PAIR(0xD7000002, PANEL_TEXTURE_SCALE);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)NAME_MENU->texture + 0x60);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)NAME_MENU->texture + 0x3E0);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0705F2AB);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400600, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000BC01C);
    func_00075300(x + 8, y - 7, 10);
}

/*
 * Render the name at +0x5C and measure the glyphs before the caret to locate its marker.
 * Mode 0 shifts the text and caret six pixels left.
 */
void campaign_draw_name_and_caret(Panel *panel, s32 slot)
{
    s32 x = panel->field2C;
    s32 y, text_width, column;
    u8 *cursor;

    if (D_801939D1 == 0) {
        x -= 6;
    }
    column = 0;
    y = panel->field30;
    func_000523b4(((s16 *)((u32)panel + (u32)slot * 2))[12]);
    func_0004ef34(D_801951AC + 0x5C, x + 16, y + 4);
    cursor = D_801951AC + 0x5C;
    text_width = 0;
    for (; column < D_801951AC[0x75]; column++) {
        s32 width = func_0004f2e4(*cursor, 0);
        /* A width of 11 consumes two source bytes for this one caret step. */
        if (width == 11) {
            cursor += 2;
        } else {
            cursor++;
        }
        text_width += width;
    }
    func_0004ef34((void *)s_cursor_underscore, (x + 16) + text_width, y + 8);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x00008000);
    COMBAT_DRAW_PAIR(0xD7000002, PANEL_TEXTURE_SCALE);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)NAME_MENU->texture + 0x40);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)NAME_MENU->texture + 0x3A0);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0701F800);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400200, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C01C);
    if (NAME_MENU->phase == 2) {
        /* The low two input bits independently shift the edge icons down one pixel. */
        func_00075300(panel->field2C + 8, panel->field38 + (((D_800E79B0[0] >> 1) & 1) - 3), 0);
        func_00075300(panel->field34 - 16, (panel->field38 - 3) + (D_800E79B0[0] & 1), 1);
    }
}

/*
 * Offset the keyboard cursor horizontally when active. Value 99 restarts the cycle at zero.
 */
static inline void draw_animated_cursor(s32 x, s32 y, u8 active)
{
    Cycle712 frames = D_801A2468;
    s32 frame_offset = 0;
    if (active) {
        frame_offset = frames.v[NAME_MENU->frame++];
        if (frame_offset == 99) {
            NAME_MENU->frame = 0;
            frame_offset = 0;
        }
    }
    panel_draw_selection_cursor(x + frame_offset, y);
}

/*
 * Draw six header commands above the scrolling keyboard. Only the visible page rows supply
 * glyphs. The menu controller has a separate byte lookup for writing characters.
 */
void campaign_draw_name_keyboard(Panel *panel, s32 slot)
{
    u16 glyphs[11][2];
    GlyphColumnPositions columns = D_801A2528;
    s32 row, column;
    s32 x, y;
    u8 page;
    s16 value;
    for (row = 10; row >= 0; row -= 1) {
        glyphs[row][1] = 0;
    }
    value = ((s16 *)((u32)panel + (u32)slot * sizeof(s16)))[12];
    if (value == 0) {
        return;
    }
    x = panel->field2C;
    y = panel->field30;
    func_000523b4(value);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xD7000002, PANEL_TEXTURE_SCALE);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)NAME_MENU->texture);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x7000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)NAME_MENU->texture + 0xA0);
    COMBAT_DRAW_PAIR(0xF5500000, 0x7000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x711F156);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400C00, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x17C02C);
    /* The header uses icons 2 through 7 at a 34 pixel pitch. */
    func_00075300(x + 36, y + 8, 2);
    func_00075300(x + 70, y + 8, 3);
    func_00075300(x + 104, y + 10, 4);
    func_00075300(x + 138, y + 10, 5);
    func_00075300(x + 172, y + 10, 6);
    func_00075300(x + 206, y + 10, 7);
    /* Tab 2 uses the generated glyph page at index 6 regardless of the regular page. */
    if (NAME_MENU->tab == 2) {
        page = 6;
    } else {
        page = NAME_MENU->page;
    }
    for (row = 0; row < NAME_MENU->visible_rows; row++) {
        s32 index = NAME_MENU->first_row + row;
        if (index <= NAME_MENU->last_row) {
            s32 row_y;
            /*
             * Each row contains ten halfwords. Terminate each displayed glyph separately
             * and space the cells 23 pixels across and 20 down.
             */
            u16 *cells = D_801A2C50[page].text + index * 10;
            for (column = 0, row_y = row * 20 + 38; column < 10; column++) {
                glyphs[column][0] = *cells++;
                glyphs[column][1] = 0;
                func_0004ef34(glyphs[column], x + column * 23 + 20, y + row_y);
            }
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    panel_draw_horizontal_strip(x - 3, y + 24, panel->field34 + 2);
    if (NAME_MENU->tab == 2 && NAME_MENU->phase == 2) {
        COMBAT_DRAW_PAIR(0xFD100000, (u32)NAME_MENU->texture + 0x20);
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x7000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x703C000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFD500000, (u32)NAME_MENU->texture + 0x2E0);
        COMBAT_DRAW_PAIR(0xF5500000, 0x7000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x705F2AB);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5400600, 0);
        COMBAT_DRAW_PAIR(0xF2000000, 0xBC01C);
        func_00075300(x + 24, y - 7, 8);
        func_00075300(panel->field34 - 46, y - 7, 9);
    }
    /*
     * The grid tests phase 2 and flag bit 0. The header requires the entire flag byte to
     * equal 1 and uses its own column offsets.
     */
    if (NAME_MENU->row >= 0) {
        draw_animated_cursor(NAME_MENU->column * 23 + x, (NAME_MENU->row - NAME_MENU->first_row) * 20 + y + 38,
                             (NAME_MENU_FLAGS & 0xFFFF0001) == 0x20001);
    } else {
        draw_animated_cursor(
            x + *(const s16 *)((const u8 *)&columns + (u32)NAME_MENU->column * sizeof(s16)) - 4, y + 10,
            (NAME_MENU_FLAGS & 0xFFFF00FF) == 0x20001);
    }
    /*
     * The final row index is inclusive. A value of 5 means at least six rows for five
     * places.
     */
    if (NAME_MENU->last_row >= 5) {
        s32 right = panel->field34 - 4;
        s32 top = panel->field30 + 30;
        s32 bottom = panel->field38 - 12;
        func_000535d0(panel, NAME_MENU->first_row, NAME_MENU->visible_rows, NAME_MENU->last_row, right, top,
                      bottom);
    }
}

/*
 * Format the converted month and day at +0xAE and +0xAF using the fifteen game month
 * labels. This panel leaves the year out.
 */
void campaign_draw_converted_date(s32 x, s32 y)
{
    LabelTable table = s_calendar_labels;
    char text[0x38];

    sprintf(text, s_format_converted_date, table.labels[D_801951AC[0xAE] - 1], D_801951AC[0xAF]);
    func_0004ef34(text, x, y);
}

/* === Controller Pak directory === */

/* Draw the Pak heading when the indexed panel alpha is nonzero. */
void save_menu_draw_pak_heading(Panel *panel, s32 slot)
{
    s16 *entry = (s16 *)((u32)slot * 2 + (u32)panel);
    s16 value = entry[12];

    if (value != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;

        func_000523b4(value);
        func_0004ef34((void *)s_label_controller_pak_menu, x + 8, y);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

/*
 * Render four command labels, the visible notes and free pages. Export rows refer to
 * row_slots while ordinary rows add first_row to the screen row. Neither the display style
 * nor the page count authorizes a transfer.
 */
void save_menu_draw_pak_directory(Panel *panel, s32 slot)
{
    char *label;
    char number[32];
    HeaderPositions positions = D_801A2644;
    u8 name[128];
    u8 extension[24];
    char text[256];
    s32 row_offset_y, row_y;
    s32 x, y, row, note_index, label_style, mode;
    s16 value = ((s16 *)((u32)panel + (u32)slot * 2))[12];
    if (value == 0) {
        return;
    }
    x = panel->field2C;
    y = panel->field30;
    func_000523b4(value);
    /* Mode 1 highlights the current command separately from its style during an operation. */
    for (row = 0; row < 4; row++) {
        switch (DIRECTORY_MENU->mode) {
        case 0:
        case 100:
        case 107:
        case 108:
        case 115:
        case 117:
        case 118:
            sprintf(text, s_format_string, s_pak_menu_labels[row]);
            break;
        case 1:
            sprintf(text, s_format_colored_label, DIRECTORY_MENU->column == row ? s_color_2 : s_color_0,
                          s_pak_menu_labels[row]);
            break;
        default:
            sprintf(text, s_format_colored_label, DIRECTORY_MENU->column == row ? s_color_1 : s_color_0,
                          s_pak_menu_labels[row]);
        }
        func_0004ef34(text, x + positions.x[row] + 16, y + 4);
    }
    mode = DIRECTORY_MENU->mode;
    /*
     * The single heading covers modes 3 through 7 and 101. Mode 2 still uses the two
     * headings even though it draws fixed export rows below.
     */
    if (mode >= 3 && (mode <= 7 || DIRECTORY_MENU->mode == 101)) {
        func_0004ef34((void *)s_label_ogre_battle_game_notes, x + 64, y + 19);
    } else {
        func_0004ef34((void *)s_label_game_notes, x + 64, y + 19);
        func_0004ef34((void *)s_label_pages, x + 192, y + 19);
    }
    for (row = 0; row < DIRECTORY_MENU->visible_rows; row++) {
        /* Keep the thirteen pixel pitch in sync with both row cursor calculations. */
        row_offset_y = row * 13 + 40;
        note_index = DIRECTORY_MENU->first_row + row;
        label_style = -1;
        switch (DIRECTORY_MENU->mode) {
        /*
         * Mode 2 uses style 0 on all rows. Mode 3 uses style 2 on the chosen row. Later
         * export steps use style 1 there.
         */
        case 2:
            label_style = 0;
            /* Fall through. */
        case 3:
            if (label_style == -1) {
                label_style = DIRECTORY_MENU->selected_row == row ? 2 : 0;
            }
            /* Fall through. */
        case 4:
        case 5:
        case 6:
        case 7:
        case 101:
            if (label_style == -1) {
                label_style = DIRECTORY_MENU->selected_row == row ? 1 : 0;
            }
            sprintf(number, s_format_color_space, s_label_colors[label_style]);
            func_0004ef34(number, x + 30, y + row_offset_y);
            number[0] = (row + 1) % 10 + '0';
            number[1] = 0;
            if (row == 0) {
                func_0004ef34(number, x + 30, y + 40);
            } else {
                func_0004ef34(number, x + 28, y + row_offset_y);
            }
            row_y = y + row_offset_y;
            func_0004ef34((void *)s_label_colon, x + 36, row_y);
            /*
             * Mapped rows display a generated label using row number 1 through 4. A missing
             * mapping selects the empty label.
             */
            if (DIRECTORY_MENU->row_slots[row] != -1) {
                sprintf(text, s_format_ogre_battle_64_slot, row + 1);
                label = text;
            } else {
                label = (char *)s_label_no_data;
            }
            func_0004ef34(label, x + 44, row_y);
            sprintf(number, s_format_color_space, s_label_colors[0]);
            func_0004ef34(number, x + 30, y + row_offset_y);
            continue;
        case 0:
        case 1:
        case 100:
        case 102:
        case 104:
        case 106:
        case 107:
        case 108:
        case 115:
        case 117:
        case 118:
            label_style = 0;
            /* Fall through. */
        /* Import and delete selection use style 2 for the chosen physical note. */
        case 8:
        case 13:
            if (label_style == -1) {
                label_style = DIRECTORY_MENU->selected_note == note_index ? 2 : 0;
            }
            /* Fall through. */
        default:
            if (label_style == -1) {
                label_style = DIRECTORY_MENU->selected_note == note_index ? 1 : 0;
            }
            sprintf(number, s_format_color_space, s_label_colors[label_style]);
            func_0004ef34(number, x + 30, (y + 40) + row * 13);
            if (note_index < DIRECTORY_MENU->row_count) {
                s32 digit;
                NoteRecord *record;
                /*
                 * The sixteen note positions need only a fixed tens glyph for numbers 10
                 * through 16.
                 */
                if ((note_index + 1) / 10 != 0) {
                    func_0004ef34((void *)s_label_digit_one, x + 22, (y + 40) + row * 13);
                }
                digit = (note_index + 1) % 10;
                number[0] = digit + '0';
                number[1] = 0;
                if (digit == 1) {
                    func_0004ef34(number, x + 30, y + row_offset_y);
                } else {
                    func_0004ef34(number, x + 28, y + row_offset_y);
                }
                func_0004ef34((void *)s_label_colon, x + 36, (y + 40) + row * 13);

                if (DIRECTORY_MENU->records[note_index].marker != 0) {
                    record = &DIRECTORY_MENU->records[note_index];
                    /*
                     * Filter the sixteen name bytes and four extension bytes separately,
                     * then decode and expand each field before combining them.
                     */
                    func_00078344(record->name, (u8 *)text, 16);
                    decode_glyph_to_ascii((u8 *)text, name, 16);
                    name[16] = 0;
                    func_0007828c(name, (u8 *)text);
                    func_00078344(DIRECTORY_MENU->records[note_index].extension, (u8 *)text, 4);
                    decode_glyph_to_ascii((u8 *)text, extension, 4);
                    extension[4] = 0;
                    func_0007828c(extension, (u8 *)text);
                    sprintf(text, s_format_name_extension, name, extension);
                    func_0004ef34(text, x + 44, (y + 40) + row * 13);
                    /* Round a used note up to whole 256 byte pages. */
                    sprintf(text, s_format_page_count,
                                  (u32)(DIRECTORY_MENU->records[note_index].size + 255) >> 8);
                    func_0004ef34(text, x + 200, (y + 40) + row * 13);
                }
            }
        }
        sprintf(number, s_format_color_space, s_label_colors[0]);
        func_0004ef34(number, x + 30, y + row_offset_y);
    }
    func_0004ef34((void *)s_label_left, x + 36, y + 98);
    /*
     * Free space displays only complete pages. The writer separately checks directory
     * capacity.
     */
    sprintf(number, s_format_page_count, DIRECTORY_MENU->free_bytes / 256);
    func_0004ef34(number, x + 200, y + 98);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    panel_draw_horizontal_strip(x - 3, y + 16, panel->field34 + 2);
    panel_draw_horizontal_strip(x - 3, y + 30, panel->field34 + 2);
    panel_draw_horizontal_strip(x - 3, y + 92, panel->field34 + 2);
    /*
     * The command cursor follows its header position. A directory cursor subtracts the
     * scroll origin, while a fixed row cursor uses selected_row directly.
     */
    switch (DIRECTORY_MENU->mode) {
    case 1:
        func_0007819c(x + positions.x[DIRECTORY_MENU->column] - 4, y + 4,
                      (DIRECTORY_MENU_FLAGS & 0xFFFF00FF) == 0x20001);
        break;
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 101:
        func_0007819c(x, DIRECTORY_MENU->selected_row * 13 + y + 42, (DIRECTORY_MENU_FLAGS & 0xFFFF0001) == 0x20001);
        break;
    case 8:
    case 13:
        func_0007819c(x, (DIRECTORY_MENU->selected_note - DIRECTORY_MENU->first_row) * 13 + y + 42,
                      (DIRECTORY_MENU_FLAGS & 0xFFFF0001) == 0x20001);
    }
    /*
     * Skip the scroll bar for modes 3 through 7 and 101. Other modes use the full directory
     * count and an inclusive final index.
     */
    if (DIRECTORY_MENU->mode < 3)
        goto draw_scrollbar;
    if (DIRECTORY_MENU->mode < 8)
        return;
    if (DIRECTORY_MENU->mode == 101)
        return;
draw_scrollbar:
    if (DIRECTORY_MENU->row_count >= 5) {
        s32 right;
        s32 top;
        s32 bottom;
        Panel *window;
        u8 first;
        u8 last;
        u8 visible;
        right = panel->field34 - 4;
        top = panel->field30 + 32;
        bottom = panel->field38 - 24;
        window = panel;
        first = DIRECTORY_MENU->first_row;
        last = DIRECTORY_MENU->row_count - 1;
        visible = DIRECTORY_MENU->visible_rows;
        func_000535d0(window, first, visible, last, right, top, bottom);
    }
}

/*
 * Advance the Pak fade at +0x28. Alpha zero stops the incoming step. The exit phase waits
 * for 255. The full screen rectangle ignores panel position.
 */
void save_menu_draw_pak_fade(struct Panel *panel, int slot) {
    Fade712 *fade = (Fade712 *)(D_8019780C);

    if (fade->step != 0) {
        fade->alpha += fade->step;
        if (fade->alpha >= 255) {
            fade->alpha = 255;
        } else if (fade->alpha <= 0) {
            fade->alpha = 0;
            fade->step = 0;
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3000A01, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xE200001C, 0x5041C8);
        COMBAT_DRAW_PAIR(0xFA000000, D_8019780C[0x2B]);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE45003C0, 0);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

/* === Note and slot previews === */

/*
 * Select the mapped directory entry for modes 3 through 7 and 101, or selected_note
 * otherwise. A missing mapping and a failed code comparison have different fallback text.
 */
void save_menu_draw_pak_note_preview(Panel *panel, s32 index)
{
    char text[32];
    s16 value = ((s16 *)((u32)panel + (u32)index * 2))[12];

    if (value != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        s32 slot = -1;
        s32 mode;
        func_000523b4(value);
        mode = DIRECTORY_MENU->mode;
        switch (mode) {
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
        case 101: {
            s32 selected = DIRECTORY_MENU->row_slots[DIRECTORY_MENU->selected_row];
            if (selected != -1) {
                slot = selected;
            }
            break;
        }
        default:
            slot = DIRECTORY_MENU->selected_note;
        }
        if (slot != -1) {
            sprintf(text, D_801A28B4, slot + 1);
            func_0004ef34(text, x + 20, y + 2);
            /*
             * The preview supplies its own code pointers. On a match the summary starts at
             * +0x298 plus 26 bytes per directory entry.
             */
            if (save_menu_pak_note_matches_codes(slot, D_801A28C8, D_801A28CC)) {
                save_menu_draw_save_header(D_8019780C + (slot * 26 + 0x298), x + 20, y + 19, 0);
            } else {
                func_0004ef34(D_801A28D4, x + 12, y + 24);
                func_0004ef34(D_801A28E4, x + 12, y + 40);
            }
        } else {
            func_0004ef34(D_801A28F8, x + 12, y + 2);
            func_0004ef34(D_801A2910, x + 12, y + 24);
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        panel_draw_horizontal_strip(x - 3, y + 12, panel->field34 + 2);
    }
}

/*
 * Show internal slot 0 from +0x264. Modes 2 and 9 give the selected slot style 2 and a
 * cursor while the player chooses the export source or import destination.
 */
void save_menu_draw_first_slot_panel(struct Panel *panel, s32 index) {
    s16 *entry = (s16 *)(index * 2 + (s32)panel);
    if (entry[0xC] != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        s32 slot;
        s32 mode;
        func_000523b4(entry[0xC]);
        func_0004ef34(D_801A291C, x + 8, y + 2);
        slot = 0;
        switch (DIRECTORY_MENU->mode) {
            case 0:
            case 1:
            case 100:
            case 102:
            case 104:
            case 106:
            case 107:
            case 108:
            case 115:
                break;
            case 2:
            case 9:
                if (DIRECTORY_MENU->slot == 0) {
                    slot = 2;
                }
                break;
            default:
                if (DIRECTORY_MENU->slot == 0) {
                    slot = 1;
                }
                break;
        }
        save_menu_draw_save_header(D_8019780C + 0x264, x + 4, y + 0x13, slot);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        panel_draw_horizontal_strip(x - 3, y + 0xC, panel->field34 + 2);
        mode = DIRECTORY_MENU->mode;
        if (mode == 2) {
            goto cursor;
        }
        if (mode == 9) {
        cursor:
            if (DIRECTORY_MENU->slot == 0) {
                func_0007819c(x - 12, y + 6, (DIRECTORY_MENU_FLAGS & 0xFFFF0001) == 0x20001);
            }
        }
    }
}

/*
 * Show internal slot 1 from +0x27E. The local slot variable selects the text style.
 * Directory.slot determines which internal summary is highlighted.
 */
void save_menu_draw_second_slot_panel(struct Panel *panel, s32 index) {
    s16 *entry = (s16 *)(index * 2 + (s32)panel);
    if (entry[0xC] != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        s32 slot;
        s32 mode;
        func_000523b4(entry[0xC]);
        func_0004ef34(D_801A2934, x + 8, y + 2);
        slot = 0;
        switch (DIRECTORY_MENU->mode) {
            case 0:
            case 1:
            case 100:
            case 102:
            case 104:
            case 106:
            case 107:
            case 108:
            case 115:
                break;
            case 2:
            case 9:
                if (DIRECTORY_MENU->slot == 1) {
                    slot = 2;
                }
                break;
            default:
                if (DIRECTORY_MENU->slot == 1) {
                    slot = 1;
                }
                break;
        }
        save_menu_draw_save_header(D_8019780C + 0x27E, x + 4, y + 0x13, slot);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        panel_draw_horizontal_strip(x - 3, y + 0xC, panel->field34 + 2);
        mode = DIRECTORY_MENU->mode;
        if (mode == 2) {
            goto cursor;
        }
        if (mode == 9) {
        cursor:
            if (DIRECTORY_MENU->slot == 1) {
                func_0007819c(x - 12, y + 6, (DIRECTORY_MENU_FLAGS & 0xFFFF0001) == 0x20001);
            }
        }
    }
}

/* === Transfer messages and recovery === */

/*
 * Select one or two message lines by operation mode. Export, import and delete prompts use
 * indices 9 through 11 and their action modes use 12 through 14.
 */
void save_menu_draw_pak_message(struct Panel *panel, s32 index) {
    s16 *entry = (s16 *)(index * 2 + (s32)panel);
    if (entry[0xC] != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        s32 message;
        func_000523b4(entry[0xC]);
        switch (DIRECTORY_MENU->mode) {
            case 5:
                message = 9;
                break;
            case 6:
                message = 12;
                break;
            case 11:
                message = 10;
                break;
            case 12:
                message = 13;
                break;
            case 14:
                message = 11;
                break;
            case 15:
                message = 14;
                break;
            case 0x75:
                message = 16;
                break;
            case 0x76:
                message = 17;
                break;
            default:
                /*
                 * Most completion messages index from mode 100. Modes 117 and 118 instead
                 * use 16 and 17.
                 */
                message = DIRECTORY_MENU->mode - 100;
                break;
        }
        if (s_pak_help_messages[message].b == ((void *)0)) {
            func_0004ef34(s_pak_help_messages[message].a, x + 8, y + 8);
        } else {
            func_0004ef34(s_pak_help_messages[message].a, x + 8, y + 1);
            func_0004ef34(s_pak_help_messages[message].b, x + 8, y + 0x10);
        }
    }
}

/*
 * Draw the recovery text for mode 100 or the second choice set for mode 116. The optional
 * fourth line depends on the table and the cursor follows field4C in 15 pixel steps.
 */
void save_menu_draw_pak_recovery_choices(struct Panel *panel, s32 index) {
    s16 *entry = (s16 *)(index * 2 + (s32)panel);
    if (entry[0xC] != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        s32 message;
        s32 mode;
        s32 baseMode = 100;
        u32 messageOffset;
        func_000523b4(entry[0xC]);
        mode = DIRECTORY_MENU->mode;
        message = 0;
        if (mode != baseMode) {
            message = mode == 0x74;
        }
        messageOffset = message * sizeof(Help712);
        func_0004ef34(((Help712 *)((u32)s_pak_recovery_lines + messageOffset))->s[0], x + 4, y + 1);
        func_0004ef34(((Help712 *)((u32)s_pak_recovery_lines + messageOffset))->s[1], x + 8, y + 0x10);
        func_0004ef34(((Help712 *)((u32)s_pak_recovery_lines + messageOffset))->s[2], x + 8, y + 0x1F);
        if (((Help712 *)((u32)s_pak_recovery_lines + messageOffset))->s[3] != ((void *)0)) {
            func_0004ef34(((Help712 *)((u32)s_pak_recovery_lines + messageOffset))->s[3], x + 8, y + 0x2E);
        }
        mode = DIRECTORY_MENU->mode;
        if (mode == baseMode) {
            goto draw;
        }
        if (mode == 0x74) {
        draw:
            {
                s32 row = DIRECTORY_MENU->field4C * 15 + 0x12;
                func_0007819c(x + 4, y + row, (DIRECTORY_MENU_FLAGS & 0xFFFF0001) == 0x20001);
            }
        }
    }
}

/*
 * Format a note or internal summary at (x,y) using slot as a style index. A leading 0xFF
 * selects the empty text. Restore style 0 after drawing.
 */
void save_menu_draw_save_header(u8 *record, s32 x, s32 y, s32 slot)
{
    char text[64];
    /*
     * Location 0x35 advances the label by one. Byte 1 supplies the number and text begins
     * at +8.
     */
    s32 label = record[0] + (record[2] == 0x35);

    sprintf(text, s_format_color_space, s_label_colors[slot]);
    func_0004ef34(text, x, y);
    if (record[0] != 0xFF) {
        sprintf(text, s_format_string, record + 8);
        func_0004ef34(text, x, y);
        y += 16;
        sprintf(text, D_801A2C24, s_chapter_labels[label], record[1]);
        func_0004ef34(text, x, y);
        y += 16;
        /* Pass the stored hours halfword, minutes and seconds directly to the time format. */
        sprintf(text, D_801A2C34, *(u16 *)(record + 4), record[6], record[7]);
        func_0004ef34(text, x, y);
        y += 16;
    } else {
        func_0004ef34(D_801A2C44, x, y);
    }
    sprintf(text, s_format_color_space, s_label_colors[0]);
    func_0004ef34(text, x, y);
}

/* === Cursor and note text helpers === */

/* Use Pak byte 4 as the cursor cycle index. Offset 99 resets the index and draws at x. */
static void func_0007819c(s32 x, s32 y, u8 cycle) {
    Cycle712 t = D_801A2468;
    s32 k = 0;
    if (cycle) {
        k = t.v[D_8019780C[4]];
        D_8019780C[4]++;
        if (k == 99) {
            D_8019780C[4] = 0;
            k = 0;
        }
    }
    panel_draw_selection_cursor(x + k, y);
}

/*
 * Use tmp to expand every decoded @ in s to {T09}. The destination needs room for five
 * bytes per replacement and a terminator.
 */
static void func_0007828c(u8 *s, u8 *tmp) {
    s32 n;
    s32 i;
    s32 len;
    strcpy_0002c950((unsigned char *)tmp, (const unsigned char *)s);
    n = strlen((signed char *)s);
    len = 0;
    for (i = 0; i < n; i++) {
        if (tmp[i] == '@') {
            s[len] = '{';
            s[len + 1] = 'T';
            s[len + 2] = '0';
            s[len + 3] = '9';
            s[len + 4] = '}';
            len += 5;
        } else {
            s[len] = tmp[i];
            len++;
        }
    }
    s[len] = '\0';
}

/*
 * Filter n encoded bytes into dst and terminate. Keep zero and codes 0x0F through 0x41.
 * Substitute 0x0F for all other bytes.
 */
static void func_00078344(u8 *src, u8 *dst, s32 n) {
    u8 buf[1];
    s32 i;
    s32 len = 0;
    for (i = 0; i < n; i++) {
        u8 c = src[i];
        if (c == 0 || (u8)(c - 0xF) < 0x33) {
            dst[len] = c;
        } else {
            dst[len] = 0xF;
        }
        len++;
    }
    dst[len] = 0;
}
