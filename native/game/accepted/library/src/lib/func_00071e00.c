#include "game/cold_boot_071280.h"
#include "game/panel_constructor.h"
#include "game/sound_channel_services.h"
#include "common/bcopy.h"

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
extern SoundChannel D_800EB240;
extern TextPage D_801A2C50[];
extern u8 *D_801A18D0[];
extern u8 D_801A18C0[], D_80196A72[], D_801939D1, D_801936AB, D_801A1918[];
extern s8 D_80193A78[], *D_801A1910[];
extern const TenKeys D_801A1BA0;
extern const SixKeys D_801A1BAC;
extern PanelList *g_panel_list;
extern void calendar_gregorian_to_game_date(CalendarDate *);
extern void panel_destroy_all(void);
extern s16 func_00071d14(void);
extern void func_00072f10(u16);
extern void func_00072f3c(void);
extern void func_00054d64(s32, u16, s16, s16, s16, s16);
extern void func_00054e24(s32, u16, s16, s16, s16, s16, s16, s16, s16, s16);
extern Panel *func_00054f10(void *, u16, s16, s16, s16, s16, s16, s16, s16, s16);
extern void bzero(void *, s32);
extern s8 *strcpy_0002c950(s8 *, s8 *);
extern s32 strlen(const s8 *);
extern s32 memcmp_0002cc90(void *, void *, s32);
extern void boot_resource_probe_finalize(s32);

typedef struct {
    s16 phase;
    u8 timer;
    u8 flags;
    u8 frame;
    u8 pad5[23];
    u16 glyph;
    u8 term1E;
    u8 pad1F[5];
    u8 *texture;
    u16 *glyph_list;
    u8 pad2C[8];
    u8 default_name[20];
    u8 saved_name[20];
    u8 text[20]; /* 0x5C */
    u8 page;
    u8 pad71[2];
    u8 field73;
    u8 tab;
    u8 caret;
    u8 length;
    u8 pad77[5];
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
extern u8 *D_801951AC;
enum { NAME_TEXT_OFFSET = 0x5C };
#define MENU ((NameMenu *)D_801951AC)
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
        bcopy(MENU->default_name, text, length + 1);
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
        strcpy_0002c950(buffer, (s8 *)start);
        strcpy_0002c950((s8 *)(MENU->text), buffer);
    }
    text[length] = 0;
}

static inline s32 select_exit(void)
{
    s32 i, found, selection;
    selection = 1;
    if (D_801939D1 == 1 && D_801936AB == 0) {
        found = 0;
        for (i = 0; i < 2; i++) {
            if (!memcmp_0002cc90(D_801A1910[i], MENU->text, 8)) {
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
    return MENU->glyph_list + 1;
}

static inline s32 selected_help_index(void)
{
    s32 value = MENU->column;
    if (value > 0 && MENU->row == -1) {
        return value;
    }
    if (MENU->tab == 1) {
        return MENU->field73 + 7;
    }
    return 6;
}
s32 func_00071e00(void)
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
    switch (MENU->phase) {
    case 0:
        panel_create(0x400, 0, func_000762d8, 30, 80, 290, 224);
        panel_create(3, 0, func_00075f78, 92, 40, 228, 64);
        panel_create(5, 3, func_00075998, 0, 0, 319, 239);
        MENU->flags = 1;
        MENU->phase++;
        break;
    case 1:
        if (!MENU->step) {
            MENU->phase++;
        }
        break;
    case 2:
        was_on_first_header = 0;
        if (MENU->row == -1) {
            was_on_first_header = MENU->column == 0;
        }
        previous_row = MENU->row;
        previous_column = MENU->column;
        switch ((s16)(func_00071d14() + 1)) {
        case 0:
        case 2:
        case 8:
        case 9:
        case 10:
            break;
        case 1:
            sound = 1;
            if (MENU->fieldA4 != 0) {
                break;
            }
            if (MENU->row < 0) {
                switch (MENU->column) {
                case 0:
                    sound = 2;
                    if (MENU->caret > 0) {
                        MENU->caret--;
                    } else {
                        sound = 0;
                    }
                    break;
                case 1:
                    sound = 2;
                    if (MENU->caret < MENU->length - 1) {
                        MENU->caret++;
                    } else {
                        sound = 0;
                    }
                    break;
                case 2:
                    for (index = MENU->length - 1; index > MENU->caret; index--) {
                        text_offset = index + NAME_TEXT_OFFSET;
                        position = D_801951AC + text_offset;
                        *position = position[-1];
                    }
                    MENU->text[MENU->caret] = ' ';
                    break;
                case 3:
                    if (MENU->caret > 0) {
                        MENU->caret--;
                        for (index = MENU->caret; index < MENU->length - 1; index++) {
                            text_offset = index + NAME_TEXT_OFFSET;
                            position = D_801951AC + text_offset;
                            *position = position[1];
                        }
                        MENU->text[MENU->length - 1] = ' ';
                    }
                    break;
                case 4:
                    for (index = MENU->caret; index < MENU->length - 1; index++) {
                        text_offset = index + NAME_TEXT_OFFSET;
                        position = D_801951AC + text_offset;
                        *position = position[1];
                    }
                    MENU->text[MENU->length - 1] = ' ';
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
                if (MENU->tab == 2) {
                    page = 6;
                } else {
                    page = MENU->page;
                }
                glyph_row = MENU->row;
                cells = D_801A2C50[page].text + glyph_row * 10;
                {
                    NameMenu *keyboard = MENU;
                    NameMenu *dest;
                    s32 mode = MENU->tab;
                    if (mode == 1) {
                        keyboard->saved_row = glyph_row;
                        keyboard->tab++;
                        keyboard->saved_column = keyboard->column;
                        dest = MENU;
                        dest->term1E = 0;
                        dest->glyph = cells[MENU->column];
                        MENU->column = 0;
                        MENU->row = 0;
                        D_801A2C50[6].text = find_glyph_page(MENU->glyph_list, dest->glyph);
                        D_801A2C50[6].last_row = (u32)strlen((s8 *)D_801A2C50[6].text) / 20 - 1;
                        MENU->last_row = D_801A2C50[6].last_row;
                    } else {
                        MENU->text[MENU->caret] = D_801A18D0[MENU->row][MENU->column];
                        if (MENU->caret < MENU->length - 1) {
                            MENU->caret++;
                        }
                    }
                }
            }
            break;
        case 3:
            if (MENU->row >= 0) {
                if (--MENU->row >= 0) {
                    if (MENU->row < MENU->first_row) {
                        MENU->first_row = MENU->row;
                    }
                    if (MENU->row >= 0) {
                        break;
                    }
                }
                {
                    TenKeys keys = D_801A1BA0;
                    mapped_column = keys.key[MENU->column];
                    MENU->column = mapped_column;
                    MENU->last_column = 5;
                }
            }
            break;
        case 4:
            if (MENU->row < MENU->last_row) {
                if (++MENU->row == MENU->first_row + MENU->visible_rows) {
                    MENU->first_row++;
                }
                if (MENU->row == 0) {
                    SixKeys keys = D_801A1BAC;
                    if (MENU->row != MENU->first_row) {
                        MENU->row = MENU->first_row;
                    }
                    mapped_column = keys.key[MENU->column];
                    MENU->column = mapped_column;
                    MENU->last_column = 9;
                }
            }
            break;
        case 5:
            if (MENU->column != 0) {
                MENU->column--;
            } else {
                MENU->column = MENU->last_column;
            }
            break;
        case 6:
            if (MENU->column < MENU->last_column) {
                MENU->column++;
            } else {
                MENU->column = 0;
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
            if (MENU->caret > 0) {
                func_0003fb94(&D_800EB240, 2);
                MENU->caret--;
            }
            break;
        case 12:
            if (MENU->caret < MENU->length - 1) {
                func_0003fb94(&D_800EB240, 2);
                MENU->caret++;
            }
            break;
        }
        if (result == 0 &&
            (previous_row != MENU->row ||
             previous_column != MENU->column)) {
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
    case 10:
        panel_create(3, 0, func_00075b50, 104, 100, 208, 132);
        panel_create(3, 0, func_00075b9c, 112, 80, 200, 104);
        panel_create(5, 3, func_00075998, 0, 0, 319, 239);
        MENU->phase++;
        break;
    case 11:
        switch (func_00071d14()) {
        case 0:
            func_0003fb94(&D_800EB240, 0);
            MENU->adjusted.year = 233;
            if (MENU->adjusted.month < 4 || (MENU->adjusted.month == 4 && MENU->adjusted.day < 2)) {
                MENU->adjusted.year = 234;
            }
            bcopy(&MENU->adjusted, D_80196A72, 4);
            MENU->phase = 99;
            break;
        case 2:
            if (MENU->caret == 0) {
                value = MENU->date.month;
                value++;
                if (value >= 13) {
                    value = 12;
                } else {
                    func_0003fb94(&D_800EB240, 6);
                }
                MENU->date.month = value;
                if (MENU->date.day > D_801A18C0[MENU->date.month]) {
                    MENU->date.day = D_801A18C0[MENU->date.month];
                }
            } else {
                value = MENU->date.day;
                if (MENU->caret == 2) {
                    value++;
                } else {
                    value += 10;
                }
                if (value > D_801A18C0[MENU->date.month]) {
                    value = D_801A18C0[MENU->date.month];
                } else {
                    func_0003fb94(&D_800EB240, 6);
                }
                MENU->date.day = value;
            }
            break;
        case 3:
            if (MENU->caret == 0) {
                value = MENU->date.month;
                value--;
                if (value <= 0) {
                    value = 1;
                } else {
                    func_0003fb94(&D_800EB240, 6);
                }
                MENU->date.month = value;
                if (MENU->date.day > D_801A18C0[MENU->date.month]) {
                    MENU->date.day = D_801A18C0[MENU->date.month];
                }
            } else {
                value = MENU->date.day;
                if (MENU->caret == 2) {
                    value--;
                } else {
                    value -= 10;
                }
                if (value <= 0) {
                    value = 1;
                } else {
                    func_0003fb94(&D_800EB240, 6);
                }
                MENU->date.day = value;
            }
            break;
        case 5:
            MENU->caret = (MENU->caret + 1) % 3;
            func_0003fb94(&D_800EB240, 2);
            break;
        case 4:
            MENU->caret--;
            if (MENU->caret == 255) {
                MENU->caret = 2;
            }
            func_0003fb94(&D_800EB240, 2);
            break;
        }
        bcopy(&MENU->date, &MENU->adjusted, 4);
        calendar_gregorian_to_game_date(&MENU->adjusted);
        break;
    case 80:
        MENU->phase++;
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
        bcopy(MENU->text, MENU->saved_name, MENU->length + 1);
        trim_name(MENU->length, MENU->text);
        strcpy_0002c950(D_80193A78, (s8 *)MENU->text);
        selection = select_exit();
        if (selection == 3) {
            func_00054d64(0x10088, 1, 56, 130, 264, 170);
            MENU->phase = 92;
        } else if (selection == 2) {
            func_00054d64(0x10089, 1, 56, 130, 264, 170);
            MENU->phase++;
        } else {
            func_00054d64(0x10001, 1, 56, 130, 264, 170);
            MENU->phase++;
        }
        break;
    case 91:
        if ((s32)g_panel_list->fieldD4 != -1) {
            if (g_panel_list->fieldD4 == 1) {
                bcopy(MENU->saved_name, MENU->text, MENU->length + 1);
                func_00072f3c();
            } else {
                MENU->timer = 30;
                MENU->phase = 98;
            }
        }
        break;
    case 92:
        if ((s32)g_panel_list->fieldD4 != -1) {
            if (g_panel_list->fieldD4 == 1) {
                bcopy(MENU->saved_name, MENU->text, MENU->length + 1);
                MENU->row = -1;
                MENU->column = 5;
                func_00072f3c();
            } else {
                MENU->phase = 93;
                func_00054d64(0x1008A, 1, 56, 130, 264, 170);
            }
        }
        break;
    case 93:
        if ((s32)g_panel_list->fieldD4 != -1) {
            if (g_panel_list->fieldD4 == 1) {
                bcopy(MENU->saved_name, MENU->text, MENU->length + 1);
                MENU->row = -1;
                MENU->column = 5;
                func_00072f3c();
                func_00072f10(89);
            } else {
                MENU->timer = 30;
                MENU->phase = 98;
            }
        }
        break;

    case 98:
        if (MENU->timer) {
            MENU->timer--;
        } else {
            MENU->phase++;
        }
        break;
    case 99:
        MENU->step = 8;
        MENU->alpha = MENU->step;
        MENU->phase++;
        break;
    case 100:
        if (MENU->alpha >= 255) {
            panel_destroy_all();
            MENU->phase = -1;
            result = func_00071744();
        }
        break;
    case 101:
        func_00054f10(D_801A1918, 5, 156, 116, 164, 124, 80, 106, 240, 134);
        for (index = 0; index < 2; index++) {
            boot_resource_probe_finalize(index);
        }
        boot_resource_probe_finalize(15);
        boot_resource_probe_finalize(14);
        MENU->phase++;
        break;
    }
    return result;
}
