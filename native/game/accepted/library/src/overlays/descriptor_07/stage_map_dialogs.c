/*
 * Stage map messages and two choice dialogs.
 *
 * Both update functions share Dialog134 at D_801ED540. An id of -1
 * means idle. The first call captures the arguments and opens panels.
 * Later calls poll the existing dialog. Keep the substitution strings
 * alive until drawing finishes.
 *
 * To add a command choice, route its id to stage_map_update_choice_dialog
 * in stage_map_handle_command_dialog_response and supply a label triple
 * below. Keep expanded lines and option strings under 0x100 bytes so
 * the cleared draw buffers retain a terminating zero.
 */
#include "common/bcopy.h"
#include "game/combat_draw_commands.h"
#include "game/dialog134.h"
#include "game/panel_constructor.h"
#include "game/scenario_loader_draw.h"

s32 D_801F0B40;
struct { s32 y; } D_801F0B48;

extern u16 *D_801F0CA0;
extern u16 *D_800C4BDC;
/*
 * Each triple holds a message id followed by two indices into D_801ED494.
 * Only 0x1C uses the first label pair. The search has no end marker.
 */
static s32 D_801ED4A4[] = {
    0x1C, 0, 1,
    0x1D, 2, 3,
    0x1E, 2, 3,
    0x23, 2, 3,
    0x2F, 2, 3,
    0x35, 2, 3,
    0x55, 2, 3,
    0x56, 2, 3,
    0x65, 2, 3,
    0x73, 2, 3,
    0x7C, 2, 3,
    0x7D, 2, 3,
    0x80, 2, 3,
};

extern signed char *D_801ED494[];
extern u8 D_8019EE40[];
extern u16 *D_800C4C4C;
extern signed char *D_801ED584;
extern signed char *D_801ED588;
extern s32 D_801ED598;
extern s32 D_801ED59C;
extern u8 D_801ED5A0;
extern u8 D_801ED5A4;
extern u8 *D_801ED290[];

void D_8017C384(Panel *w);
void D_8020CDA0(s32 se);
void bzero(void *p, s32 n);
void D_80179034(void *s, s32 x, s32 y);
void D_8017C4B4(int a);
s32 D_8017B550(u8 c);
void D_80201384(s32 a, s32 b, s32 c, s32 d);
void D_8020D780(s32 x, s32 y);
void D_8020DAA8(s32 x, s32 y);
void D_801818A0(s32 x, s32 y);
u8 D_801793E4(u8 c, s32 a);
extern u8 func_0004f2e4(u8, s32);

static void func_001354FC(Dialog134 *dialog, s32 *rectangles);
static s32 func_00135670(s32 a);

/* === Panel creation and input === */
/*
 * Show message id with substitutions a, b and c. The d byte selects an
 * extra drawing path and x2 overrides the top unless it is -1. Return 2
 * on opening or while waiting. Once field26 is zero, close and return 1
 * for D_801F0CA0[0] or 3 for D_801F0CA0[1]. The first mask wins ties.
 */
s32 stage_map_update_message_dialog(s32 id, void *a, void *b, void *c, s32 d, s32 x2) {
    if (D_801ED540.id == -1) {
        D_801ED540.d = d;
        D_801ED540.id = id;
        D_801ED540.a = a;
        D_801ED540.b = b;
        D_801ED540.c = c;
        D_801F0B40 = 0;
        D_801ED540.x2 = x2;
        stage_map_layout_dialog(&D_801ED540);
        D_801ED540.win = D_8017BFB0(4, 0, stage_map_draw_dialog_text, D_801ED540.x,
                                                  D_801ED540.y, D_801ED540.w,
                                                  D_801ED540.h, D_801ED540.x2,
                                                  D_801ED540.y2, D_801ED540.w2,
                                                  D_801ED540.h2);
        return 2;
    }
    if (D_801ED540.win->field26 == 0) {
        if ((*D_800C4BDC & D_801F0CA0[0]) || (*D_800C4BDC & D_801F0CA0[1])) {
            D_8020CDA0(6);
            D_8017C384(D_801ED540.win);
            D_801ED540.id = -1;
            return (*D_800C4BDC & D_801F0CA0[0]) ? 1 : 3;
        }
    }
    return 2;
}

/*
 * Open the message and its options using the same text and placement
 * arguments. A nonzero sel starts on row 1. The return codes match the
 * message dialog. Only return 1 commits the row to D_8019EE40[0].
 * Return 3 leaves the previous result in place.
 */
s32 stage_map_update_choice_dialog(s32 id, void *a, void *b, void *c, s32 sel, s32 d, s32 x2) {
    s32 r[8];
    if (D_801ED540.id == -1) {
        s32 k;
        D_801ED540.d = d;
        D_801ED540.id = id;
        D_801ED540.a = a;
        D_801ED540.b = b;
        D_801ED540.c = c;
        /* The lookup returns the word offset of the id. The next two words index labels. */
        k = func_00135670(id);
        D_801ED540.opt0 = D_801ED494[D_801ED4A4[k + 1]];
        D_801ED540.opt1 = D_801ED494[D_801ED4A4[k + 2]];
        D_801F0B40 = 0;
        D_801ED540.sel = sel != 0;
        D_801ED540.x2 = x2;
        stage_map_layout_dialog(&D_801ED540);
        func_001354FC(&D_801ED540, r);
        D_801ED540.win = D_8017BFB0(4, 0, stage_map_draw_dialog_text, D_801ED540.x,
                                                  D_801ED540.y, D_801ED540.w,
                                                  D_801ED540.h, D_801ED540.x2,
                                                  D_801ED540.y2, D_801ED540.w2,
                                                  D_801ED540.h2);
        D_801ED540.win2 = D_8017BFB0(4, 0, stage_map_draw_dialog_choices, r[0], r[1], r[2], r[3], r[4],
                                                   r[5], r[6], r[7]);
        return 2;
    }
    /* Both panels must be ready. Closing takes precedence over navigation. */
    if (D_801ED540.win->field26 == 0 && D_801ED540.win2->field26 == 0) {
        if ((*D_800C4BDC & D_801F0CA0[0]) || (*D_800C4BDC & D_801F0CA0[1])) {
            D_8017C384(D_801ED540.win);
            D_8017C384(D_801ED540.win2);
            D_801ED540.id = -1;
            if (*D_800C4BDC & D_801F0CA0[0]) {
                s32 se;
                if (D_801ED540.sel == 0) {
                    D_8019EE40[0] = 0;
                    se = 6;
                } else {
                    D_8019EE40[0] = 1;
                    se = 1;
                }
                D_8020CDA0(se);
                return 1;
            }
            D_8020CDA0(1);
            return 3;
        } else {
            /*
             * Navigation reads a separate input word. If both directions
             * are present, 0x800 takes priority and selects row zero.
             */
            u16 pad = *D_800C4C4C;
            if (pad & 0x800) {
                if (D_801ED540.sel != 0) {
                    D_801ED540.sel = 0;
                    D_8020CDA0(2);
                }
            } else if (pad & 0x400) {
                if (D_801ED540.sel != 1) {
                    D_801ED540.sel = 1;
                    D_8020CDA0(2);
                }
            }
        }
    }
    return 2;
}

/* === Text expansion and choice rendering === */
/*
 * Use the panel's alpha at index and its current Y, but place each line
 * relative to the final left edge. Expand the message one line at a time
 * using byte lengths recorded by stage_map_layout_dialog.
 */
void stage_map_draw_dialog_text(Panel *panel, s32 index) {
    Dialog134 *dialog = &D_801ED540;

    if (PANEL_ALPHA(panel, index) != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        s32 line;
        s32 length;
        s32 text_y;
        u8 *cursor;
        u8 *start;
        signed char *dst;
        signed char buffer[0x100];
        g_display_list_cursor->first = 0xE7000000;
        g_display_list_cursor->second = 0;
        g_display_list_cursor++;
        line = 0;
        D_8017C4B4(PANEL_ALPHA(panel, index));
        cursor = dialog->text;
        text_y = y + 4;
        for (start = cursor; line < dialog->lines; line++) {
            /* Copies append no terminator of their own. Leave space in this buffer. */
            bzero(buffer, 0x100);
            dst = buffer;
            length = 0;
            while (1) {
                if (D_8017B550(*cursor)) {
                    s32 c = cursor[1] | (cursor[0] << 8);
                    /* 0x8197 ends the line. The next line starts after both bytes. */
                    if (c == 0x8197) {
                        bcopy(start, dst, length);
                        cursor += 2;
                        break;
                    }
                    /*
                     * Flush literal bytes before inserting a (0x8194),
                     * b (0x8190) or c (0x8193). Skip the token itself.
                     */
                    if (c == 0x8194) {
                        bcopy(start, dst, length);
                        start += length + 2;
                        dst += length;
                        bcopy(dialog->a, dst, dialog->lenA);
                        dst += dialog->lenA;
                        length = 0;
                        cursor++;
                    } else if (c == 0x8190) {
                        bcopy(start, dst, length);
                        start += length + 2;
                        dst += length;
                        bcopy(dialog->b, dst, dialog->lenB);
                        dst += dialog->lenB;
                        length = 0;
                        cursor++;
                    } else if (c == 0x8193) {
                        bcopy(start, dst, length);
                        start += length + 2;
                        dst += length;
                        bcopy(dialog->c, dst, dialog->lenC);
                        dst += dialog->lenC;
                        length = 0;
                        cursor++;
                    } else {
                        length += 2;
                        cursor++;
                    }
                } else if (*cursor == 0) {
                    bcopy(start, dst, length);
                    break;
                } else {
                    length++;
                }
                cursor++;
            }
            D_80179034(buffer, dialog->x2 + 4, text_y);
            text_y += 15;
            start = cursor;
        }
        /*
         * For nonzero d, extend the rectangle 12 pixels upward.
         * Values 1 and 2 choose different draws at the same offset.
         */
        if (dialog->d != 0) {
            D_80201384(PANEL_RECT(panel, 0), PANEL_RECT(panel, 1) - 12,
                       PANEL_RECT(panel, 2), PANEL_RECT(panel, 3));
            g_display_list_cursor->first = 0xE3001001;
            g_display_list_cursor->second = 0x8000;
            g_display_list_cursor++;
            if (dialog->d == 1) {
                D_8020D780(x + 6, y - 10);
            } else if (dialog->d == 2) {
                D_8020DAA8(x + 6, y - 10);
            }
        }
    }
}

/* Draw both labels 15 pixels apart and move the marker beside the selected row. */
void stage_map_draw_dialog_choices(Panel *panel, s32 index) {
    if (PANEL_ALPHA(panel, index) != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        s32 text_x, text_y;
        signed char buffer[0x100];
        g_display_list_cursor->first = 0xE7000000;
        g_display_list_cursor->second = 0;
        g_display_list_cursor++;
        text_y = y + 1;
        D_8017C4B4(PANEL_ALPHA(panel, index));
        /*
         * These addresses correspond to opt0, opt1, len0 and len1
         * in the shared Dialog134. Copy exactly the measured bytes.
         */
        bzero(buffer, 0x100);
        bcopy(D_801ED584, buffer, D_801ED598);
        text_x = x + 0x17;
        D_80179034(buffer, text_x, text_y);
        bzero(buffer, 0x100);
        text_y = y + 0x10;
        bcopy(D_801ED588, buffer, D_801ED59C);
        D_80179034(buffer, text_x, text_y);
        /*
         * D_801ED5A0 holds sel. The low nibble of D_801ED5A4 shifts
         * the marker horizontally and the high nibble selects direction.
         */
        D_801818A0(x + (D_801ED5A4 & 0xF) - 1, text_y + (D_801ED5A0 - 1) * 15 + 2);
        if (D_801ED5A4 & 0xF0) {
            D_801ED5A4++;
            if ((D_801ED5A4 & 0xF) >= 5) {
                D_801ED5A4 &= 0xF;
            }
        } else {
            D_801ED5A4--;
            if (!(D_801ED5A4 & 0xF)) {
                D_801ED5A4 |= 0xF0;
            }
        }
    }
}

/* === Measuring text and placing panels === */
/*
 * Return the substitution byte count and add its pixel width to *w.
 * A glyph measuring 11 consumes two bytes.
 */
static inline s32 TextLen134(u8 *s, s32 *w) {
    s32 n = 0;
    while (*s != 0) {
        s32 c = D_801793E4(*s, 0);
        if (c == 0xB) {
            s++;
            n += 2;
        } else {
            n++;
        }
        s++;
        *w += c;
    }
    return n;
}

/*
 * Measure the expanded message for d and write both panel rectangles.
 * The first is a small opening rectangle. The second stores left, top,
 * right and bottom in x2, y2, w2 and h2. Its width follows the longest
 * line and its height uses a 15 pixel line pitch.
 */
void stage_map_layout_dialog(Dialog134 *d) {
    s32 w0;
    s32 w1;
    s32 w2;
    s32 top;
    u8 *t;
    s32 alt;
    s32 max;
    s32 cur;
    s32 lines;
    s32 x;
    s32 y;
    s32 h;
    s32 right;
    s32 bottom;
    w2 = 0;
    w1 = 0;
    w0 = 0;
    /* Save the incoming vertical override before x2 becomes the left edge. */
    top = d->x2;
    /*
     * Only supplied arguments get fresh lengths. Match them to the
     * substitution codes present in this message.
     */
    if (d->a != 0) {
        d->lenA = TextLen134((u8 *)d->a, &w0);
    }
    if (d->b != 0) {
        d->lenB = TextLen134((u8 *)d->b, &w1);
    }
    if (d->c != 0) {
        d->lenC = TextLen134((u8 *)d->c, &w2);
    }
    t = D_801ED290[d->id];
    alt = 0;
    max = 0;
    cur = 0;
    lines = 1;
    while (*t != 0) {
        if (D_8017B550(*t)) {
            u16 c = t[1] | (t[0] << 8);
            /*
             * Mirror the draw parser. A line break resets width but
             * leaves the current single byte measurement mode intact.
             */
            if (c == 0x8197) {
                lines++;
                if (max < cur) {
                    max = cur;
                }
                cur = 0;
            } else if (c == 0x8194) {
                cur += w0;
            } else if (c == 0x8190) {
                cur += w1;
            } else if (c == 0x8193) {
                cur += w2;
            } else {
                cur += 0xB;
            }
            t++;
        } else if (*t == 0xE) {
            /* 0x0E enables alternate widths until 0x0F resets them. */
            alt = 1;
        } else if (*t == 0xF) {
            alt = 0;
        } else {
            cur += D_801793E4(*t, alt);
        }
        t++;
    }
    if (max < cur) {
        max = cur;
    }
    d->unk04 = max;
    d->lines = lines;
    d->text = D_801ED290[d->id];
    /* Center within 320 by 240 before applying padding and the vertical shift. */
    x = (320 - max) / 2;
    h = lines * 15;
    y = (240 - h) / 2;
    right = 320 - x;
    bottom = 0xEE - y;
    /* Both update functions clear D_801F0B40 for this layout. */
    if (D_801F0B40 == 0) {
        d->y2 = y + 0x21;
        d->x2 = x - 4;
        d->w2 = right + 4;
        d->h2 = bottom + 0x25;
        d->x = 0x9C;
        d->w = 0xA4;
        d->y = d->y2;
        d->h = d->y + 4;
    } else {
        d->x2 = x - 4;
        d->w2 = right + 4;
        /* The alternate layout starts at the saved Y and ends at Y + h + 5. */
        d->y2 = D_801F0B48.y;
        d->h2 = d->y2 + h + 2;
        d->x = (d->x2 + d->w2) / 2 - 4;
        d->w = (d->x2 + d->w2) / 2 + 4;
        d->y = d->y2;
        d->h = d->y2 + 4;
    }
    d->h2 += 3;
    /* Move the top of both rectangles while preserving their heights. */
    if (top != -1) {
        s32 old = d->y2;
        d->y2 = top;
        d->h2 = top + (d->h2 - old);
        d->y = d->y2;
        d->h = d->y + 4;
    }
}

/* Return label bytes and accumulate pixel width, counting width 11 as two bytes. */
static inline s32 measure_option(u8 *text, s32 *width)
{
    s32 length = 0;
    while (*text) {
        s32 glyph_width = func_0004f2e4(*text, 0);
        if (glyph_width == 11) {
            ++text;
            length += 2;
        } else {
            ++length;
        }
        ++text;
        *width += glyph_width;
    }
    return length;
}

/* Reserve 16 pixels to the left of the wider of the two measured options. */
static inline s32 option_left(s32 right, s32 width, s32 second_width)
{
    if (width < second_width) width = second_width;
    return right - width - 16;
}

/*
 * Store the opening and final choice rectangles in eight consecutive
 * words below the message. The uninitialized width sums mean label
 * text alone does not determine the left edge in this C.
 */
static void func_001354FC(Dialog134 *dialog, s32 *rectangles)
{
    /* Retail accumulates into both stack words without clearing them. */
    s32 first_width, second_width;
    s32 left, right, bottom, center;
    dialog->len0 = measure_option((u8 *)dialog->opt0, &first_width);
    dialog->len1 = measure_option((u8 *)dialog->opt1, &second_width);
    right = dialog->w2;
    /* The 22 pixel inset here combines with the 16 in option_left. */
    left = option_left(right - 22, first_width, second_width);
    bottom = dialog->h2;
    center = (left + right) / 2;
    *rectangles++ = center - 2;
    *rectangles++ = bottom + 1;
    *rectangles++ = center + 2;
    *rectangles++ = bottom + 3;
    *rectangles++ = left;
    *rectangles++ = bottom + 1;
    *rectangles++ = right;
    *rectangles = bottom + 37;
}

/* Return the matching triple's word offset. Callers must supply a listed id. */
static s32 func_00135670(s32 a) {
    s32 *p = D_801ED4A4;
    s32 i = 0;
    while (*p != a) {
        p += 3;
        i += 3;
    }
    return i;
}
