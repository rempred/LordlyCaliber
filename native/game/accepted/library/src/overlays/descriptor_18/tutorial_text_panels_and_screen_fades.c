/*
 * Display tutorial and campaign menu text, class sprites and selection prompts.
 * Advance ScriptResource text by tokens and apply rectangular or full-screen
 * fades to the surrounding UI.
 */
#include "common/bcopy.h"
#include "common/types.h"
#include "game/class_sprite.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/panel_constructor.h"
#include "game/panel_list_aliases.h"
#include "game/scenario_panel_rect.h"
#include "game/sound_channel_services.h"
#include "game/sound_loader_calls.h"
#include "overlays/descriptor_18_clip_rect.h"
#include "overlays/descriptor_18_panels.h"
#include "overlays/descriptor_18_script_text.h"
#include "overlays/descriptor_18_text_tokens.h"

typedef struct { s32 used; u8 b[0x58]; } ScriptRes;

typedef struct {
    u8 pad[0xC8];
    u8 *image, *palette;
} PanelTextures;

typedef struct {
    void *base;
    u16 *pixels;
} ScriptSpriteSlots;

typedef struct { u8 b; u8 pad[31]; } Rec32;

u16 D_8022A4D8;
u16 D_8022A4DA;
u16 D_8022A4DC;
u16 D_8022A4DE;
ScriptResource D_8022A4E0[4];
ScriptResource *D_8022A650;
void *D_8022A654;
s16 D_8022A718;
s16 D_8022A71A;
s16 D_8022A71C;
s16 D_8022A71E;
s32 D_8022A838;

extern void *D_8022A4C0[];
extern const CombatDrawCommand D_8022A030[];
extern u32 D_8022A4C8[];
extern u32 D_8022A4CC[];
extern u32 D_8022A4D0[];
extern u32 D_8022A4D4[];
extern const CombatDrawCommand D_8022A068[];
extern u32 D_8022A4C4[];
extern const char *const D_8022A090[];
extern u16 D_800E79B0;
extern u16 D_800E9BE4;
extern const u8 D_8022A0A8;
extern SoundChannel D_800EB1F0;

extern const CombatDrawCommand D_8022A0B0[];
extern u8 D_8022A658[];
extern Rec32 D_8022A6A1[];
extern s16 D_8022A724;
extern s16 D_8022A726;
extern s16 D_8022A728;
extern s16 D_8022A72A;
extern CombatDrawCommand *gTitleCardDisplayListCursor;

#define TITLE_COMMAND(a, b) { \
    CombatDrawCommand *command = gTitleCardDisplayListCursor++; \
    command->first = (a); \
    command->second = (b); \
}

extern u8 D_8022A821;
extern const CombatDrawCommand D_8022A0D0[];
extern u8 D_8022A827;
extern u8 D_8022A824;
extern s16 D_8022A826;
extern u8 D_8022A820;
extern u8 D_8022A834;
extern s16 D_8022A832;
extern u8 D_8022A833;

void *resource_free(void *p);
unsigned int resource_read_header_size(unsigned int id);
void *resource_dma_read(void *dst, unsigned int id);
void func_0004ef34(void *, s32, s32);
void panel_draw_selection_cursor(s32, s32);
void func_001BA074(u16, u8);
void func_00052284(Panel *);
void func_000523b4(s32);
void func_00054164(void *, u8, u8, s32, s32, s32);
void *resource_alloc(u32);
void *resource_load_decompressed(unsigned int id);
u16 func_0004f3c8(s8 *);

static void func_001C2CE4(Panel *panel, s32 index);

#define SUBPIXEL(pixel) ((u32)(s32)((pixel) * 4.0f) & 0xFFF)

#define PICTURE_RECT(x0, y0, x1, y1, s, t) { \
    COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe7, 24, 8), 0); \
    { \
        CombatDrawCommand *rectangle = g_display_list_cursor++; \
        rectangle->first = COMBAT_DRAW_FIELD(0xe4, 24, 8) | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x1)), 12, 12) | \
                           COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y1)), 0, 12); \
        rectangle->second = COMBAT_DRAW_FIELD(0, 24, 3) | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x0)), 12, 12) | \
                            COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y0)), 0, 12); \
        COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe1, 24, 8), \
            COMBAT_DRAW_FIELD((PANEL_QUARTER(x0) < 0 ? (s16)(s) - PANEL_NEGATIVE(PANEL_DELTA(x0, 1 << 10)) : (s)), 16, 16) | \
            COMBAT_DRAW_FIELD(((t) << 5) - PANEL_CLIP(y0, (y0) << 2, 1 << 10), 0, 16)); \
        COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xf1, 24, 8), \
            COMBAT_DRAW_FIELD(1 << 10, 16, 16) | COMBAT_DRAW_FIELD(1 << 10, 0, 16)); \
    } \
    COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe7, 24, 8), 0); \
}

#define SET_RECT_ORIGIN(rect, x, y) do { \
    (rect).y0 = (y); \
    (rect).x0 = (x); \
} while (0)

void func_001BDE70(void)
{
    s32 n = 6;
    s32 *tbl;
    s32 i;
    i = (s32)resource_read_header_size(0x21C2F70);
    if (i / 4 != n) {
        for (;;) {
        }
    }
    tbl = resource_dma_read(0, 0x21C2F70);
    for (i = 0; i < n; i++) {
        D_8022A4C0[i] = resource_dma_read(0, tbl[i]);
    }
    resource_free(tbl);
}

void func_001BDF2C(void)
{
    s32 i;
    s32 n = 6;
    for (i = 0; i < n; i++) {
        resource_free(D_8022A4C0[i]);
        D_8022A4C0[i] = 0;
    }
}

void func_001BDF84(s16 left, s16 top, s16 right, s16 bottom)
{
    CombatDrawCommand *scissor;
    if (left < 0) left = 0;
    else if (left > 320) left = 320;
    if (top < 0) top = 0;
    else if (top > 240) top = 240;
    if (right < 0) right = 0;
    else if (right > 320) right = 320;
    if (bottom < 0) bottom = 0;
    else if (bottom > 240) bottom = 240;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    scissor = g_display_list_cursor++;
    scissor->first = 0xED000000 | SUBPIXEL(left < 0 ? 0 : left) << 12 |
                     SUBPIXEL(top < 0 ? 0 : top);
    scissor->second = (right == 320 ? 0x4FC000 : SUBPIXEL(right) << 12) |
                      (bottom == 240 ? 0x3BC : SUBPIXEL(bottom));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_001BE168(Panel *panel, s32 index)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A030);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_8022A4C8[0]);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8022A4CC[0]);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07018060);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0x18060);
    COMBAT_DRAW_PAIR(0xF2000000, 0xFC0FC);
    PANEL_RECT(panel->field2C - 2, panel->field30 - 2, panel->field34 + 2, panel->field38 + 2, 0, 0);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_8022A4D0[0]);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8022A4D4[0]);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07090240);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0703F800);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400200, 0x90240);
    COMBAT_DRAW_PAIR(0xF2000000, 0x3C03C);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x1C01C);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    PANEL_RECT(panel->field2C, panel->field30 - 7, panel->field34, panel->field38, 7, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    PANEL_RECT(panel->field2C - 7, panel->field30 - 7, panel->field2C, panel->field38, 0, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x1C03C);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    PANEL_RECT(panel->field2C - 7, panel->field38, panel->field34, panel->field38 + 7, 0, 8);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x3C03C);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    PANEL_RECT(panel->field34, panel->field38, panel->field34 + 7, panel->field38 + 7, 8, 8);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x3C01C);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    PANEL_RECT(panel->field34, panel->field30 - 7, panel->field34 + 7, panel->field38, 8, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

static void func_001BEF0C(Panel *panel, s32 index)
{
    func_001BE168(panel, index);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A068);
    COMBAT_DRAW_PAIR(0xFA000000, ((u8 *)panel)[0x19]);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_8022A4C0[0]);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8022A4C4[0]);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07090270);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0713F19A);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400A00, 0x00090270);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0013C03C);
    PANEL_RECT(panel->field2C, panel->field30 - 12, panel->field2C + 72, panel->field30 + 4, 0, 0);
}

ScriptRes *func_001BF274(u32 i)
{
    if (i >= 4) {
        for (;;) {
        }
    }
    return (ScriptRes *)&D_8022A4E0[i];
}

s32 func_001BF2A8(void)
{
    s32 i;
    for (i = 0; i < 4; i++) {
        if (D_8022A4E0[i].panel != 0) {
            return 1;
        }
    }
    return 0;
}

void func_001BF2E0(Panel *panel, s32 index)
{
    s16 y;
    u32 line;
    s32 slot;
    ScriptResource *resource;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A068);
    COMBAT_DRAW_PAIR(0xFA000000, ((u8 *)panel)[0x19]);
    y = panel->field30;
    for (line = 0; line < 2; line++) {
        func_0004ef34((void *)D_8022A090[line], panel->field2C + 20, y);
        y += 20;
    }
    if (panel->field26 == 0) {
        resource = 0;
        for (slot = 0; slot < 4; slot++) {
            if (D_8022A4E0[slot].panel && D_8022A4E0[slot].selection_panel == panel) {
                resource = &D_8022A4E0[slot];
                break;
            }
        }
        panel_draw_selection_cursor(panel->field2C, panel->field30 + resource->selection * 20 + 4);
    }
}

Panel *func_001BF41C(u8 id, s16 x, s16 y, u8 mode)
{
    s16 x0 = x, y0 = y, x1 = x - 4, y1 = y + 4;
    s16 x2 = x - 60, y2 = y, x3 = x, y3 = y + 40;
    PanelCallback callback;
    u8 flags;
    if (mode) {
        callback = func_001C2CA8;
        flags = 3;
    } else {
        flags = 0;
        callback = func_001BF2E0;
    }
    return func_00051eb0(id | 0x5300, flags, callback, x0, y0, x1, y1, x2, y2, x3, y3);
}

void func_001BF4DC(void)
{
    u16 pa = D_8022A4DC;
    u16 a = D_800E79B0;
    u16 pb = D_8022A4DE;
    u16 b = D_800E9BE4;
    D_8022A4D8 = a & ~pa;
    D_8022A4DC = a;
    D_8022A4DA = b & ~pb;
    D_8022A4DE = b;
}

int func_001BF530(void *state)
{
    return ((ScriptResource *)state)->state == 5;
}

void func_001BF540(u8 *data, s32 text)
{
    ScriptResource *record = (ScriptResource *)data;
    u32 i;

    record->text = (u8 *)text;
    record->cursor = 0;
    record->tick = 0;
    record->used = 0;
    record->line = 0;
    for (i = 0; i < 4; i++) {
        record->rows[i] = 0;
    }
    record->scroll = 0;
    record->total_lines = 0;
    if (record->state != 0 && record->state < 17) {
        record->state = 1;
    }
}

s32 func_001BF59C(u8 *c)
{
    s32 n;
    s32 i;
    u8 buf[16];
    if (c[0] == 0) {
        return 0;
    }
    if (func_00051450(c[0])) {
        n = 2;
        if (c[0] == D_8022A098 && c[1] == D_8022A099 && c[2] == D_8022A09C &&
            c[3] == D_8022A09D) {
            n = 4;
        }
        return n;
    }
    n = 1;
    if (c[0] == D_8022A0A4) {
        for (i = 1; c[i] != D_8022A0A8; i++) {
            n++;
        }
        n++;
    }
    return n;
}

static __inline__ s32 decimal_pair(const u8 *digits)
{
    s32 tens = digits[0];
    s32 units = digits[1];
    return (tens - '0') * 10 + (units - '0');
}

s32 func_001BF674(ScriptResource *record)
{
    s32 result = 0, line_ended = 0, bytes;
    u32 row_offset = (u8 *)record->rows - (u8 *)record;
    u8 *line_base = (u8 *)record + record->line * sizeof(*record->rows);
    u8 **row = (u8 **)(line_base + row_offset);
    if (!*row) {
        *row = record->buffer + record->used;
        record->buffer[record->used] = 0;
    }
    while (token_kind(record->text + record->cursor) == 5) {
        bytes = func_001BF59C(record->text + record->cursor);
        for (; bytes > 0; --bytes) record->buffer[record->used++] = record->text[record->cursor++];
        if (record->used >= record->capacity - 4) for (;;) {}
    }
    bytes = func_001BF59C(record->text + record->cursor);
    switch (token_kind(record->text + record->cursor)) {
    case 0: break;
    case 1:
        for (; bytes > 0; --bytes) record->buffer[record->used++] = record->text[record->cursor++];
        record->buffer[record->used] = 0;
        break;
    case 2:
        record->cursor += bytes;
        record->buffer[record->used++] = 0;
        line_ended = 1;
        record->line++;
        result = 1;
        record->total_lines++;
        if (record->line >= 4) result = 2;
        break;
    case 3:
        record->cursor += bytes;
        record->delay = decimal_pair(record->text + record->cursor);
        record->cursor += 2;
        break;
    case 4: result = 4; break;
    }
    if (record->line && record->line >= record->lines) result = 2;
    if (!record->text[record->cursor]) {
        if (!line_ended) record->total_lines++;
        if (record->total_lines % record->lines)
            record->total_lines = (record->total_lines / record->lines + 1) * record->lines;
        result = 3;
        record->buffer[record->used] = 0;
    }
    if (record->used >= record->capacity - 4) for (;;) {}
    return result;
}

void func_001BFB2C(ScriptResource *record)
{
    s32 row, cursor, kind, size;
    s32 scroll;
    record->used = 0;
    for (row = 0; (u32)row < 4; row++) record->rows[row] = 0;
    scroll = record->scroll;
    row = 0;
    cursor = 0;
    while (scroll != row) {
        kind = token_kind(record->text + cursor);
        row += kind == 2;
        cursor += func_001BF59C(record->text + cursor);
    }
    for (row = 0; row < record->lines; row++) {
        kind = token_kind(record->text + cursor);
        if (kind == 0) break;
        record->rows[row] = record->buffer + record->used;
        for (;;) {
            kind = token_kind(record->text + cursor);
            size = func_001BF59C(record->text + cursor);
            if (kind == 2) { cursor += size; record->buffer[record->used++] = 0; break; }
            if (kind == 1) {
                for (; size > 0; size--) record->buffer[record->used++] = record->text[cursor++];
            } else if (kind == 0) { record->buffer[record->used++] = 0; break; }
            else if (kind == 5) {
                for (; size > 0; size--) record->buffer[record->used++] = record->text[cursor++];
            } else cursor += size;
        }
    }
}

static __inline__ void update_state(ScriptResource *record, s32 result)
{
    switch (result) {
    case 2: record->state = 2; break;
    case 3: record->state = 4; break;
    case 4: record->state = 12; break;
    }
}

static __inline__ Panel *selection_panel(u8 id, s16 x, s16 y, u8 mode)
{
    s16 x0 = x, y0 = y, x1 = x - 4, y1 = y + 4;
    s16 x2 = x - 60, y2 = y, x3 = x, y3 = y + 40;
    PanelCallback callback;
    u8 flags;
    if (mode) {
        callback = func_001C2CA8;
        flags = 3;
    } else {
        flags = 0;
        callback = func_001BF2E0;
    }
    return func_00051eb0(id | 0x5300, flags, callback, x0, y0, x1, y1, x2, y2, x3, y3);
}

void func_001BFF9C(ScriptResource *record)
{
    s32 result;
    u32 line;
    switch (record->state) {
    case 0:
        if (!(record->flags & 2) || !record->panel->field26) record->state = 1;
        break;
    case 1:
        if (record->flags & 2) {
            if (D_8022A4D8 & 0x8000) {
                do { result = func_001BF674(record); } while (!result);
                update_state(record, result);
            } else if (record->delay) record->delay--;
            else if (++record->tick >= record->interval) {
                record->tick = 0;
                update_state(record, func_001BF674(record));
                func_0003fb94(&D_800EB1F0, 26);
            }
        } else {
            do { result = func_001BF674(record); } while (result < 2);
            update_state(record, result);
        }
        break;
    case 2:
    case 4:
        record->state++;
        break;
    case 6:
        if (!record->text[record->cursor]) record->state = 17;
        else {
            record->line = 0;
            record->used = 0;
            for (line = 0; line < 4; line++) record->rows[line] = 0;
            record->state++;
        }
        break;
    case 7:
        record->state = 1;
        break;
    case 12:
        if (!record->panel->field26) {
            record->selection_panel = selection_panel(record->index, record->panel->field34, record->panel->field38 - 8, !(record->flags & 0x20));
            if (record->order) func_001BA074(record->index | 0x5300, record->order + 1);
            record->state++;
        }
        break;
    case 13:
        if (!record->selection_panel->field26) record->state++;
        break;
    case 15:
        record->previous_selection = record->selection;
        D_8022A838 = record->selection;
        func_00052284(record->selection_panel);
        record->state++;
        break;
    case 16:
        if (!panel_find_by_id(record->index | 0x5300)) record->state = 17;
        break;
    case 17:
        if (record->flags & 4) func_00052284(record->panel);
        else panel_destroy(record->panel);
        record->state++;
        break;
    case 18: break;
    }
}

void func_001C0344(ScriptResource *record)
{
    s32 moved;
    if (record->state >= 17 || (record->options & 1) || record->panel->field26) return;
    record->scroll_active = 0;
    switch (record->state) {
    case 8:
        if (!(D_8022A4DE & 0x10)) {
            record->state = 10;
            break;
        }
        moved = 0;
        if (D_8022A4DE & 0x800) {
            if (record->scroll) {
                record->scroll--;
                moved = 1;
            }
        } else if (D_8022A4DE & 0x400) {
            if (record->scroll + record->lines < record->total_lines) {
                record->scroll++;
                moved = 1;
            }
        }
        if (moved) {
            func_0003fb94(&D_800EB1F0, 2);
            func_001BFB2C(record);
            record->repeat = 0;
            record->state++;
        }
        record->scroll_active = 1;
        break;
    case 9:
        if (!(D_8022A4DE & 0x10)) {
            record->state = 10;
            break;
        }
        if (++record->repeat >= 3) record->state--;
        record->scroll_active = 1;
        break;
    case 10:
        if (D_8022A4DE & 0x10) record->state = 8;
        else if (record->scroll + record->lines < record->total_lines) {
            func_0003fb94(&D_800EB1F0, 2);
            record->scroll++;
            func_001BFB2C(record);
            record->state++;
        } else record->state = record->saved_state;
        break;
    case 11:
        record->state--;
        break;
    case 3:
    case 5:
        if (D_8022A4D8 & 0x8000) {
            if (record->state != 5 || !(*(volatile u8 *)&record->flags & 0x80)) record->state = 6;
        } else {
            u8 total = record->total_lines;
            u8 visible = record->lines;
            if (visible < total && !(record->flags & 0x40) && (D_8022A4DE & 0x10)) {
                record->scroll = total - visible;
                record->saved_state = record->state;
                record->state = 8;
            }
        }
        break;
    case 14:
        if (D_8022A4DA & 0x8000) record->state = 15;
        else if (D_8022A4DA & 0x4000) { record->selection = 1; record->state = 15; }
        else if (D_8022A4DA & 0x800) record->selection++;
        else if (D_8022A4DA & 0x400) record->selection--;
        record->selection &= 1;
        break;
    }
}

static const u8 D_8022A1D8[] = "{c0}";
static const u8 D_8022A1E0[4] = { 0, 0, 1, 1 };
static const u8 padA1E4[12] = { 0 };

static __inline__ ScriptResource *find_resource_panel(Panel *panel)
{
    ScriptResource *record = 0;
    s32 slot;
    for (slot = 0; slot < 4; slot++) {
        if (D_8022A4E0[slot].panel && D_8022A4E0[slot].panel == panel) {
            record = &D_8022A4E0[slot];
            break;
        }
    }
    return record;
}

void func_001C061C(Panel *panel, s32 index)
{
    ScriptResource *record = find_resource_panel(panel);
    u32 line;
    if (!record) for (;;) {}
    if (record->flags & 0x20) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_000523b4(panel->field18);
    } else func_001BEF0C(panel, index);
    func_001BDF84(panel->field2C - 4, panel->field30 - 4, panel->field34 + 4, panel->field38 + 4);
    for (line = 0; line < 4; line++) {
        if (record->rows[line]) func_0004ef34(record->rows[line], panel->field2C + (s16)record->field20,
                                            panel->field30 + (s16)record->field14 + line * 15);
    }
    func_0004ef34((void *)D_8022A1D8, 0, 0);
    if (record->state == 3 && !(record->flags & 8)) {
        PanelList *list;
        s32 x, y;
        s32 frame;
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        list = g_panel_list;
        COMBAT_DRAW_PAIR(0xFD100000, (u32)(((PanelTextures *)list)->palette + 0xA0));
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(((PanelTextures *)list)->image + 0xB20));
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x070FF200);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5400800, 0);
        COMBAT_DRAW_PAIR(0xF2000000, 0xFC03C);
        frame = (list->fieldD0 >> 2) & 3;
        if (record->flags & 0x20) x = panel->field34 - 16; else x = panel->field34 - 11;
        if (record->flags & 0x20) y = panel->field38 - 18; else y = panel->field38 - 16;
        PANEL_RECT(x, y, x + 15, y + 15, frame * 16, 0);
    }
    if (record->picture) {
        s32 texture_s;
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A0B0);
        COMBAT_DRAW_PAIR(0xFD100000, (u32)record->palette);
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFD500000, (u32)record->picture);
        COMBAT_DRAW_PAIR(0xF5500000, 0x07098160);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x073BF19A);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5480A00, 0x98160);
        COMBAT_DRAW_PAIR(0xF2000000, 0x9C0BC);
        texture_s = record->flags & 1 ? -1280 : 0;
        PICTURE_RECT(panel->field2C + record->picture_x, panel->field30 + record->picture_y,
                     panel->field2C + record->picture_x + 40, panel->field30 + record->picture_y + 48,
                     texture_s, 0);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (record->scroll_active) {
        s32 max_scroll = record->total_lines - record->lines;
        func_00054164(panel, record->scroll, max_scroll,
                      panel->field34 - 6, panel->field30, panel->field38 - 6);
    }
}

inline void func_001C0F10(s32 i)
{
    ScriptResource *record;
    if (i >= 4) {
        for (;;) {
        }
    }
    record = &D_8022A4E0[i];
    if (record->prev) {
        record->prev->next = record->next;
    } else {
        D_8022A650 = record->next;
    }
    if (record->next) {
        record->next->prev = record->prev;
    }
    if (record->buffer) {
        resource_free(record->buffer);
        record->buffer = 0;
    }
    if (record->picture) {
        resource_free(record->picture);
        record->picture = 0;
    }
    record->panel = 0;
}

void func_001C0FC8(u8 *data, s32 cls, s32 variant, s32 flags)
{
    ScriptResource *record = (ScriptResource *)data;
    ScriptSpriteSlots *sprite = (ScriptSpriteSlots *)&record->picture;

    record->flags |= flags;
    sprite->base = class_load_sprite(cls, variant, &sprite->pixels);
    record->picture_x = 2;
    record->field14 = 2;
    record->picture_y = 2;
    record->field20 = record->picture_x + 0x2C;
}

void func_001C1024(u32 i, s32 v)
{
    if (i >= 4) {
        for (;;) {
        }
    }
    D_8022A4E0[i].order = v;
    func_001BA074(i | 0x5200, v);
}

s32 func_001C1078(s32 i)
{
    void *o = panel_find_by_id(i | 0x5200);
    if (o == 0) {
        func_001C0F10(i);
    }
    return o == 0;
}

u8 *func_001C1158(s32 index, u8 *text, s32 flags, s16 left, s16 top, s16 right, s16 bottom,
                  s16 end_left, s16 end_top, s16 end_right, s16 end_bottom) {
    u8 mode;
    s16 spacing;
    ScriptResource *record, *last, *cursor;
    if ((u32)index >= 4) for (;;) {}
    record = &D_8022A4E0[index];
    if (record->panel) for (;;) {}
    bzero(record, sizeof(*record));
    last = 0;
    cursor = D_8022A650;
    if (cursor) {
        while (cursor->next) cursor = cursor->next;
        last = cursor;
    }
    if (last) last->next = record;
    else D_8022A650 = record;
    record->selection = 1;
    record->previous_selection = -1;
    record->interval = 1;
    record->index = index;
    record->flags = flags;
    record->text = text;
    record->field14 = flags & 0x20 ? 3 : 2;
    spacing = 2;
    if (flags & 0x20) spacing = 4;
    record->field20 = spacing;
    record->lines = (end_bottom - end_top) / 15;
    if (!record->lines) record->lines++;
    else if (record->lines > 4) record->lines = 4;
    record->capacity = 512;
    record->buffer = resource_alloc(record->capacity);
    bzero(record->buffer, record->capacity);
    mode = 3;
    if (flags & 0x20) mode = 8;
    record->panel = func_00051eb0(index | 0x5200, mode, func_001C061C,
                                  left, top, right, bottom, end_left, end_top, end_right, end_bottom);
    D_8022A838 = -1;
    return (u8 *)record;
}

void func_001C13E0(void)
{
    ScriptResource *n = D_8022A650;
    ScriptResource *last = 0;
    s32 i;
    if (n != 0) {
        while (n->next != 0) {
            n = n->next;
        }
        last = n;
    }
    if (last != 0) {
        func_001C0344(last);
    }
    for (i = 0; i < 4; i++) {
        if (D_8022A4E0[i].panel != 0) {
            func_001BFF9C(&D_8022A4E0[i]);
        }
    }
}

void func_001C1488(void)
{
    s32 i;
    void *o;
    for (i = 0; i < 4; i++) {
        o = panel_find_by_id(i | 0x5200);
        if (o != 0) {
            panel_destroy(o);
        }
        func_001C0F10(i);
    }
}

void func_001C156C(void)
{
    bzero(D_8022A4E0, 0x170);
    D_8022A650 = 0;
    D_8022A4DE = 0;
    D_8022A4DC = 0;
    D_8022A4DA = 0;
    D_8022A4D8 = 0;
    D_8022A838 = -1;
}

static __inline__ ScriptPanel *find_script_panel(Panel *panel)
{
    ScriptPanel *record = 0;
    s32 slot;
    for (slot = 0; slot < 4; slot++) {
        if (D_8022A698[slot].panel && D_8022A698[slot].panel == panel) {
            record = &D_8022A698[slot];
            break;
        }
    }
    return record;
}

void func_001C15C4(Panel *panel, s32 index)
{
    ScriptPanel *record = find_script_panel(panel);
    s16 left;
    s16 top;
    u16 center_y;
    if (!record) for (;;) {}
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A030);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A068);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_8022A658);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFA000000, (u8)record->current_alpha);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8022A654);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07098050);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x07167400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400400, 0x98050);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C0B0);
    left = record->x - record->current_width / 2;
    center_y = record->y;
    top = center_y - 11;
    PANEL_RECT(left, top, left + record->current_width, center_y + 10, 0, 24);
    top -= 3;
    PANEL_RECT(left - 16, top, left, top + 24, 0, 0);
    PANEL_RECT(left + record->current_width, top, left + record->current_width + 16, top + 24, 16, 0);
    func_000523b4(record->current_alpha);
    left = record->x - record->current_width / 2;
    func_001BDF84(left, record->y - 11, left + record->current_width, record->y + 10);
    func_0004ef34((void *)D_8022A1D8, 0, 0);
    func_0004ef34(record->text, record->x - record->width / 2 + 8, record->y - 8);
}

static inline ScriptPanel *Rec698Find(s32 id)
{
    ScriptPanel *r = 0;
    s32 i;
    for (i = 0; i < 4; i++) {
        if (D_8022A698[i].panel != 0 && D_8022A698[i].panel == (Panel *)id) {
            r = &D_8022A698[i];
            break;
        }
    }
    return r;
}

void func_001C1D00(Panel *panel, s32 index)
{
    ScriptPanel *r = Rec698Find((s32)panel);
    u16 x;
    if (r == 0) {
        for (;;);
    }
    func_000523b4(r->current_alpha);
    x = (u16)r->x - r->current_width / 2;
    func_001BDF84(x, (u16)r->y - 11, x + r->current_width, (u16)r->y + 10);
    func_0004ef34((void *)D_8022A1D8, 0, 0);
    func_0004ef34(r->text, r->x - r->width / 2 + 8, r->y - 8);
}

void func_001C1DF4(void)
{
    s32 i;
    ScriptPanel *r;
    Panel *n;
    s32 st;
    for (i = 0; i < 4; i++) {
        r = &D_8022A698[i];
        if (r->panel == 0) {
            continue;
        }
        st = r->state;
        if (st != 0) {
            if (st < 3) {
                if (++r->field1C >= 10) {
                    r->field1C = 10;
                    r->current_width = r->target_width;
                    r->current_alpha = r->target_alpha;
                    if (r->state == 1) {
                        r->state = 0;
                    } else {
                        r->state = 3;
                    }
                } else {
                    r->current_width = r->field12 + (r->target_width - r->field12) * r->field1C / 10;
                    r->current_alpha = r->field18 + (r->target_alpha - r->field18) * r->field1C / 10;
                }
            }
        }
        if (!(r->flags & 2)) {
            continue;
        }
        n = r->panel;
        n->field2C = r->x - r->current_width / 2;
        n->field30 = r->y - 11;
        n->field34 = n->field2C + r->current_width;
        n->field38 = n->field30 + 0x15;
        panel_set_rect_vertices(n, (s16)n->field2C, (s16)n->field30, (s16)n->field34, n->field38);
    }
}

void func_001C1F98(s32 i)
{
    void *o;
    if (i >= 4) {
        for (;;) {
        }
    }
    o = panel_find_by_id(i | 0x5400);
    if (o != 0) {
        panel_destroy(o);
    }
    D_8022A698[i].panel = 0;
}

void func_001C1FF4(void)
{
    s32 i;
    void *o;
    for (i = 0; i < 4; i++) {
        o = panel_find_by_id(i | 0x5400);
        if (o != 0) {
            panel_destroy(o);
        }
        D_8022A698[i].panel = 0;
    }
    resource_free(D_8022A654);
}

void func_001C2064(void)
{
    u8 *p;
    bzero(D_8022A698, 0x80);
    D_8022A654 = resource_alloc(0x2D0);
    p = resource_load_decompressed(0x1DC873E);
    bcopy(p + 0x3E28, D_8022A654, 0x2D0);
    resource_free(p);
    p = resource_load_decompressed(0x1DCB92C);
    bcopy(p + 0x520, D_8022A658, 0x20);
    resource_free(p);
}

void func_001C20F8(s32 i)
{
    ScriptPanel *r;
    if (i >= 4) {
        for (;;) {
        }
    }
    r = &D_8022A698[i];
    if (r->panel == 0) {
        for (;;) {
        }
    }
    r->target_width = 0;
    r->target_alpha = 0;
    r->field1C = 0;
    r->state = 2;
    r->field12 = r->current_width;
    r->field18 = r->current_alpha;
}

s32 func_001C2150(s32 i)
{
    return D_8022A6A1[i].b == 3;
}

void *func_001C216C(s32 index, void *text, s32 x, s32 y, u8 flags)
{
    ScriptPanel *slot;
    Panel *panel;
    PanelCallback callback;
    u8 mode;
    u16 kind;
    if (index >= 4) {
        for (;;) {}
    }
    slot = &D_8022A698[index];
    if (slot->panel) {
        for (;;) {}
    }
    bzero(slot, sizeof(*slot));
    slot->text = text;
    slot->x = x;
    slot->y = y;
    slot->width = func_0004f3c8(slot->text) + 16;
    slot->flags = flags;
    if (flags & 1) {
        slot->target_width = slot->width;
        if (!(flags & 2)) slot->target_width -= 16;
        slot->target_alpha = 255;
        slot->state = 1;
    } else {
        slot->current_width = slot->width;
        if (!(flags & 2)) slot->current_width -= 16;
        slot->current_alpha = 255;
        slot->state = 0;
    }
    if (flags & 2) {
        mode = 0;
        callback = func_001C1D00;
        kind = index | 0x5400;
    } else {
        callback = func_001C15C4;
        mode = 3;
        kind = index | 0x5400;
    }
    panel = panel_create(kind, mode, callback, 0, 0, 0, 0);
    slot->panel = panel;
    panel->field26 = 0;
    return slot;
}

static void func_001C22CC(s16 left, s16 top, s16 right, s16 bottom)
{
    D_8022A718 = left;
    D_8022A71A = top;
    D_8022A71C = right;
    D_8022A71E = bottom;
}

s32 func_001C22F0(Rect1BB *a, Rect1BB *b, Rect1BB *out)
{
    s32 n = 0;
    if (a->x0 < b->x0) {
        out[0].x0 = a->x0;
        out[0].x1 = b->x0;
        out[0].y0 = a->y0;
        out[0].y1 = a->y1;
        n = 1;
    }
    if (b->x1 < a->x1) {
        out[n].x0 = b->x1;
        out[n].x1 = a->x1;
        out[n].y0 = a->y0;
        out[n].y1 = a->y1;
        n++;
    }
    if (b->y0 > a->y0) {
        out[n].x0 = b->x0;
        out[n].x1 = b->x1;
        out[n].y0 = a->y0;
        out[n].y1 = b->y0;
        n++;
    }
    if (b->y1 < a->y1) {
        out[n].x0 = b->x0;
        out[n].x1 = b->x1;
        out[n].y0 = b->y1;
        out[n].y1 = a->y1;
        n++;
    }
    return n;
}

static __inline__ void copy_rect(Rect1BB *to, Rect1BB *from)
{
    to->y0 = from->y0;
    to->y1 = from->y1;
    to->x0 = from->x0;
    to->x1 = from->x1;
}

extern void *__builtin_memcpy(void *, const void *, unsigned int);

static __inline__ s32 sort_same_source(s16 *coords)
{
    s32 first, next;
    u8 order[4];
    /* The byte pointer keeps the unaligned copy used for the four tags. */
    const u8 *tags = D_8022A1E0;
    __builtin_memcpy(order, tags, 4);
    for (first = 0; first < 3; first++) {
        for (next = first + 1; next < 4; next++) {
            s16 lower = coords[first];
            s16 other = coords[next];
            if (lower > other) {
                u8 tag;
                coords[next] = lower;
                coords[first] = other;
                tag = order[next];
                order[next] = order[first];
                order[first] = tag;
            }
        }
    }

    {
        s32 first_tag = order[0];
        s32 next_tag = order[1];
        return next_tag == first_tag;
    }
}

void func_001C23EC(s16 *edges)
{
    s16 y[4], x[4];
    Rect1BB intersection, pieces[4];
    s32 slot, count, piece;
    for (slot = 0; slot < D_8022A720.count; slot++) {
        Rect1BB *rect = &D_8022A720.rects[slot];
        y[0] = D_8022A720.rects[slot].y0;
        y[1] = D_8022A720.rects[slot].y1;
        y[2] = edges[1];
        y[3] = edges[3];
        if (sort_same_source(y)) continue;
        x[0] = D_8022A720.rects[slot].x0;
        x[1] = D_8022A720.rects[slot].x1;
        x[2] = edges[0];
        x[3] = edges[2];
        if (sort_same_source(x)) continue;
        intersection.y0 = y[1];
        intersection.y1 = y[2];
        intersection.x0 = x[1];
        intersection.x1 = x[2];
        count = func_001C22F0(rect, &intersection, pieces);
        if (count > 0) {
            copy_rect(rect, pieces);
            for (piece = 1; piece < count; piece++) {
                if ((u32)D_8022A720.count >= 30) {
                    for (;;) {}
                }

                {
                    Rect1BB *out = &D_8022A720.rects[D_8022A720.count++];
                    out->y0 = pieces[piece].y0;
                    out->y1 = pieces[piece].y1;
                    out->x0 = pieces[piece].x0;
                    out->x1 = pieces[piece].x1;
                }
            }
        }
    }
}

inline void func_001C2714(s16 *list)
{
    if (list == 0) {
        s32 *p = &D_8022A720.count;
        bzero(&D_8022A720, sizeof(D_8022A720));
        *p = 1;
        D_8022A72A = 0xF0;
        D_8022A726 = 0;
        D_8022A724 = 0;
        D_8022A728 = 0x140;
    } else {
        s16 *q = list;
        while (q[1] != 0 || q[3] != 0 || q[0] != 0 || q[2] != 0) {
            func_001C23EC(q);
            q += 4;
        }
    }
}

void func_001C27C0(Panel *panel, s32 index)
{
    s32 i;
    if (D_8022A821 == 0) {
        return;
    }
    TITLE_COMMAND(0xDE000000, (unsigned int)(D_8022A0D0));
    TITLE_COMMAND(0xFA000000, (u8)D_8022A827);
    for (i = 0; i < D_8022A720.count; i++) {
        TITLE_COMMAND(0xE7000000, 0);
        TITLE_COMMAND(0xE4000000 | COMBAT_DRAW_FIELD(D_8022A720.rects[i].x1 * 4, 12, 12) |
                      COMBAT_DRAW_FIELD(D_8022A720.rects[i].y1 * 4, 0, 12),
                      COMBAT_DRAW_FIELD(D_8022A720.rects[i].x0 * 4, 12, 12) |
                      COMBAT_DRAW_FIELD(D_8022A720.rects[i].y0 * 4, 0, 12));
        TITLE_COMMAND(0xE1000000, 0);
        TITLE_COMMAND(0xF1000000, 0x04000400);
        TITLE_COMMAND(0xE7000000, 0);
    }
}

void func_001C2938(void)
{
    if (D_8022A821 == 0) {
        return;
    }
    if (D_8022A821 == 1) {
        D_8022A826 += D_8022A71E / D_8022A824;
        if (D_8022A826 >= D_8022A71E) {
            D_8022A826 = D_8022A71E;
        }
    } else if (D_8022A821 == 2) {
        D_8022A826 -= D_8022A71E / D_8022A824;
        if (D_8022A826 < 0) {
            D_8022A826 = 0;
            D_8022A821 = 0;
        }
    }
}

void func_001C2A40(void)
{
    void *o = panel_find_by_id(0x5500);
    if (o != 0) {
        panel_destroy(o);
    }
}

static __inline__ void reset_rectangles(void)
{
    s16 width;
    bzero(&D_8022A720, sizeof(D_8022A720));
    width = 320;
    D_8022A720.count = 1;
    D_8022A720.rects[0].y1 = 240;
    SET_RECT_ORIGIN(D_8022A720.rects[0], 0, 0);
    D_8022A720.rects[0].x1 = width;
}

static __inline__ void set_bounds(s16 left, s16 top, s16 right, s16 bottom)
{
    D_8022A71C = right;
    D_8022A71A = top;
    D_8022A718 = left;
    D_8022A71E = bottom;
}

void func_001C2A6C(void)
{
    D_8022A821 = 0;
    reset_rectangles();
    D_8022A826 = 0;
    set_bounds(0, 0, 0, 0);
    *(u16 *)&D_8022A71E = 160;
    D_8022A824 = 4;
    panel_create(0x5500, 0x13, func_001C27C0, 0, 0, 0, 0);
}

void func_001C2B30(void)
{
    if (!D_8022A820) return;
    if (D_8022A820 == 1) {
        D_8022A832 += 255 / D_8022A834;
        if (D_8022A832 > 255) D_8022A832 = 255;
    } else if (D_8022A820 == 2) {
        D_8022A832 -= 255 / D_8022A834;
        if (D_8022A832 < 0) {
            D_8022A832 = 0;
            D_8022A820 = 0;
        }
    }
}

void func_001C2C28(void)
{
    void *o = panel_find_by_id(0x5501);
    if (o != 0) {
        panel_destroy(o);
    }
}

void func_001C2C54(void)
{
    D_8022A820 = 0;
    D_8022A834 = 8;
    D_8022A832 = 0;
    panel_create(0x5501, 0x13, func_001C2CE4, 0, 0, 0, 0);
}

void func_001C2CA8(Panel *panel, s32 index)
{
    func_001BE168(panel, index);
    func_001BF2E0(panel, index);
}

static void func_001C2CE4(Panel *panel, s32 index)
{
    CombatDrawCommand *g;
    if (D_8022A820) {
        g = gTitleCardDisplayListCursor++;
        g->first = 0xDE000000;
        g->second = (u32)D_8022A0D0;
        g = gTitleCardDisplayListCursor++;
        g->first = 0xFA000000;
        g->second = D_8022A833;
        g = gTitleCardDisplayListCursor++;
        g->first = 0xE7000000;
        g->second = 0;
        g = gTitleCardDisplayListCursor++;
        g->first = 0xE45003C0;
        g->second = 0;
        g = gTitleCardDisplayListCursor++;
        g->first = 0xE1000000;
        g->second = 0;
        g = gTitleCardDisplayListCursor++;
        g->first = 0xF1000000;
        g->second = 0x04000400;
        g = gTitleCardDisplayListCursor++;
        g->first = 0xE7000000;
        g->second = 0;
    }
}
