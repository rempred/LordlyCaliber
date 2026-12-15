/*
 * Campaign name and birthday entry share the input decoder with the Controller Pak menu.
 * D_801951AC holds NameMenu. D_8019780C holds a separate PakMenu with two internal
 * summaries, sixteen directory records and four export row mappings. Each menu saves its
 * own return phases.
 *
 * For keyboard changes, keep the visible glyph pages, inserted byte table and mode specific
 * name lengths in sync. The birthday cutoff uses the converted date. For save format
 * changes, check both transfer directions, the 0x20 byte note prefix and the slot dependent
 * checks in the internal record.
 */

#include "common/bcopy.h"
#include "common/ob64_runtime_strings.h"
#include "common/types.h"
#include "game/army_org_list_cursor.h"
#include "game/boot_resource_dma.h"
#include "game/character_record.h"
#include "game/cold_boot_071280.h"
#include "game/combat_draw_commands.h"
#include "game/nu_cont_pak_file.h"
#include "game/panel_constructor.h"
#include "game/sound_channel.h"
#include "game/sound_channel_services.h"

typedef struct {
    u16 year;
    u8 month, day;
} CalendarDate;

typedef struct {
    u16 *text;
    s32 last_row;
} TextPage;

typedef struct {
    u8 key[10];
} TenKeys;

typedef struct {
    u8 key[6];
} SixKeys;

/* The halfwords beginning at +6 hold suspended phases. field1A is the depth. */
typedef struct {
    s16 phase;
    u8 timer;
    u8 flags;
    u8 frame;
    u8 pad5[21];
    s16 field1A;
    u16 glyph;
    u8 term1E;
    u8 pad1F[5];
    u8 *texture;
    u16 *glyph_list;
    u16 *field2C;
    u16 *page_text;
    /* Default, confirmation backup and editable text start at +0x34, +0x48 and +0x5C. */
    u8 default_name[20];
    u8 saved_name[20];
    u8 text[20]; /* 0x5C */
    u8 page;
    u8 pad71, field72;
    u8 field73;
    u8 tab;
    u8 caret;
    u8 length;
    u8 byte77, byte78, pad79[3];
    s32 first_row;
    s32 saved_row;
    s32 saved_column;
    s32 alpha;
    s8 step;
    u8 pad8D[3];
    s32 row;
    s32 visible_rows;
    s32 last_row;
    s32 column;
    s32 last_column;
    s32 fieldA4;
    CalendarDate date, adjusted;
} NameMenu;

/* One 32 byte directory record. The company code at +8 doubles as the occupancy test. */
typedef struct {
    u32 size;
    u8 pad04[4];
    u16 marker;
    u8 pad0A[17];
    u8 field1B;
    u8 pad1C[4];
} NoteRecord;

/* A 26 byte preview of a save. The Pak note reserves 32 bytes before the slot data. */
typedef struct {
    s16 words[13];
} NoteHeader;

typedef struct {
    s16 phase;
    u8 timer;
    u8 flags;
    u8 field04, pad05[21];
    s16 field1A;
    u8 *resource;
    u8 field20, pad21[3];
    s32 first_row;
    s32 alpha;
    s8 fade_step;
    u8 pad2D[3];
    s32 visible_rows;
    s32 row_count;
    s32 last_column;
    /*
     * mode belongs to outer phase 2. selected_note indexes the directory, slot selects an
     * internal save and selected_row indexes the four export choices.
     */
    s32 mode;
    s32 column;
    s32 selected_note;
    s32 slot;
    s32 field4C;
    s32 selected_row;
    NoteRecord records[16];
    NUContPakFile file;
    NoteHeader saves[2];
    u8 notes[16][sizeof(NoteHeader)];
    s32 status;
    u8 pad43C[13];
    u8 field449;
    u8 pad44A[6];
    s32 row_slots[4];
    Panel *panel460;
    Panel *panel464;
    Panel *panel468;
    Panel *panel46C;
    Panel *panel470;
    s32 field474, field478;
} PakMenu;

/* The two checks at note offsets 0x20 and 0x22 overlap the first words of the slot copy. */
typedef struct {
    NoteHeader rec;
    u8 pad1A[6];
    u16 sum0;
    u16 sum1;
} SaveHdr712;

enum { NAME_TEXT_OFFSET = 0x5C };

extern u8 *D_801951AC;
extern TextPage D_801A2C50[];
extern const u16 D_801A1B68[];
extern u16 D_80193BF8[];
extern u8 D_801936AB;
extern u8 D_801939D4;
extern u8 D_801939D1;
extern s8 D_80196A58[];
extern SoundChannel g_bgm_sound_channel;
extern u8 D_80196AE9;
extern s8 D_801A1B70[];
extern s8 D_801A1B78[];
extern s8 D_801A1B80[];
extern s8 D_801A1B88[];
extern s8 D_801A1B94[];
extern u8 D_801A1AF0[];
extern u8 D_801A1AFC[];
extern u8 D_801A1B08[];
extern u8 D_801A1B14[];
extern u8 D_801A1B20[];
extern u8 D_801A1B2C[];
extern u8 D_801A1B38[];
extern u8 D_801A1B44[];
extern u8 D_801A1B50[];
extern u8 D_801A1B5C[];

static u8 D_801A18C0[16] = { 0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31, 0, 0, 0 };

/*
 * Grid presses store a byte from this table. The panel displays a separate grid of
 * halfwords.
 */
static u8 *D_801A18D0[] = {
    D_801A1B5C, D_801A1B50, D_801A1B44, D_801A1B38,
    D_801A1B2C, D_801A1B20, D_801A1B14, D_801A1B08,
    D_801A1AFC, D_801A1AF0, D_801A1AF0, D_801A1AF0,
    D_801A1AF0
};
/* The three mode 3 strings and two mode 1 strings have different comparison rules. */
static s8 *D_801A1904[] = { D_801A1B80, D_801A1B78, D_801A1B70 };
static s8 *D_801A1910[] = { D_801A1B94, D_801A1B88 };
extern SoundChannel D_800EB240;
extern u8 D_80196A72[];
static const u8 D_801A1918[24] = "Reset Control Deck.";
extern s8 D_80193A78[];
extern const TenKeys D_801A1BA0;
extern const SixKeys D_801A1BAC;
extern u8 *D_8019780C;
extern u8 D_801A1DB8[];
extern u8 D_801A1DBC[];
extern signed char D_801A2464[];

void *__builtin_memcpy(void *, const void *, u32);
void func_00051cc0(void);
void *resource_alloc(u32);
void *resource_load_decompressed(u32);
s32 strlen(const s8 *);
void calendar_gregorian_to_game_date(CalendarDate *);
void func_0003fd74(SoundChannel *, s32);
s32 memcmp_0002cc90(void *, void *, s32);
s32 story_event_read_masked_rom_word(s32);
void func_0005c090(s32, s32);
void func_00019e10(void);
void *resource_free(void *);
void func_0004ef18(void);
void panel_destroy_all(void);
void func_00054d64(s32, u16, s16, s16, s16, s16);
void func_00054e24(s32, u16, s16, s16, s16, s16, s16, s16, s16, s16);
Panel *func_00054f10(void *, u16, s16, s16, s16, s16, s16, s16, s16, s16);
void boot_resource_probe_finalize(s32);
void func_0001aaa0(void);
void func_0001aac0(void);
void func_0001b070(NUContPakFile *);
void *boot_resource_probe_dispatch_result_build(s32 k);
void func_0001b2e0(struct NUContPakFile *file, unsigned char *noteName, unsigned char *extName);
void func_0001afd0(NUContPakFile *, u32);
void func_0001b240(u8 *, u8 *);
void func_0001b320(NUContPakFile *, void *);
void func_0001b290(NUContPakFile *, int, int, u8 *, u32);
s32 func_0001b030(struct NUContPakFile *);
u32 func_00005EC4(const u8 *bytes, u32 count);
u16 func_00005F60(const u8 *bytes, u16 count);

static void func_00072f10(unsigned short value);
static void func_00072f3c(void);
static void func_000740e4(unsigned short value);
static void func_00074110(void);
static void func_00074374(void);
static void func_000744c0(void);
s32 save_menu_pak_note_matches_codes(s32 i, void *a, void *b);
static s32 func_00074634(s32 i);
static s32 func_00074664(s32 k);
static void func_00074728(void *state);
static void func_00074738(void *state);
static s32 func_00074f90(void);

#define NAME_MENU ((NameMenu *)D_801951AC)
#define PAK_MENU ((PakMenu *)D_8019780C)
#define PAK_FILE (&PAK_MENU->file)
#define PAK_STATUS (PAK_MENU->status)
/* The internal slot begins at 0x10 or 0x1860. Its byte offset also seeds both checks. */
#define SAVE_OFFSET(state) (*(s32 *)((state) + 0x48) * 0x1850 + 16)
#define SAVE_SLOT (PAK_MENU->slot)
#define NOTE_SIZE(note) (PAK_MENU->records[(note)].size)
#define NOTES (PAK_MENU->records)

/* === Keyboard pages and initial values === */

/*
 * Find one based page n in the halfword stream at p. A zero separates pages and 0x8197 ends
 * the search. Return the fallback at field2C on exhaustion.
 */
u16 *campaign_find_text_page(u16 *p, s32 n) {
    u16 c = *p;
    u8 k = n - 1;
    while (c != 0x8197) {
        if (c == 0) {
            p++;
            k--;
        }
        if (k == 0) {
            return p;
        }
        p++;
        c = *p;
    }
    return NAME_MENU->field2C;
}

/* Return the word after the first matching key or the text at glyph_list + 1 on a miss. */
u16 *campaign_find_glyph_text(u16 key) {
    u16 *p = NAME_MENU->glyph_list;
    u16 c = *p;
    while (c != 0x8197) {
        if (c == 0) {
            p++;
        }
        if (*p == key) {
            return p + 1;
        }
        p++;
        c = *p;
    }
    return NAME_MENU->glyph_list + 1;
}

/*
 * Walk the page separators during initialization using a byte countdown from page minus
 * one.
 */
static inline u16 *page_text(u16 *cursor, s32 page)
{
    u16 code = *cursor;
    u8 remaining = page - 1;
    while (code != 0x8197) {
        if (code == 0) {
            cursor++;
            remaining--;
        }
        if (remaining == 0) {
            return cursor;
        }
        code = *++cursor;
    }
    return NAME_MENU->field2C;
}

/*
 * Initialize the five row keyboard at page index 2 with the last header command selected.
 * D_801939D1 chooses campaign text (0), a character name (1 or 3) or date entry (2).
 */
void campaign_init_name_and_date_entry(void)
{
    s32 i, padding;

    func_00051cc0();
    D_801951AC = resource_alloc(0xB0);
    {
        NameMenu *menu = NAME_MENU;
        menu->phase = 0;
        menu->field1A = 0;
    }
    NAME_MENU->texture = resource_load_decompressed(0x01DEDD82);
    NAME_MENU->glyph_list = resource_load_decompressed(0x01E355F4);
    NAME_MENU->field2C = resource_load_decompressed(0x01E382D2);
    NAME_MENU->page_text = resource_load_decompressed(0x01E399EC);
    /* Each row holds ten halfwords. Page index 2 overrides the computed final row with 8. */
    for (i = 0; i < 6; i++) {
        D_801A2C50[i].text = page_text(NAME_MENU->page_text, i + 1);
        D_801A2C50[i].last_row = (u32)strlen((s8 *)D_801A2C50[i].text) / 20 - 1;
    }
    D_801A2C50[2].last_row = 8;
    NAME_MENU->page = 2;
    NAME_MENU->field72 = NAME_MENU->field73 = 0;
    NAME_MENU->tab = 0;
    {
        NameMenu *state = NAME_MENU;
        state->first_row = 0;
        state->visible_rows = 5;
        state->last_row = D_801A2C50[state->page].last_row;
        state->length = 11;
    }
    {
        NameMenu *state = NAME_MENU;
        state->byte78 = state->byte77 = 1;
        /*
         * Row negative one selects six header commands. The character grid has ten columns.
         */
        state->row = -1;
        state->last_column = state->column = 5;
    }
    NAME_MENU->frame = 0;
    NAME_MENU->caret = 0;
    {
        NameMenu *state = NAME_MENU;
        state->step = -8;
        state->fieldA4 = 0;
    }
    /* Start at alpha 247. The fade panel applies the signed step on each draw. */
    *(s32 *)(D_801951AC + 0x88) = 255 + NAME_MENU->step;
    switch (D_801939D1) {
    case 0:
        /*
         * Campaign text allows twelve editable bytes. Character names keep the initial
         * eleven.
         */
        NAME_MENU->length = 12;
        strcpy_0002c950((unsigned char *)(NAME_MENU->text), (const unsigned char *)D_80196A58);
        bcopy(D_80196A58, NAME_MENU->default_name, NAME_MENU->length + 1);
        break;
    case 1:
        /*
         * This mode can force player record 1 and seed seven bytes before loading its name.
         */
        if (!D_801936AB) {
            D_801939D4 = 1;
            __builtin_memcpy(D_80193BF8, D_801A1B68, 7);
        }
        /* Fall through to the selected character. */
    case 3:
        /*
         * Read 17 bytes but keep only the editable length plus its terminator as the
         * default.
         */
        bcopy(g_player_character_records[D_801939D4].record.name, NAME_MENU->text, 17);
        bcopy(NAME_MENU->text, NAME_MENU->default_name, NAME_MENU->length + 1);
        break;
    case 2:
        /*
         * Start at month 7, day 25 with the day tens selected. This branch assigns no
         * source year.
         */
        NAME_MENU->date.month = 7;
        NAME_MENU->date.day = 25;
        bcopy(&NAME_MENU->date, &NAME_MENU->adjusted, 4);
        calendar_gregorian_to_game_date(&NAME_MENU->adjusted);
        NAME_MENU->caret = 1;
        NAME_MENU->phase = 10;
        break;
    }
    /*
     * Fill from the first zero to the edit limit with spaces and keep a terminator beyond
     * it.
     */
    padding = 0;
    for (i = 0; i < NAME_MENU->length; i++) {
        padding += NAME_MENU->text[i] == 0;
        if (padding) {
            NAME_MENU->text[i] = ' ';
        }
    }
    NAME_MENU->text[NAME_MENU->length] = 0;
}

/* === Name normalization and exit selection === */

/*
 * Trim trailing spaces from the fixed width field. Restore the default if the first byte is
 * then zero. Otherwise remove leading spaces while preserving internal ones.
 */
static inline void trim_name(s32 length, u8 *text)
{
    s8 buffer[24];
    s32 seen, i;
    u8 *start;
    bzero(buffer, sizeof(buffer));
    seen = 0;
    /* The separate end tests keep the backwards scan indexed in KMC. */
    i = length - 1;
    if (i >= 0) {
        for (;;) {
            u8 *at = text + i;
            if (!seen && *at == ' ') {
                *at = 0;
                if (--i >= 0) {
                    continue;
                }
                break;
            }
            seen++;
            if (--i < 0) {
                break;
            }
        }
    }
    if (text[0] == 0) {
        bcopy(NAME_MENU->default_name, text, length + 1);
    } else {
        u8 *cursor = text;
        start = text;
        seen = 0;
        for (i = 0; i < length; i++, cursor++) {
            if (seen == 0 && *cursor != ' ') {
                start = cursor;
                seen = 1;
            }
        }
        /*
         * Copy through a temporary buffer so the shortened string can start at text byte
         * zero.
         */
        strcpy_0002c950((unsigned char *)buffer, (const unsigned char *)start);
        strcpy_0002c950((unsigned char *)(NAME_MENU->text), (const unsigned char *)buffer);
    }
    text[length] = 0;
}

/*
 * Return 1 normally. Only mode 1 with D_801936AB clear compares the first eight bytes
 * against two table strings. The first match returns 2 and the second returns 3.
 */
static inline s32 select_exit(void)
{
    s32 i, found, selection;
    selection = 1;
    if (D_801939D1 == 1 && D_801936AB == 0) {
        found = 0;
        for (i = 0; i < 2; i++) {
            if (!memcmp_0002cc90(D_801A1910[i], NAME_MENU->text, 8)) {
                found++;
                break;
            }
        }
        if (found) {
            selection = i + 2;
        }
    }
    return selection;
}

/*
 * Commit the trimmed name to its mode specific destination. Mode 2 has already stored its
 * date. Return 1 or 2 after cleanup, or keep the menu alive in phase 101 and return zero
 * for selection 3.
 */
s32 campaign_finish_name_and_date_entry(void)
{
    s32 selection;
    NAME_MENU->text[NAME_MENU->length] = 0;
    trim_name(NAME_MENU->length, NAME_MENU->text);
    switch (D_801939D1) {
    case 0:
        bcopy(NAME_MENU->text, D_80196A58, NAME_MENU->length + 1);
        break;
    case 1:
    case 3:
        bcopy(NAME_MENU->text, g_player_character_records[D_801939D4].record.name, NAME_MENU->length + 1);
        break;
    case 2:
        break;
    }
    /*
     * The masked ROM test gates a separate set of mode 3 comparisons. These include the
     * terminating zero, unlike the fixed eight byte exit test.
     */
    if (story_event_read_masked_rom_word(0x20)) {
        s32 option, i, found;
        option = 0;
        if (D_801939D1 == 3) {
            found = 0;
            for (i = 0; i < 3; i++) {
                if (!memcmp_0002cc90(D_801A1904[i], NAME_MENU->text, strlen(D_801A1904[i]) + 1)) {
                    found++;
                    break;
                }
            }
            if (found) {
                option = i + 1;
            }
        }

        /*
         * func_0005c090 updates bits in D_80197168. The second match sets D_80196AE9 as
         * well. The third clears the three bits but leaves that byte alone.
         */
        if (option) {
            switch (option) {
            case 1:
                func_0005c090(0x1C, 1);
                func_0005c090(0x1F, 1);
                func_0005c090(0x20, 1);
                break;
            case 2:
                func_0005c090(0x1C, 1);
                D_80196AE9 = 1;
                break;
            case 3:
                func_0005c090(0x1C, 0);
                func_0005c090(0x1F, 0);
                func_0005c090(0x20, 0);
                break;
            }
        }
    }
    selection = select_exit();
    if (selection == 3) {
        NAME_MENU->phase = 101;
        selection = 0;
    } else {
        if (selection != 1) {
            func_0003fd74(&g_bgm_sound_channel, 1);
        }
        func_00019e10();
        resource_free(NAME_MENU->page_text);
        resource_free(NAME_MENU->field2C);
        resource_free(NAME_MENU->glyph_list);
        resource_free(NAME_MENU->texture);
        resource_free(D_801951AC);
        D_801951AC = 0;
    }
    return selection;
}

/* Draw background source 0 and the panels only while the name or date phase is positive. */
void campaign_draw_name_and_date_entry(s32 frame_word) {
    if (NAME_MENU && NAME_MENU->phase > 0) {
        u32 sync = 0xE7000000;
        u32 cycle = 0xE3000A01;

        COMBAT_DRAW_PAIR(sync, 0);
        COMBAT_DRAW_PAIR(sync, 0);
        COMBAT_DRAW_PAIR(cycle, 0x200000);
        COMBAT_DRAW_PAIR(sync, 0);
        COMBAT_DRAW_PAIR(0xE3001001, 0);
        COMBAT_DRAW_PAIR(0xE3000C00, 0);
        COMBAT_DRAW_PAIR(0xE3001201, 0);
        COMBAT_DRAW_PAIR(0xE200001C, 0);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
        COMBAT_DRAW_PAIR(sync, 0);
        func_0004ef18();
        COMBAT_DRAW_PAIR(0xD7000000, 0x80008000);
        COMBAT_DRAW_PAIR(sync, 0);
        COMBAT_DRAW_PAIR(sync, 0);
        COMBAT_DRAW_PAIR(cycle, 0);
        COMBAT_DRAW_PAIR(sync, 0);
        campaign_draw_name_and_pak_background(0);
        panel_list_draw();
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* === Shared input and keyboard help === */

/*
 * Return the first matching action or negative one. Directions 2 to 5 take priority over
 * confirm 0, cancel 1 and help 6. The remaining masks produce actions 7 through 11.
 */
s16 campaign_read_name_and_pak_input(void) {
    u16 *p = &D_800E8700;
    s16 r = -1;
    if (*p & 0x800) {
        r = 2;
    } else if (*p & 0x400) {
        r = 3;
    } else if (*p & 0x200) {
        r = 4;
    } else if (*p & 0x100) {
        r = 5;
    } else if (D_800E8100 & 0x8000) {
        r = 0;
    } else if (D_800E8100 & 0x4000) {
        r = 1;
    } else if (D_800E8100 & 0x1000) {
        r = 6;
    } else if (*p & 0x20) {
        r = 7;
    } else if (*p & 0x10) {
        r = 8;
    } else if (*p & 0x2000) {
        r = 9;
    } else if (*p & 2) {
        r = 10;
    } else if (*p & 1) {
        r = 11;
    }
    return r;
}

/*
 * Look up the text following glyph for the extra keyboard page, falling back to the first
 * entry.
 */
static inline u16 *find_glyph_page(u16 *cursor, u16 glyph)
{
    u16 code = *cursor;
    while (code != 0x8197) {
        if (code == 0) {
            cursor++;
        }
        if (*cursor == glyph) {
            return cursor + 1;
        }
        code = *++cursor;
    }
    return NAME_MENU->glyph_list + 1;
}

/* Choose the low help key from a positive header column, tab 1's offset or the default 6. */
static inline s32 selected_help_index(void)
{
    s32 value = NAME_MENU->column;
    if (value > 0 && NAME_MENU->row == -1) {
        return value;
    }
    if (NAME_MENU->tab == 1) {
        return NAME_MENU->field73 + 7;
    }
    return 6;
}

/* === Name and birthday update === */

/*
 * Dispatch one name or date phase. Return zero during editing and panel waits. After the
 * outgoing fade, forward the completion code from campaign_finish_name_and_date_entry.
 */
s32 campaign_update_name_and_date_entry(void)
{
    u8 *position;
    s32 text_offset;
    s32 result = 0;
    s32 previous_row, previous_column, was_on_first_header, sound, index, selection, active_panels;
    s32 value;
    u8 mapped_column;
    s32 help_id;
    u8 page;
    u16 *cells;
    s32 glyph_row;
    Panel *panel;
    if (!D_801951AC) {
        return 0;
    }
    switch (NAME_MENU->phase) {
    case 0:
        panel_create(0x400, 0, campaign_draw_name_keyboard, 30, 80, 290, 224);
        panel_create(3, 0, campaign_draw_name_and_caret, 92, 40, 228, 64);
        panel_create(5, 3, campaign_draw_name_and_date_fade, 0, 0, 319, 239);
        NAME_MENU->flags = 1;
        NAME_MENU->phase++;
        break;
    case 1:
        if (!NAME_MENU->step) {
            NAME_MENU->phase++;
        }
        break;
    /* === Keyboard commands and character entry === */
    case 2:
        was_on_first_header = 0;
        if (NAME_MENU->row == -1) {
            was_on_first_header = NAME_MENU->column == 0;
        }
        previous_row = NAME_MENU->row;
        previous_column = NAME_MENU->column;
        /*
         * This switch adds one to the action. Case 1 confirms. Cancel falls into the idle
         * group.
         */
        switch ((s16)(campaign_read_name_and_pak_input() + 1)) {
        case 0:
        case 2:
        case 8:
        case 9:
        case 10:
            break;
        case 1:
            sound = 1;
            if (NAME_MENU->fieldA4 != 0) {
                break;
            }
            if (NAME_MENU->row < 0) {
                /*
                 * Header columns 0 and 1 move the caret within the editable cells. Column 5
                 * submits.
                 */
                switch (NAME_MENU->column) {
                case 0:
                    sound = 2;
                    if (NAME_MENU->caret > 0) {
                        NAME_MENU->caret--;
                    } else {
                        sound = 0;
                    }
                    break;
                case 1:
                    sound = 2;
                    if (NAME_MENU->caret < NAME_MENU->length - 1) {
                        NAME_MENU->caret++;
                    } else {
                        sound = 0;
                    }
                    break;
                case 2:
                    /*
                     * Insert a space by shifting right from the end. The last editable byte
                     * drops out.
                     */
                    for (index = NAME_MENU->length - 1; index > NAME_MENU->caret; index--) {
                        text_offset = index + NAME_TEXT_OFFSET;
                        position = D_801951AC + text_offset;
                        *position = position[-1];
                    }
                    NAME_MENU->text[NAME_MENU->caret] = ' ';
                    break;
                case 3:
                    /*
                     * Back up one position before deleting. At the first cell this command
                     * does nothing.
                     */
                    if (NAME_MENU->caret > 0) {
                        NAME_MENU->caret--;
                        for (index = NAME_MENU->caret; index < NAME_MENU->length - 1; index++) {
                            text_offset = index + NAME_TEXT_OFFSET;
                            position = D_801951AC + text_offset;
                            *position = position[1];
                        }
                        NAME_MENU->text[NAME_MENU->length - 1] = ' ';
                    }
                    break;
                case 4:
                    /*
                     * Delete at the caret without moving it. Both deletion paths pad the
                     * last cell.
                     */
                    for (index = NAME_MENU->caret; index < NAME_MENU->length - 1; index++) {
                        text_offset = index + NAME_TEXT_OFFSET;
                        position = D_801951AC + text_offset;
                        *position = position[1];
                    }
                    NAME_MENU->text[NAME_MENU->length - 1] = ' ';
                    break;
                case 5:
                    func_00072f10(90);
                    break;
                }
                if (sound == 2) {
                    func_0003fb94(&D_800EB240, 2);
                } else if (sound == 1) {
                    func_0003fb94(&D_800EB240, 6);
                }
            } else {
                func_0003fb94(&D_800EB240, 6);
                if (NAME_MENU->tab == 2) {
                    page = 6;
                } else {
                    page = NAME_MENU->page;
                }
                glyph_row = NAME_MENU->row;
                cells = D_801A2C50[page].text + glyph_row * 10;
                {
                    NameMenu *keyboard = NAME_MENU;
                    NameMenu *dest;
                    s32 mode = NAME_MENU->tab;
                    /*
                     * Tab 1 saves the grid position and uses the selected glyph to populate
                     * page 6 for tab 2.
                     */
                    if (mode == 1) {
                        keyboard->saved_row = glyph_row;
                        keyboard->tab++;
                        keyboard->saved_column = keyboard->column;
                        dest = NAME_MENU;
                        dest->term1E = 0;
                        dest->glyph = cells[NAME_MENU->column];
                        NAME_MENU->column = 0;
                        NAME_MENU->row = 0;
                        D_801A2C50[6].text = find_glyph_page(NAME_MENU->glyph_list, dest->glyph);
                        D_801A2C50[6].last_row = (u32)strlen((s8 *)D_801A2C50[6].text) / 20 - 1;
                        NAME_MENU->last_row = D_801A2C50[6].last_row;
                    } else {
                        /*
                         * Ordinary entry overwrites one byte. The last cell remains
                         * selected for replacement.
                         */
                        NAME_MENU->text[NAME_MENU->caret] = D_801A18D0[NAME_MENU->row][NAME_MENU->column];
                        if (NAME_MENU->caret < NAME_MENU->length - 1) {
                            NAME_MENU->caret++;
                        }
                    }
                }
            }
            break;
        case 3:
            /*
             * Vertical movement scrolls without wrapping. Crossing the header changes the
             * column range and translates the selection through a lookup table.
             */
            if (NAME_MENU->row >= 0) {
                if (--NAME_MENU->row >= 0) {
                    if (NAME_MENU->row < NAME_MENU->first_row) {
                        NAME_MENU->first_row = NAME_MENU->row;
                    }
                    if (NAME_MENU->row >= 0) {
                        break;
                    }
                }
                {
                    TenKeys keys = D_801A1BA0;
                    mapped_column = keys.key[NAME_MENU->column];
                    NAME_MENU->column = mapped_column;
                    NAME_MENU->last_column = 5;
                }
            }
            break;
        case 4:
            if (NAME_MENU->row < NAME_MENU->last_row) {
                if (++NAME_MENU->row == NAME_MENU->first_row + NAME_MENU->visible_rows) {
                    NAME_MENU->first_row++;
                }
                if (NAME_MENU->row == 0) {
                    /* Map the six header positions back into the ten grid columns. */
                    SixKeys keys = D_801A1BAC;
                    if (NAME_MENU->row != NAME_MENU->first_row) {
                        NAME_MENU->row = NAME_MENU->first_row;
                    }
                    mapped_column = keys.key[NAME_MENU->column];
                    NAME_MENU->column = mapped_column;
                    NAME_MENU->last_column = 9;
                }
            }
            break;
        case 5:
            /* Horizontal movement wraps within the current row width. */
            if (NAME_MENU->column != 0) {
                NAME_MENU->column--;
            } else {
                NAME_MENU->column = NAME_MENU->last_column;
            }
            break;
        case 6:
            if (NAME_MENU->column < NAME_MENU->last_column) {
                NAME_MENU->column++;
            } else {
                NAME_MENU->column = 0;
            }
            break;
        case 7:
            help_id = selected_help_index() | 0x38000;
            func_0003fb94(&D_800EB240, 16);
            func_00054e24(help_id, 1, 152, 172, 168, 188, 36, 160, 284, 200);
            panel_find_by_id(0x101)->content->field5F4 = 2;
            func_00072f10(80);
            break;
        case 11:
            /* Actions 10 and 11 move the text caret independently of the grid selection. */
            if (NAME_MENU->caret > 0) {
                func_0003fb94(&D_800EB240, 2);
                NAME_MENU->caret--;
            }
            break;
        case 12:
            if (NAME_MENU->caret < NAME_MENU->length - 1) {
                func_0003fb94(&D_800EB240, 2);
                NAME_MENU->caret++;
            }
            break;
        }
        if (result == 0 &&
            (previous_row != NAME_MENU->row ||
             previous_column != NAME_MENU->column)) {
            /* Retail clears this flag on both paths before playing the move sound. */
            s32 suppress_move_sound = was_on_first_header;
            if (was_on_first_header) {
                suppress_move_sound = 0;
            }
            if (!suppress_move_sound) {
                func_0003fb94(&D_800EB240, 2);
            }
        }
        break;
    /* === Birthday input and converted preview === */
    case 10:
        /* The two panels display different dates. Date entry advances directly to input. */
        panel_create(3, 0, campaign_draw_converted_date_panel, 104, 100, 208, 132);
        panel_create(3, 0, campaign_draw_date_input_panel, 112, 80, 200, 104);
        panel_create(5, 3, campaign_draw_name_and_date_fade, 0, 0, 319, 239);
        NAME_MENU->phase++;
        break;
    case 11:
        switch (campaign_read_name_and_pak_input()) {
        case 0:
            func_0003fb94(&D_800EB240, 0);
            /*
             * Apply the year cutoff to the converted preview. Through month 4 day 1 use
             * year 234. Starting at month 4 day 2 use year 233.
             */
            NAME_MENU->adjusted.year = 233;
            if (NAME_MENU->adjusted.month < 4 || (NAME_MENU->adjusted.month == 4 && NAME_MENU->adjusted.day < 2)) {
                NAME_MENU->adjusted.year = 234;
            }
            /*
             * Save the four bytes before rebuilding the preview. Story reads 0xF1 through
             * 0xF3 use this date. For IDs below 0x54, cutscene_panel_calculate_subject_age
             * uses it to compare birthdays.
             */
            bcopy(&NAME_MENU->adjusted, D_80196A72, 4);
            NAME_MENU->phase = 99;
            break;
        case 2:
            /*
             * Caret 0 edits month, 1 edits day by tens and 2 edits day by units. Months
             * clamp to 1 through 12 and shorter months clip the existing day.
             */
            if (NAME_MENU->caret == 0) {
                value = NAME_MENU->date.month;
                value++;
                if (value >= 13) {
                    value = 12;
                } else {
                    func_0003fb94(&D_800EB240, 6);
                }
                NAME_MENU->date.month = value;
                if (NAME_MENU->date.day > D_801A18C0[NAME_MENU->date.month]) {
                    NAME_MENU->date.day = D_801A18C0[NAME_MENU->date.month];
                }
            } else {
                value = NAME_MENU->date.day;
                if (NAME_MENU->caret == 2) {
                    value++;
                } else {
                    value += 10;
                }
                /* Clamp the whole day to the month's limit even when stepping by ten. */
                if (value > D_801A18C0[NAME_MENU->date.month]) {
                    value = D_801A18C0[NAME_MENU->date.month];
                } else {
                    func_0003fb94(&D_800EB240, 6);
                }
                NAME_MENU->date.day = value;
            }
            break;
        case 3:
            if (NAME_MENU->caret == 0) {
                value = NAME_MENU->date.month;
                value--;
                if (value <= 0) {
                    value = 1;
                } else {
                    func_0003fb94(&D_800EB240, 6);
                }
                NAME_MENU->date.month = value;
                if (NAME_MENU->date.day > D_801A18C0[NAME_MENU->date.month]) {
                    NAME_MENU->date.day = D_801A18C0[NAME_MENU->date.month];
                }
            } else {
                value = NAME_MENU->date.day;
                if (NAME_MENU->caret == 2) {
                    value--;
                } else {
                    value -= 10;
                }
                if (value <= 0) {
                    value = 1;
                } else {
                    func_0003fb94(&D_800EB240, 6);
                }
                NAME_MENU->date.day = value;
            }
            break;
        case 5:
            /*
             * Only the caret wraps. The byte value 255 below is the result of stepping left
             * from zero.
             */
            NAME_MENU->caret = (NAME_MENU->caret + 1) % 3;
            func_0003fb94(&D_800EB240, 2);
            break;
        case 4:
            NAME_MENU->caret--;
            if (NAME_MENU->caret == 255) {
                NAME_MENU->caret = 2;
            }
            func_0003fb94(&D_800EB240, 2);
            break;
        }
        /*
         * Rebuild the preview even after confirmation. The conversion preserves the day of
         * the year, accounting for a leap day in Gregorian February and game month 3.
         */
        bcopy(&NAME_MENU->date, &NAME_MENU->adjusted, 4);
        calendar_gregorian_to_game_date(&NAME_MENU->adjusted);
        break;
    /* === Panel waits and name confirmation === */
    case 80:
        /* Resume at 81 after the transition wait, then wait for panel 0x101 to disappear. */
        NAME_MENU->phase++;
        func_00072f10(88);
        break;
    case 81:
        if (!panel_find_by_id(0x101)) {
            func_00072f3c();
        }
        break;
    case 87:
        active_panels = 0;
        panel = panel_find_by_id(0x106);
        if (panel) {
            active_panels = ((u16)panel->field28) != 0;
        }
        if (!active_panels) {
            func_00072f3c();
        }
        break;
    case 88:
        active_panels = 0;
        panel = panel_find_by_id(0x101);
        if (panel) {
            active_panels = ((u16)panel->field28) != 0;
        }
        panel = panel_find_by_id(0x2000);
        if (panel) {
            active_panels += ((u16)panel->field28) != 0;
        }
        panel = panel_find_by_id(0x2001);
        if (panel) {
            active_panels += ((u16)panel->field28) != 0;
        }
        if (!active_panels) {
            func_00072f3c();
        }
        break;
    case 89:
        panel = panel_list_get_tail();
        if (!panel || *(u16 *)&panel->field28 == 0) {
            func_00072f3c();
        }
        break;
    case 90:
        /*
         * Keep the padded edit buffer for rejection. Only the trimmed version goes to the
         * prompt.
         */
        bcopy(NAME_MENU->text, NAME_MENU->saved_name, NAME_MENU->length + 1);
        trim_name(NAME_MENU->length, NAME_MENU->text);
        strcpy_0002c950((unsigned char *)D_80193A78, (const unsigned char *)NAME_MENU->text);
        selection = select_exit();
        /* Selection 3 takes two prompts. Selection 2 and the ordinary name share phase 91. */
        if (selection == 3) {
            func_00054d64(0x10088, 1, 56, 130, 264, 170);
            NAME_MENU->phase = 92;
        } else if (selection == 2) {
            func_00054d64(0x10089, 1, 56, 130, 264, 170);
            NAME_MENU->phase++;
        } else {
            func_00054d64(0x10001, 1, 56, 130, 264, 170);
            NAME_MENU->phase++;
        }
        break;
    case 91:
        /*
         * Negative one waits, answer 1 restores the backup and any other completed answer
         * starts the 30 tick delay.
         */
        if ((s32)g_panel_list->fieldD4 != -1) {
            if (g_panel_list->fieldD4 == 1) {
                bcopy(NAME_MENU->saved_name, NAME_MENU->text, NAME_MENU->length + 1);
                func_00072f3c();
            } else {
                NAME_MENU->timer = 30;
                NAME_MENU->phase = 98;
            }
        }
        break;
    case 92:
        if ((s32)g_panel_list->fieldD4 != -1) {
            /*
             * Rejecting either special prompt places the cursor back on the final header
             * command.
             */
            if (g_panel_list->fieldD4 == 1) {
                bcopy(NAME_MENU->saved_name, NAME_MENU->text, NAME_MENU->length + 1);
                NAME_MENU->row = -1;
                NAME_MENU->column = 5;
                func_00072f3c();
            } else {
                NAME_MENU->phase = 93;
                func_00054d64(0x1008A, 1, 56, 130, 264, 170);
            }
        }
        break;
    case 93:
        if ((s32)g_panel_list->fieldD4 != -1) {
            if (g_panel_list->fieldD4 == 1) {
                bcopy(NAME_MENU->saved_name, NAME_MENU->text, NAME_MENU->length + 1);
                NAME_MENU->row = -1;
                NAME_MENU->column = 5;
                func_00072f3c();
                func_00072f10(89);
            } else {
                NAME_MENU->timer = 30;
                NAME_MENU->phase = 98;
            }
        }
        break;

    case 98:
        if (NAME_MENU->timer) {
            NAME_MENU->timer--;
        } else {
            NAME_MENU->phase++;
        }
        break;
    case 99:
        /*
         * Date confirmation enters here directly. Name confirmation first counts down in
         * phase 98.
         */
        NAME_MENU->step = 8;
        NAME_MENU->alpha = NAME_MENU->step;
        NAME_MENU->phase++;
        break;
    case 100:
        if (NAME_MENU->alpha >= 255) {
            panel_destroy_all();
            NAME_MENU->phase = -1;
            result = campaign_finish_name_and_date_entry();
        }
        break;
    case 101:
        /*
         * Show the reset message and finalize records 0, 1, 15 and 14 in order. The next
         * phase, 102, has no case in this switch.
         */
        func_00054f10((void *)D_801A1918, 5, 156, 116, 164, 124, 80, 106, 240, 134);
        for (index = 0; index < 2; index++) {
            boot_resource_probe_finalize(index);
        }
        boot_resource_probe_finalize(15);
        boot_resource_probe_finalize(14);
        NAME_MENU->phase++;
        break;
    }
    return result;
}

/*
 * Save the current phase at +6 plus twice the depth, then enter value. Depth lives at
 * +0x1A.
 */
static void func_00072f10(unsigned short value) {
    unsigned char *state = D_801951AC;
    unsigned short depth = *(unsigned short *)(state + 0x1A);

    *(unsigned short *)(state + 0x1A) = depth + 1;
    ((unsigned short *)(state + 6))[depth] = *(unsigned short *)state;
    *(unsigned short *)state = value;
}

/* Pop a saved name or date phase. The caller must have pushed one first. */
static void func_00072f3c(void) {
    unsigned char *state = D_801951AC;
    unsigned short depth = *(unsigned short *)(state + 0x1A) - 1;

    *(unsigned short *)(state + 0x1A) = depth;
    *(unsigned short *)state = ((unsigned short *)(state + 6))[depth];
}

/* === Controller Pak menu === */

/* Draw background source 1 and the Pak panels only while the outer phase is positive. */
void save_menu_draw_pak_menu(s32 frame_word) {
    if (PAK_MENU && PAK_MENU->phase > 0) {
        u32 sync = 0xE7000000;
        u32 cycle = 0xE3000A01;

        COMBAT_DRAW_PAIR(sync, 0);
        COMBAT_DRAW_PAIR(sync, 0);
        COMBAT_DRAW_PAIR(cycle, 0x200000);
        COMBAT_DRAW_PAIR(sync, 0);
        COMBAT_DRAW_PAIR(0xE3001001, 0);
        COMBAT_DRAW_PAIR(0xE3000C00, 0);
        COMBAT_DRAW_PAIR(0xE3001201, 0);
        COMBAT_DRAW_PAIR(0xE200001C, 0);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
        COMBAT_DRAW_PAIR(sync, 0);
        func_0004ef18();
        COMBAT_DRAW_PAIR(0xD7000000, 0x80008000);
        COMBAT_DRAW_PAIR(sync, 0);
        COMBAT_DRAW_PAIR(sync, 0);
        COMBAT_DRAW_PAIR(cycle, 0);
        COMBAT_DRAW_PAIR(sync, 0);
        campaign_draw_name_and_pak_background(1);
        panel_list_draw();
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Run one Pak menu update. Outer phases handle panel lifetime and fades. Phase 2 interprets
 * the operation mode. Return 1 only after exit frees the menu, otherwise return zero.
 */
s32 save_menu_update_pak_menu(void)
{
    s32 completed = 0;
    s32 old_note, old_column, old_row, old_slot;
    u8 timer;
    Panel *panel;
    s32 active_panels;

    if (D_8019780C == 0) {
        return 0;
    }
    switch (PAK_MENU->phase) {
    case 0x0:
        panel_create(0x400U, 0U, save_menu_draw_pak_directory, 0x1E, 0x22, 0x122, 0x94);
        panel_create(3U, 0U, save_menu_draw_pak_heading, 0x5C, 0xE, 0xE4, 0x1C);
        /*
         * The five stored panel pointers control the note preview, two slots, message and
         * recovery choices in that order.
         */
        PAK_MENU->panel460 = panel_create(0x401U, 0U, save_menu_draw_pak_note_preview, 0x60, 0x98, 0xE0, 0xDE);
        PAK_MENU->panel464 = panel_create(0x402U, 0U, save_menu_draw_first_slot_panel, 0x28, 0x98, 0x96, 0xDE);
        PAK_MENU->panel468 = panel_create(0x403U, 0U, save_menu_draw_second_slot_panel, 0xAA, 0x98, 0x118, 0xDE);
        PAK_MENU->panel46C = panel_create(3U, 0U, save_menu_draw_pak_message, 0x1E, 0xA0, 0x122, 0xC0);
        PAK_MENU->panel470 = panel_create(3U, 0U, save_menu_draw_pak_recovery_choices, 0x1E, 0x88, 0x122, 0xC8);
        func_00074738(PAK_MENU->panel464);
        func_00074738(PAK_MENU->panel468);
        func_00074728(PAK_MENU->panel460);
        func_00074738(PAK_MENU->panel46C);
        func_00074738(PAK_MENU->panel470);
        panel_create(5U, 3U, save_menu_draw_pak_fade, 0, 0, 0x13F, 0xEF);
        PAK_MENU->flags = 1;
        PAK_MENU->phase = 1;
        break;
    case 0x1:
        if (PAK_MENU->fade_step == 0) {
            PAK_MENU->phase = 2;
        }
        break;
    case 0x2:
        /*
         * Set panel bits for the current operation before handling its input. Mode 11
         * combines the overwrite message with the two internal previews.
         */
        switch (PAK_MENU->mode) {
        case 0xB:
            func_00074728(PAK_MENU->panel46C);
        case 0x2:
        case 0x9:
        case 0xA:
        case 0xC:
            func_00074728(PAK_MENU->panel464);
            func_00074728(PAK_MENU->panel468);
            func_00074738(PAK_MENU->panel460);
            break;
        case 0x64:
        case 0x74:
            func_00074728(PAK_MENU->panel470);
            break;
        case 0x65:
        case 0x66:
        case 0x67:
        case 0x68:
        case 0x69:
        case 0x6A:
        case 0x6B:
        case 0x6C:
        case 0x73:
        case 0x75:
        case 0x76:
            func_00074728(PAK_MENU->panel46C);
            break;
        case 0x5:
        case 0xE:
            func_00074728(PAK_MENU->panel46C);
        default:
            func_00074738(PAK_MENU->panel464);
            func_00074738(PAK_MENU->panel468);
            func_00074728(PAK_MENU->panel460);
            break;
        }
        old_column = PAK_MENU->column;
        old_note = PAK_MENU->selected_note;
        old_row = PAK_MENU->selected_row;
        old_slot = PAK_MENU->slot;
        switch (PAK_MENU->mode) {
        case 0:
            /*
             * Refresh the internal summaries and directory. Status 10 opens recovery. Other
             * handled errors select a message.
             */
            func_00074374();
            if (save_menu_refresh_pak_directory() != 0) {
                PAK_MENU->mode = 100;
                PAK_MENU->field4C = 0;
            } else {
                if (PAK_MENU->status == 0) {
                    PAK_MENU->mode = 1;
                } else
                    switch ((u32)PAK_MENU->status) {
                    case 1:
                        PAK_MENU->mode = 115;
                        break;
                    case 2:
                        PAK_MENU->mode = 107;
                        break;
                    case 7:
                        PAK_MENU->mode = 108;
                        break;
                    }
            }
            break;
        case 1:
            /*
             * Commands wrap left and right in order of export, import, delete and exit.
             * This switch offsets the shared action by one.
             */
            switch ((s16)(campaign_read_name_and_pak_input() + 1)) {
            case 1:
                switch (PAK_MENU->column) {
                case 0:
                    PAK_MENU->mode = 2;
                    break;
                case 1:
                    PAK_MENU->mode = 8;
                    break;
                case 2:
                    PAK_MENU->mode = 13;
                    break;
                case 3:
                    func_000740e4(90);
                    break;
                }
                func_0003fb94(&D_800EB240, 6);
                break;
            case 5:
                if (PAK_MENU->column != 0) {
                    PAK_MENU->column--;
                } else {
                    PAK_MENU->column = PAK_MENU->last_column;
                }
                break;
            case 6:
                if (PAK_MENU->column < PAK_MENU->last_column) {
                    PAK_MENU->column++;
                } else {
                    PAK_MENU->column = 0;
                }
                break;
            case 0:
            case 2:
            case 3:
            case 4:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
                break;
            }
            break;
        /* === Export an internal slot === */
        case 2:
            switch ((s16)(campaign_read_name_and_pak_input() + 1)) {
            case 1:
                /*
                 * Only an occupied source advances. Either horizontal direction toggles the
                 * two slots.
                 */
                if (func_00074634(PAK_MENU->slot)) {
                    PAK_MENU->mode = 3;
                }
                func_0003fb94(&D_800EB240, 6);
                break;
            case 2:
                PAK_MENU->mode = 1;
                func_0003fb94(&D_800EB240, 2);
                break;
            case 5:
            case 6:
                if (PAK_MENU->slot != 0) {
                    PAK_MENU->slot = 0;
                } else {
                    PAK_MENU->slot = 1;
                }
                break;
            case 0:
            case 3:
            case 4:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
                break;
            }
            break;
        case 3:
            switch ((s16)(campaign_read_name_and_pak_input() + 1)) {
            case 1:
                /*
                 * Select among four mapped rows. Only an occupied row requires mode 5
                 * confirmation.
                 */
                if (PAK_MENU->row_slots[PAK_MENU->selected_row] == -1) {
                    PAK_MENU->mode = 7;
                } else {
                    PAK_MENU->mode = 5;
                }
                func_0003fb94(&D_800EB240, 6);
                break;
            case 2:
                PAK_MENU->mode = 2;
                func_0003fb94(&D_800EB240, 2);
                break;
            case 3:
                if (PAK_MENU->selected_row > 0) {
                    PAK_MENU->selected_row--;
                }
                break;
            case 4:
                if (PAK_MENU->selected_row < PAK_MENU->visible_rows - 1) {
                    PAK_MENU->selected_row++;
                }
                break;
            case 0:
            case 5:
            case 6:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
                break;
            }
            break;
        case 5:
            switch (campaign_read_name_and_pak_input()) {
            case 0:
                /*
                 * Encode the destination as 0x11 through 0x14 in the note name, matching
                 * the directory lookup at record offset 0x1B.
                 */
                PAK_MENU->field449 = PAK_MENU->selected_row + 17;
                PAK_MENU->mode = 6;
                func_0003fb94(&D_800EB240, 6);
                break;
            case 1:
                PAK_MENU->mode = 3;
                func_00074738(PAK_MENU->panel46C);
                func_0003fb94(&D_800EB240, 2);
                break;
            }
            break;
        case 6:
            /*
             * Return 1 selects recovery. Return 2 keeps the full directory message already
             * set by the writer. Other returns use the stored status.
             */
            switch (func_00074f90()) {
            case 1:
                PAK_MENU->mode = 100;
                PAK_MENU->field4C = 0;
                break;
            case 2:
                break;
            default:
                PAK_MENU->mode = 102;
                switch ((u32)PAK_MENU->status) {
                case 0:
                    PAK_MENU->mode = 101;
                    break;
                case 7:
                    PAK_MENU->mode = 108;
                    break;
                case 2:
                    PAK_MENU->mode = 107;
                    break;
                }
            }
            break;
        case 7:
            /* An unused row skips confirmation but uses the same name byte and write mode. */
            PAK_MENU->field449 = PAK_MENU->selected_row + 17;
            PAK_MENU->mode = 6;
            break;
        /* === Import a directory note === */
        case 8:
            switch ((s16)(campaign_read_name_and_pak_input() + 1)) {
            case 1:
                /*
                 * Scroll over all sixteen entries, but require a nonempty marker and
                 * matching codes to select an import source.
                 */
                if (PAK_MENU->records[PAK_MENU->selected_note].marker != 0 &&
                    save_menu_pak_note_matches_codes(PAK_MENU->selected_note, D_801A1DB8, D_801A1DBC)) {
                    PAK_MENU->mode = 9;
                    func_0003fb94(&D_800EB240, 6);
                }
                break;
            case 2:
                PAK_MENU->mode = 1;
                func_0003fb94(&D_800EB240, 2);
                break;
            case 3:
                if (PAK_MENU->selected_note > 0) {
                    if (--PAK_MENU->selected_note < PAK_MENU->first_row) {
                        PAK_MENU->first_row = PAK_MENU->selected_note;
                    }
                }
                break;
            case 4:
                /*
                 * Advance the four row window only when the selection reaches its lower
                 * edge.
                 */
                if (PAK_MENU->selected_note < PAK_MENU->row_count - 1) {
                    if (++PAK_MENU->selected_note == PAK_MENU->first_row + PAK_MENU->visible_rows) {
                        PAK_MENU->first_row++;
                    }
                }
                break;
            case 0:
            case 5:
            case 6:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
                break;
            }
            break;
        case 9:
            switch ((s16)(campaign_read_name_and_pak_input() + 1)) {
            case 1:
                PAK_MENU->mode = 10;
                func_0003fb94(&D_800EB240, 6);
                break;
            case 2:
                PAK_MENU->mode = 8;
                func_0003fb94(&D_800EB240, 2);
                break;
            case 5:
            case 6:
                if (PAK_MENU->slot != 0) {
                    PAK_MENU->slot = 0;
                } else {
                    PAK_MENU->slot = 1;
                }
                break;
            case 0:
            case 3:
            case 4:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
                break;
            }
            break;
        case 10:
            /*
             * Mode 9 chose the destination slot. Ask before replacing a present summary and
             * proceed directly for an empty slot.
             */
            if (func_00074634(PAK_MENU->slot)) {
                PAK_MENU->mode = 11;
            } else {
                PAK_MENU->mode = 12;
            }
            break;
        case 11:
            switch (campaign_read_name_and_pak_input()) {
            case 0:
                PAK_MENU->mode = 12;
                func_0003fb94(&D_800EB240, 6);
                break;
            case 1:
                PAK_MENU->mode = 9;
                func_00074738(PAK_MENU->panel46C);
                func_0003fb94(&D_800EB240, 6);
                break;
            }
            break;
        case 12:
            if (save_menu_import_pak_note_to_slot(PAK_MENU->selected_note)) {
                PAK_MENU->mode = 100;
                PAK_MENU->field4C = 0;
            } else {
                /*
                 * Mode 103 reflects status zero. A failed checksum can leave that status
                 * unchanged even when no slot was written.
                 */
                PAK_MENU->mode = 104;
                switch ((u32)PAK_MENU->status) {
                case 0:
                    PAK_MENU->mode = 103;
                    break;
                case 2:
                    PAK_MENU->mode = 107;
                    break;
                }
            }
            break;
        /* === Delete a directory note === */
        case 13:
            switch ((s16)(campaign_read_name_and_pak_input() + 1)) {
            case 1:
                /*
                 * Any occupied record can reach the deletion prompt. The import code filter
                 * does not apply.
                 */
                if (PAK_MENU->records[PAK_MENU->selected_note].marker != 0) {
                    PAK_MENU->mode = 14;
                    func_0003fb94(&D_800EB240, 6);
                }
                break;
            case 2:
                PAK_MENU->mode = 1;
                func_0003fb94(&D_800EB240, 2);
                break;
            case 3:
                if (PAK_MENU->selected_note > 0) {
                    if (--PAK_MENU->selected_note < PAK_MENU->first_row) {
                        PAK_MENU->first_row = PAK_MENU->selected_note;
                    }
                }
                break;
            case 4:
                if (PAK_MENU->selected_note < PAK_MENU->row_count - 1) {
                    if (++PAK_MENU->selected_note == PAK_MENU->first_row + PAK_MENU->visible_rows) {
                        PAK_MENU->first_row++;
                    }
                }
                break;
            case 0:
            case 5:
            case 6:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
                break;
            }
            break;
        case 14:
            /*
             * Confirm schedules deletion on the next update. Cancel returns to the same
             * directory selection.
             */
            switch (campaign_read_name_and_pak_input()) {
            case 0:
                PAK_MENU->mode = 15;
                func_0003fb94(&D_800EB240, 6);
                break;
            case 1:
                PAK_MENU->mode = 13;
                func_00074738(PAK_MENU->panel46C);
                func_0003fb94(&D_800EB240, 2);
                break;
            }
            break;
        case 15:
            if (func_00074664(PAK_MENU->selected_note)) {
                PAK_MENU->mode = 100;
                PAK_MENU->field4C = 0;
            } else {
                PAK_MENU->mode = 106;
                switch ((u32)PAK_MENU->status) {
                case 0:
                    PAK_MENU->mode = 105;
                    break;
                case 2:
                    PAK_MENU->mode = 107;
                    break;
                }
            }
            break;
        /* === Recovery and completion messages === */
        case 100:
            switch (campaign_read_name_and_pak_input()) {
            case 0:
                /*
                 * Choice 2 starts exit. Choice 1 opens the two choice confirmation. Choice
                 * 0 and cancel both refresh the directory.
                 */
                if (PAK_MENU->field4C == 2) {
                    func_000740e4(90);
                    func_0003fb94(&D_800EB240, 6);
                    break;
                }
                if (PAK_MENU->field4C == 1) {
                    PAK_MENU->mode = 116;
                    PAK_MENU->field4C = 0;
                    func_0003fb94(&D_800EB240, 6);
                    break;
                }
            case 1:
                PAK_MENU->mode = 0;
                func_00074738(PAK_MENU->panel470);
                func_0003fb94(&D_800EB240, 6);
                break;
            case 2:
                if (PAK_MENU->field4C != 0) {
                    PAK_MENU->field4C--;
                    func_0003fb94(&D_800EB240, 2);
                }
                break;
            case 3:
                if (PAK_MENU->field4C < 2) {
                    PAK_MENU->field4C++;
                    func_0003fb94(&D_800EB240, 2);
                }
                break;
            }
            break;
        case 116:
            switch (campaign_read_name_and_pak_input()) {
            case 0:
                /*
                 * Only confirm on the first choice sends request 0x208. Both completed
                 * actions return to refresh.
                 */
                if (PAK_MENU->field4C == 0) {
                    func_0001aaa0();
                    func_0001b070(&PAK_MENU->file);
                    func_0001aac0();
                }
            case 1:
                PAK_MENU->mode = 0;
                func_00074738(PAK_MENU->panel470);
                func_0003fb94(&D_800EB240, 6);
                break;
            case 2:
                if (PAK_MENU->field4C != 0) {
                    PAK_MENU->field4C = 0;
                    func_0003fb94(&D_800EB240, 2);
                }
                break;
            case 3:
                if (PAK_MENU->field4C == 0) {
                    PAK_MENU->field4C = 1;
                    func_0003fb94(&D_800EB240, 2);
                }
                break;
            }
            break;
        /* Confirm or cancel acknowledges an operation message and schedules a fresh scan. */
        case 101:
        case 102:
        case 103:
        case 104:
        case 105:
        case 106:
        case 107:
        case 108:
        case 115:
        case 117:
        case 118:
            switch (campaign_read_name_and_pak_input()) {
            case 0:
            case 1:
                PAK_MENU->mode = 0;
                func_00074738(PAK_MENU->panel46C);
                func_0003fb94(&D_800EB240, 6);
                break;
            }
            break;
        }
        if (completed == 0 && (old_column != PAK_MENU->column || old_note != PAK_MENU->selected_note ||
                               old_row != PAK_MENU->selected_row || old_slot != PAK_MENU->slot)) {
            func_0003fb94(&D_800EB240, 2);
        }
        break;
    /* === Pak exit and panel waits === */
    case 0x5A:
        /*
         * Wait 30 ticks before fading. Outer phase 0x64 waits for alpha 255 independently
         * of recovery mode 100.
         */
        PAK_MENU->timer = 0x1E;
        PAK_MENU->phase = 0x62;
        break;
    case 0x62:
        timer = PAK_MENU->timer;
        if (timer != 0) {
            PAK_MENU->timer = timer - 1;
        } else {
            PAK_MENU->phase++;
        }
        break;
    case 0x63:
        PAK_MENU->fade_step = 8;
        PAK_MENU->alpha = (s32)PAK_MENU->fade_step;
        PAK_MENU->phase++;
        break;
    case 0x64:
        if (PAK_MENU->alpha >= 0xFF) {
            completed = 1;
            panel_destroy_all();
            PAK_MENU->phase = -1;
            func_00019e10();
            resource_free(PAK_MENU->resource);
            resource_free(D_8019780C);
            D_8019780C = 0;
            break;
        }
        break;
    case 0x50:
        /*
         * Save phase 0x51 while waiting for transitions in 0x58, then wait for panel 0x101
         * to close.
         */
        PAK_MENU->phase++;
        func_000740e4(0x58U);
        break;
    case 0x51:
        if (panel_find_by_id(0x101U) == 0) {
            func_00074110();
        }
        break;
    case 0x57:
        active_panels = 0;
        panel = panel_find_by_id(0x106U);
        if (panel != 0) {
            active_panels = (u16)panel->field28 != 0;
        }
        if (active_panels == 0) {
            func_00074110();
        }
        break;
    case 0x58:
        active_panels = 0;
        panel = panel_find_by_id(0x101U);
        if (panel != 0) {
            active_panels = (u16)panel->field28 != 0;
        }
        panel = panel_find_by_id(0x2000U);
        if (panel != 0) {
            active_panels += (u16)panel->field28 != 0;
        }
        panel = panel_find_by_id(0x2001U);
        if (panel != 0) {
            active_panels += (u16)panel->field28 != 0;
        }
        if (active_panels == 0) {
            func_00074110();
        }
        break;
    }
    return completed;
}

/* Push the current Pak phase on its own halfword stack at +6 and enter value. */
static void func_000740e4(unsigned short value) {
    unsigned char *state = D_8019780C;
    unsigned short depth = *(unsigned short *)(state + 0x1A);

    *(unsigned short *)(state + 0x1A) = depth + 1;
    ((unsigned short *)(state + 6))[depth] = *(unsigned short *)state;
    *(unsigned short *)state = value;
}

/* Decrement the Pak stack depth at +0x1A and restore the saved phase. */
static void func_00074110(void) {
    unsigned char *state = D_8019780C;
    unsigned short depth = *(unsigned short *)(state + 0x1A) - 1;

    *(unsigned short *)(state + 0x1A) = depth;
    *(unsigned short *)state = ((unsigned short *)(state + 6))[depth];
}

/* === Pak directory and slot previews === */

/*
 * Initialize a four row view of sixteen notes and load the internal previews. Retry initial
 * status 1 once. Two consecutive results of 1 release the menu and return 1. Otherwise
 * retain it and return zero.
 */
s32 save_menu_init_pak_menu(void) {
    s32 i;
    s32 st;
    func_00051cc0();
    {
        PakMenu *p = resource_alloc(0x47C);
        D_8019780C = (u8 *)p;
        p->phase = 0;
        p->field1A = 0;
    }
    {
        void *c = resource_load_decompressed(0x1DEDD82);
        PakMenu *p = PAK_MENU;
        PAK_MENU->field04 = 0;
        p->resource = c;
        p->visible_rows = 4;
        p->row_count = 0x10;
        p->mode = 1;
        p->first_row = 0;
        p->last_column = 3;
        p->column = 0;
        p->selected_note = 0;
        p->slot = 0;
        p->field4C = 0;
        p->selected_row = 0;
    }
    PAK_MENU->field20 = 0;
    PAK_MENU->fade_step = -8;
    PAK_MENU->alpha = PAK_MENU->fade_step + 0xFF;
    bzero(PAK_MENU->records, sizeof(PAK_MENU->records));
    bzero(PAK_FILE, sizeof(NUContPakFile));
    {
        u8 *b = D_8019780C;
        /*
         * The four signed mappings start at +0x450. Negative one marks an unused export
         * row.
         */
        for (i = 0; i < 4; i++) {
            (*(s32 *)((u8 *)(b) + (i * 4 + 0x450))) = -1;
        }
    }
    for (i = 0; i < 16; i++) {
        /*
         * A cached preview uses first byte 0xFF for absence, independently of its row
         * mapping.
         */
        PAK_MENU->notes[i][0] = 0xFF;
    }
    PAK_MENU->panel46C = 0;
    PAK_MENU->panel460 = 0;
    PAK_MENU->panel468 = 0;
    PAK_MENU->panel464 = 0;
    PAK_MENU->panel470 = 0;
    PAK_MENU->status = 0;
    func_000744c0();
    func_00074374();
    PAK_MENU->field478 = 0;
    PAK_MENU->field474 = 0;
    /* A true refresh result opens mode 100. Status 2 selects mode 107 when reported here. */
    if (save_menu_refresh_pak_directory() != 0) {
        goto retry;
    }
    st = PAK_MENU->status;
    if (st != 1) {
        if (st != 0) {
            if (st == 2) {
                PAK_MENU->mode = 0x6B;
            }
        } else {
            PAK_MENU->mode = 1;
        }
    } else if (save_menu_refresh_pak_directory() != 0) {
    retry:
        PAK_MENU->mode = 0x64;
        PAK_MENU->field4C = 0;
    } else {
        s32 t = PAK_MENU->status;
        if (t == st) {
            goto done;
        }
        if (t == 0) {
            goto zero;
        }
        if (t == 2) {
            goto two;
        }
        return 0;
    zero:
        PAK_MENU->mode = st;
        return 0;
    two:
        PAK_MENU->mode = 0x6B;
        return 0;
    done:
        resource_free(PAK_MENU->resource);
        resource_free(D_8019780C);
        D_8019780C = ((void *)0);
        return 1;
    }
    return 0;
}

/*
 * Copy the two 26 byte internal summaries to +0x264 and +0x27E. Mark a missing summary with
 * 0xFF and release the temporary results.
 */
static void func_00074374(void) {
    NoteHeader *r;
    r = boot_resource_probe_dispatch_result_build(0);
    if (r != ((void *)0)) {
        PAK_MENU->saves[0] = *r;
    } else {
        D_8019780C[0x264] = 0xFF;
    }
    resource_free(r);
    r = boot_resource_probe_dispatch_result_build(1);
    if (r != ((void *)0)) {
        PAK_MENU->saves[1] = *r;
    } else {
        D_8019780C[0x27E] = 0xFF;
    }
    resource_free(r);
}

/* Seed the encoded export name at +0x43C. The selected row replaces its byte at +0x449. */
static void func_000744c0(void) {
    bzero(D_8019780C + 0x43C, 0x11);
    D_8019780C[0x43C] = 0x28;
    D_8019780C[0x43D] = 0x20;
    D_8019780C[0x43E] = 0x2B;
    D_8019780C[0x43F] = 0x1E;
    D_8019780C[0x440] = 0x1B;
    D_8019780C[0x441] = 0x1A;
    D_8019780C[0x442] = 0x2D;
    D_8019780C[0x443] = 0x2D;
    D_8019780C[0x444] = 0x25;
    D_8019780C[0x445] = 0x1E;
    D_8019780C[0x446] = 0x16;
    D_8019780C[0x447] = 0x14;
    D_8019780C[0x448] = 0xF;
    D_8019780C[0x449] = 0x11;
}

/*
 * Return 1 when directory entry i matches both the two company bytes at +8 against a and
 * the four game bytes at +4 against b. Return zero on either mismatch.
 */
s32 save_menu_pak_note_matches_codes(s32 i, void *a, void *b) {
    s32 o = i * 32 + 0x54;
    s32 r;
    if (memcmp_0002cc90(a, D_8019780C + o + 8, 2) != 0) {
        r = 0;
    } else {
        r = memcmp_0002cc90(b, D_8019780C + o + 4, 4) == 0;
    }
    return r;
}

/* Test whether internal slot i has a cached preview using its first byte. */
static s32 func_00074634(s32 i) {
    u8 *b = D_8019780C;
    u8 *g = b + i * 26;
    return g[0x264] != 0xFF;
}

/*
 * Delete directory entry k using its own codes, name and extension. Return 1 only for
 * initial probe error 10. Later errors are reported through status.
 */
static s32 func_00074664(s32 k) {
    s32 r = 0;
    s32 o;
    s32 v;
    PAK_MENU->status = 0;
    func_0001aaa0();
    func_0001afd0(PAK_FILE, 0);
    v = PAK_MENU->file.error;
    if (v != 0) {
        PAK_MENU->status = v;
        r = v == 10;
    } else {
        /*
         * The record starts at +0x54 plus 32 times the index. Name and extension begin at
         * record offsets 14 and 10 respectively.
         */
        o = k * 32 + 0x54;
        func_0001b240(D_8019780C + o + 8, D_8019780C + o + 4);
        func_0001b2e0(PAK_FILE, D_8019780C + o + 0xE, D_8019780C + o + 0xA);
        if (PAK_MENU->file.error != 0) {
            PAK_MENU->status = PAK_MENU->file.error;
        }
        func_0001aac0();
    }
    return r;
}

/* Set bit 7 of the panel byte at +0x14 for the active preview or prompt. */
static void func_00074728(void *state)
{
    unsigned char *flags = (unsigned char *)state + 0x14;

    *flags |= 0x80;
}

/* Clear the same panel bit while retaining the low seven bits. */
static void func_00074738(void *state)
{
    unsigned char *flags = (unsigned char *)state + 0x14;

    *flags &= 0x7F;
}

/* Compare the two company bytes and four game bytes for directory row i during a scan. */
static inline s32 IsGameNote712(s32 i, void *a, void *b) {
    s32 o = i * 32 + 0x54;
    s32 r;
    if (memcmp_0002cc90(a, D_8019780C + o + 8, 2) != 0) {
        r = 0;
    } else {
        r = memcmp_0002cc90(b, D_8019780C + o + 4, 4) == 0;
    }
    return r;
}

/*
 * Read all sixteen directory records, rebuild the four export mappings and cache previews
 * for matching codes. A failed state read clears that row and marks its preview empty.
 */
static void func_00074748(void) {
    s32 i;
    NoteHeader rec;
    {
        u8 *b = D_8019780C;
        for (i = 0; i < 4; i++) {
            (*(s32 *)((u8 *)(b) + (i * 4 + 0x450))) = -1;
        }
    }
    for (i = 0; i < 16; i++) {
        PAK_MENU->file.file_no = i;
        func_0001b320(PAK_FILE, &PAK_MENU->records[i]);
        if (PAK_MENU->file.error != 0) {
            bzero(&PAK_MENU->records[i], 0x20);
            PAK_MENU->notes[i][0] = 0xFF;
        } else if (IsGameNote712(i, D_801A1DB8, D_801A1DBC)) {
            s32 e;
            /*
             * 0x40C + 4 * field1B maps values 0x11 through 0x14 to +0x450 through +0x45C.
             * The index is unchecked and a later match can replace an earlier row.
             */
            *(s32 *)((PAK_MENU->records[i].field1B << 2) + D_8019780C + 0x40C) = i;
            func_0001b240(D_801A1DB8, D_801A1DBC);
            func_0001b0a0(PAK_FILE, (u8 *)&PAK_MENU->records[i] + 0xE, (u8 *)&PAK_MENU->records[i] + 0xA, 0,
                          PAK_MENU->records[i].size);
            if ((e = PAK_MENU->file.error) != 0) {
                PAK_MENU->status = e;
            } else {
                /*
                 * The request is 0x20 bytes but rec is a 0x1A byte NoteHeader. The preview
                 * copy precedes the error check.
                 */
                func_0001b290(PAK_FILE, 0, 0x20, (u8 *)&rec, 0);
                *(NoteHeader *)PAK_MENU->notes[i] = rec;
                if ((e = PAK_MENU->file.error) != 0) {
                    PAK_MENU->status = e;
                }
            }
        }
    }
}

/*
 * Probe controller zero and rescan type 1 devices. Return whether status equals 10. Other
 * results remain in PakMenu.status and field478 holds the free byte query after a scan.
 */
s32 save_menu_refresh_pak_directory(void)
{
    s32 status, mode;

    bzero(PAK_MENU->records, sizeof(PAK_MENU->records));
    bzero(PAK_FILE, sizeof(NUContPakFile));
    PAK_MENU->status = 0;
    func_0001aaa0();
    func_0001afd0(PAK_FILE, 0);
    mode = PAK_FILE->type;
    if (mode == 1) {
        status = PAK_FILE->error;
        if (status != 0) {
            /* Allow the first type 1 probe error 2 to proceed once per menu lifetime. */
            if (status != 2 || PAK_MENU->field474 != 0) {
                PAK_MENU->status = status;
                goto done;
            }
            PAK_MENU->field474 = 1;
        }
        func_00074748();
        PAK_MENU->field478 = func_0001b030(PAK_FILE);
        /* Only positive errors below 6 from the free space query replace the scan status. */
        if (PAK_FILE->error != 0) {
            if (PAK_FILE->error < 0) {
                goto done;
            }
            if (PAK_FILE->error < 6) {
                PAK_MENU->status = PAK_FILE->error;
            }
        }
    } else {
        status = PAK_FILE->error;
        /*
         * For other types fold 10 and 11 into recovery status 10 before handling type zero.
         */
        if (((u32)status - 10) < 2) {
            PAK_MENU->status = 10;
        } else if (mode == 0) {
            PAK_MENU->status = 1;
        } else {
            PAK_MENU->status = status;
        }
    }
done:
    func_0001aac0();
    return PAK_MENU->status == 10;
}

/* === Pak transfers and slot checks === */

/*
 * On import probe status 2, return 1 for a failed state read or any changed directory
 * record. An identical directory returns zero without clearing the probe status.
 */
static inline s32 pak_notes_changed(void)
{
    u8 states[16][0x20];
    s32 i;
    s32 status;
    s32 changed = 0;
    for (i = 0; i < 16; i++) {
        PAK_FILE->file_no = i;
        func_0001b320(PAK_FILE, states[i]);
        if ((status = PAK_FILE->error) != 0) {
            PAK_STATUS = status;
            changed = 1;
            break;
        }
    }
    if (changed != 0) {
        return 1;
    }
    for (i = 0; i < 16; i++) {
        if (memcmp_0002cc90(&NOTES[i], states[i], 0x20) != 0) {
            changed = 1;
            break;
        }
    }
    return changed != 0;
}

/* Refresh both internal summaries after an import attempt, including failed transfers. */
static inline void refresh_headers(void)
{
    NoteHeader *header = boot_resource_probe_dispatch_result_build(0);
    if (header) {
        PAK_MENU->saves[0] = *header;
    } else {
        D_8019780C[0x264] = 0xFF;
    }
    resource_free(header);
    header = boot_resource_probe_dispatch_result_build(1);
    if (header) {
        PAK_MENU->saves[1] = *header;
    } else {
        D_8019780C[0x27E] = 0xFF;
    }
    resource_free(header);
}

/*
 * Read directory entry note into a buffer of its recorded size. Write the selected internal
 * slot only if both unseeded checks agree. Return 1 for initial probe status 10 and zero
 * otherwise. A zero return does not establish that the write ran.
 */
s32 save_menu_import_pak_note_to_slot(s32 note)
{
    s32 result = 0;
    u8 *save = resource_alloc(NOTE_SIZE(note));
    /*
     * The record begins after the 32 byte preview prefix. The fixed spans below have no
     * local minimum size check.
     */
    u8 *payload = save + 0x20;
    NoteHeader *header = (NoteHeader *)save;
    u16 first, second;
    s32 status;

    PAK_STATUS = 0;
    func_0001aaa0();
    func_0001afd0(PAK_FILE, 0);
    if ((status = PAK_FILE->error) != 0) {
        PAK_STATUS = status;
    }
    switch ((u32)PAK_STATUS) {
    case 2:
        if (pak_notes_changed()) {
            break;
        }
        /* Fall through after the note directory has been checked. */
    case 0:
        func_0001b240(D_801A1DB8, D_801A1DBC);
        func_0001b0a0(PAK_FILE, (u8 *)&NOTES[note] + 14, (u8 *)&NOTES[note] + 10, 0,
                      NOTE_SIZE(note));
        if (PAK_FILE->error != 0) {
            PAK_STATUS = PAK_FILE->error;
        } else {
            func_0001b290(PAK_FILE, 0, NOTE_SIZE(note), save, 0);
            if ((status = PAK_FILE->error) != 0) {
                PAK_STATUS = status;
                break;
            }
            /*
             * Check 0x1844 bytes from note offset 0x2C. This excludes the preview, both
             * checks and the eight signature bytes. This branch makes no separate signature
             * comparison.
             */
            first = func_00005EC4(payload + 12, 0x1844);
            second = func_00005F60(payload + 12, 0x1844);
            /* A mismatch skips the entire write block without assigning a new status. */
            if (((u16 *)payload)[0] == first && ((u16 *)payload)[1] == second) {
                u8 *state = D_8019780C;
                /*
                 * Add the destination byte offset to both 16 bit checks before writing the
                 * 0x1850 byte record. Copy the preview separately to the menu cache.
                 */
                ((u16 *)payload)[0] += SAVE_OFFSET(state);
                ((u16 *)payload)[1] += SAVE_OFFSET(state);
                func_0001a4f0(SAVE_OFFSET(state), payload, 0x1850, 1);
                *(NoteHeader *)(SAVE_SLOT * 26 + D_8019780C + 0x264) = *header;
            }
        }
        break;
    case 10:
        result = 1;
        break;
    }
    func_0001aac0();
    resource_free(save);
    refresh_headers();
    return result;
}

/*
 * Recheck all sixteen 32 byte directory records on export. A read error or difference
 * returns 1 and stops the write. Equal records leave status 2 intact.
 */
static inline s32 PakChanged712(void) {
    u8 states[16][0x20];
    s32 i;
    s32 v;
    s32 err = 0;
    for (i = 0; i < 16; i++) {
        PAK_MENU->file.file_no = i;
        func_0001b320(PAK_FILE, states[i]);
        if ((v = PAK_MENU->file.error) != 0) {
            PAK_MENU->status = v;
            err = 1;
            break;
        }
    }
    if (err != 0) {
        return 1;
    }
    for (i = 0; i < 16; i++) {
        if (memcmp_0002cc90(&PAK_MENU->records[i], states[i], 0x20) != 0) {
            err = 1;
            break;
        }
    }
    return err != 0;
}

/*
 * Export the chosen internal slot as a 0x1900 byte note. Return 2 for a full directory on a
 * new row, 1 for initial probe status 10 or zero for ordinary status dispatch.
 */
static s32 func_00074f90(void) {
    s32 r;
    u8 *save;
    s32 i;
    s32 v;
    /*
     * A replacement needs no new directory entry. This count includes occupied entries with
     * other codes and is independent of the displayed free pages.
     */
    if (PAK_MENU->row_slots[PAK_MENU->selected_row] == -1) {
        s32 code = 0;
        s32 n = 0;
        s32 j;
        for (j = 0; j < 16; j++) {
            n += PAK_MENU->records[j].marker != 0;
        }
        if (n == 16) {
            code = 0x76;
        }
        if (code != 0) {
            PAK_MENU->mode = code;
            return 2;
        }
    }
    save = resource_alloc(0x1900);
    /*
     * Read the slot into note offsets 0x20 through 0x186F. Replace the seeded checks with
     * the unseeded pair over the same payload and store the separate preview at offset
     * zero.
     */
    func_0001a4f0(PAK_MENU->slot * 0x1850 + 0x10, save + 0x20, 0x1850, 0);
    ((SaveHdr712 *)save)->sum0 = func_00005EC4(save + 0x2C, 0x1844);
    ((SaveHdr712 *)save)->sum1 = func_00005F60(save + 0x2C, 0x1844);
    ((SaveHdr712 *)save)->rec = PAK_MENU->saves[PAK_MENU->slot];
    PAK_MENU->status = 0;
    func_0001aaa0();
    func_0001afd0(PAK_FILE, 0);
    r = 0;
    if ((v = PAK_MENU->file.error) != 0) {
        PAK_MENU->status = v;
    }
    switch ((u32)PAK_MENU->status) {
        case 2:
            if (PakChanged712()) {
                break;
            }
        /* An unchanged directory falls through here with the original probe status. */
        case 0:
            func_0001b240(D_801A1DB8, D_801A1DBC);
            func_0001b0a0(PAK_FILE, D_8019780C + 0x43C, (u8 *)D_801A2464, 1, 0x1900);
            if ((v = PAK_MENU->file.error) != 0) {
                PAK_MENU->status = v;
            } else {
                /* Write all 25 pages, including the 0x90 bytes beyond the copied slot. */
                func_0001b290(PAK_FILE, 0, 0x1900, save, 1);
                if ((v = PAK_MENU->file.error) != 0) {
                    PAK_MENU->status = v;
                }
            }
            break;
        case 10:
            r = 1;
            break;
    }
    func_0001aac0();
    resource_free(save);
    return r;
}
