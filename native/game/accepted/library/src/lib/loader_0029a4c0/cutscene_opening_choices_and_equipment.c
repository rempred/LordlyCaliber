/*
 * Build and update the campaign opening's choice and reward panels.
 * Accumulate answer scores, record the element choice and rank the
 * results to select and grant starting equipment.
 */
#include "common/bcopy.h"
#include "game/dialogue_inserts.h"
#include "common/types.h"
#include "game/boot_memory_copy.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/cutscene_scene.h"
#include "game/dispatch_edges.h"
#include "game/loader_scene.h"
#include "game/ovl14_names.h"
#include "game/panel_constructor.h"
#include "game/scenario_panel_rect.h"
#include "game/sound_channel.h"
#include "game/sound_channel_services.h"

typedef struct { s16 score; u16 id; } Rank;

typedef struct { u16 id[4]; } Order;

static const s8 rodata_002a8bc0[16] = "serene water";
static const s8 D_802393A0[12] = "solid earth";
static const s8 D_802393AC[16] = "raging flame";
static const s8 D_802393BC[12] = "swift wind";
static const Order D_802393C8 = { { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF } };

typedef struct PanelChoices Choices;

typedef struct { const s8 *text; u8 value; u8 pad[3]; } MenuOption;

struct TileResources {
    u8 *palette;
    u8 *framePalette;
    u8 *frameImage;
};

typedef struct {
    u8 pad[0xC8];
    u8 *image;
    u8 *palette;
} PanelSheet;

typedef struct {
    u8 prefix[0x22];
    s8 cursor;
    u8 fields23[2];
    s8 count;
} PanelCursor;

typedef struct {
    s8 text[36];
    u8 scores[5];
} ScoredOption;

static ScoredOption D_80238AA0[36] = {
    { "ardor", { 12, 16, 8, 4, 0 } },
    { "passion", { 16, 0, 12, 8, 4 } },
    { "vigor", { 0, 4, 16, 12, 8 } },
    { "talent", { 4, 8, 0, 16, 12 } },
    { "belief", { 16, 4, 4, 16, 4 } },
    { "hatred", { 4, 16, 16, 4, 4 } },
    { "hope", { 12, 16, 8, 4, 4 } },
    { "greed", { 4, 8, 0, 16, 12 } },
    { "order", { 4, 8, 16, 12, 4 } },
    { "silence", { 16, 0, 12, 8, 4 } },
    { "anarchy", { 0, 4, 16, 12, 8 } },
    { "control", { 12, 16, 8, 4, 0 } },
    { "valor", { 12, 8, 16, 0, 4 } },
    { "purity", { 0, 16, 4, 8, 12 } },
    { "might", { 16, 12, 0, 4, 8 } },
    { "triumph", { 8, 4, 12, 16, 0 } },
    { "sacrifice", { 8, 4, 12, 16, 4 } },
    { "trust", { 16, 12, 4, 8, 4 } },
    { "love", { 0, 16, 4, 8, 12 } },
    { "truth", { 16, 4, 4, 16, 4 } },
    { "freedom", { 16, 12, 0, 4, 8 } },
    { "embrace", { 8, 4, 12, 16, 0 } },
    { "lust", { 4, 16, 16, 4, 4 } },
    { "glory", { 12, 8, 16, 0, 4 } },
    { "strife", { 0, 16, 4, 8, 12 } },
    { "serenity", { 12, 8, 16, 0, 4 } },
    { "wealth", { 8, 4, 12, 16, 0 } },
    { "reform", { 12, 16, 8, 4, 4 } },
    { "fertility", { 16, 12, 0, 4, 8 } },
    { "peace", { 4, 8, 16, 12, 4 } },
    { "changes", { 0, 4, 16, 12, 8 } },
    { "law", { 16, 12, 4, 8, 4 } },
    { "ideal", { 16, 0, 12, 8, 4 } },
    { "honor", { 4, 8, 0, 16, 12 } },
    { "rule", { 12, 16, 8, 4, 0 } },
    { "chaos", { 8, 4, 12, 16, 4 } },
};

extern u8 D_801936A6;

/* Define the table after the functions to preserve .rel.text symbol indices. */
static u16 D_80239084[12][4];
static u16 D_802390E4[4][2];
static u8 s_multipliers[2][8];

static MenuOption D_80239064[4];

extern u16 D_8019715E;
extern SoundChannel D_800EB1F0;
extern u16 D_800E8100;
extern u16 D_800E8700;
extern u8 D_80193C12;
extern u16 D_800C4B28;

void *cutscene_load_archive_entry(s32 key, s32 mode);
void *resource_free(void *pointer);
void *resource_alloc(u32 bytes);
s32 strlen(const s8 *text);
void func_000523b4(s32 alpha);
void func_0004f2ac(u8 *text, s32 x, s32 y);
void panel_draw_selection_cursor(s32 x, s32 y);
void *resource_load_decompressed(u32 key);
s8 *item_get_name(s32 item);
s8 *equipment_get_name(s32 item);
void func_0004ef34(void *text, s32 x, s32 y);
void func_00054164(void *, u8, u8, s32, s32, s32);
void func_00051c48(void);
void func_00054b84(Panel *, s32);
void func_00052284(Panel *panel);
void func_00055014(Panel *panel);
s32 panel_list_update_input(void);
Panel *func_00055308(void);

void func_002A46D0(u8 *destination, s32 selected)
{
    u8 *text;
    u16 ordinal = selected & 0xff;
    s32 section, start, pos;
    text = cutscene_load_archive_entry(0x018855FE, 0);
    section = 0;
    start = 0;
    for (pos = 0; pos < 0x0FFFFFFF; pos++) {
        if (text[pos] == 13 && text[pos + 1] == 10 && text[pos + 2] == 13 && text[pos + 3] == 10) {
            section++;
            if (ordinal == section) {
                s32 length = pos - start;
                bzero(destination, length + 2);
                memcpy_aligned(destination, text + start, length);
                break;
            }
            start = pos + 4;
        }
    }
    resource_free(text);
}

static inline void copy_panel_section(u8 *destination, u8 *archive, s32 start, s32 end)
{
    s32 length = end - start;

    bzero(destination, length + 2);
    memcpy_aligned(destination, archive + start, length);
}

PanelContent *func_002A47C0(Panel *panel, s32 key)
{
    u8 scratch[0x500];
    PanelContent *content;
    u8 *first_archive;
    u8 *first_buffer;
    s32 offset;
    s32 first_start;
    u16 first_section;
    u32 section_count;
    u32 panel_kind = (u32)key >> 16;
    u8 *second_archive;
    s32 second_start;
    u16 second_section;
    u8 *second_buffer;
    s32 rows;
    u8 *cursor;
    s32 index;

    panel->content = resource_alloc(sizeof(PanelContent));
    bzero(panel->content, sizeof(PanelContent));
    bzero(scratch, sizeof(scratch));
    first_buffer = scratch;
    first_section = key & 0xFF;
    content = panel->content;
    content->key = key;
    content->field5F3 = 0x17;
    content->field5F6 = 15;
    content->field5F0 = 0;
    content->field5FE = 2;
    first_archive = cutscene_load_archive_entry(0x018855FE, 0);
    section_count = 0;
    first_start = 0;
    offset = 0;
    do {
        u8 *cursor = first_archive + offset;
        u8 cr = cursor[0];
        u8 lf;

        if (cr == 13 && (lf = cursor[1]) == 10 && cursor[2] == cr && cursor[3] == lf) {
            section_count++;
            if (first_section == section_count) {
                copy_panel_section(first_buffer, first_archive, first_start, offset);
                break;
            }
            first_start = offset + 4;
        }
    } while (++offset <= 0x0FFFFFFE);

    resource_free(first_archive);
    if ((panel_kind << 16) == 0x20000) {
        goto scan_second;
    }
    goto split_rows;

copy_second:
    copy_panel_section(second_buffer, second_archive, second_start, offset);
    goto release_second;
scan_second:
    second_buffer = scratch;
    second_section = key & 0xFF;
    second_archive = cutscene_load_archive_entry(0x018855FE, 0);
    section_count = 0;
    second_start = 0;
    offset = 0;
    do {
        u8 *cursor = second_archive + offset;
        u8 cr = cursor[0];
        u8 lf;

        if (cr == 13 && (lf = cursor[1]) == 10 && cursor[2] == cr && cursor[3] == lf) {
            section_count++;
            if (second_section == section_count) {
                goto copy_second;
            }
            second_start = offset + 4;
        }
    } while (++offset <= 0x0FFFFFFE);

release_second:
    resource_free(second_archive);
    content->field5F0 = 6;
    content->field5F6 = 16;

split_rows:
    bcopy(scratch, content->text, sizeof(scratch));
    /* The two-byte lookahead may read the first padding byte after text. */
    cursor = (u8 *)content;
    content->rows[0] = cursor;
    panel->field25 = 1;
    content->field5F4 = 1;
    rows = 1;
    index = 0;
    do {
        u32 first = cursor[0], second = cursor[1];
        if ((u16)first <= 0x80 || (((u32)first - 0xA0 < 64u) | ((u16)first >= 0xFD))) {
            if (((u16)first == 0x40) & ((u16)second == 0x6E)) {
                *cursor = 0;
                cursor += 2;
                content->rows[rows++] = cursor;
                panel->field25++;
                content->field5F4++;
                index += 2;
                if (rows >= 48) {
                    index = 0x500;
                }
                continue;
            }
            if (((u16)first == 0x40) & ((u16)second == 0x5C)) {
                *cursor = 0;
                cursor += 2;
                index += 2;
                content->field5F7 = 1;
                panel->field22 = 0;
            } else {
                cursor++;
                index++;
            }
        } else {
            switch (second | (first << 8)) {
            case 0x8197:
                *cursor = 0;
                cursor += 2;
                content->rows[rows++] = cursor;
                panel->field25++;
                content->field5F4++;
                index += 2;
                if (rows >= 48) {
                    index = 0x500;
                }
                break;
            case 0x818F:
                *cursor = 0;
                cursor += 2;
                index += 2;
                content->field5F7 = 1;
                panel->field22 = 0;
                /* This marker also consumes the following two bytes. */
            default:
                cursor += 2;
                index += 2;
                break;
            }
        }
    } while (index < 0x500);
    content->field5F5 = rows;
    return content;
}

void func_002A4B44(Choices *choices)
{
    Rank ranked[4], swap;
    Order order = D_802393C8;
    u8 *scores = (u8 *)g_cutscene_scene_manager->scores;
    s16 round, i;
    for (round = 0; round < 4; round++) {
        ranked[3].score = scores[0];
        ranked[2].score = scores[1];
        ranked[1].score = scores[3];
        ranked[0].score = scores[2];
        ranked[2].id = 1;
        ranked[1].id = 2;
        ranked[3].id = 0;
        ranked[0].id = 3;
        if (round > 0) ranked[3 - order.id[0]].score -= 32;
        if (round > 1) ranked[3 - order.id[1]].score -= 32;
        if (round > 2) ranked[3 - order.id[2]].score -= 32;
        for (i = 0; i < 3; i++) {
            if (ranked[i].score > ranked[i+1].score) {
                memcpy_aligned(&swap, &ranked[i + 1], 4);
                memcpy_aligned(&ranked[i + 1], &ranked[i], 4);
                memcpy_aligned(&ranked[i], &swap, 4);
                i = -1;
            }
        }
        order.id[round] = ranked[3].id;
    }
    D_801936A6 = (u8)order.id[0] + (u8)order.id[1] * 4 + (u8)order.id[2] * 16 + (u8)order.id[3] * 64;
    for (round = 0; round < 3; round++)
        memcpy_aligned(&choices->ids[round * 4], D_80239084[order.id[round] * 3 + round], 8);
    {
        s32 index = (s16)order.id[0];
        order.id[0] = D_802390E4[index][0];
        order.id[1] = D_802390E4[index][1];
        memcpy_aligned(&choices->ids[12], &order, 4);
    }
    for (i = 0; i < 13; i++) {
        for (round = 0; round < 14; round++) {
            if ((choices->ids[i] == choices->ids[round]) & (i != round)) {
                choices->ids[round] = 0xFFFF;
                choices->counts[i]++;
            }
        }
    }
    for (i = 0; i < 13; i++) {
        u16 left = choices->ids[i], right = choices->ids[i + 1];
        if (right < left) {
            u16 amount = choices->counts[i+1];
            choices->ids[i+1] = left;
            choices->ids[i] = right;
            choices->counts[i+1] = choices->counts[i];
            choices->counts[i] = amount;
            i = -1;
        }
    }
    for (i = 0; i < 14; i++) {
        if (choices->ids[i] != 0xFFFF) inventory_add_equipment(choices->ids[i], (u8)(choices->counts[i] + 1), 0);
    }
    resource_free(g_cutscene_scene_manager->scores);
    g_cutscene_scene_manager->scores = 0;
}

PanelContent *func_002A4F78(Panel *panel, s32 key)
{
    PanelContent *content;
    s8 *cursor;
    s32 preset;
    u8 row;
    panel->content = resource_alloc(sizeof(*content));
    bzero(panel->content, sizeof(*content));
    content = panel->content;
    preset = (u16)key;
    cursor = (s8 *)content->text;
    if (preset != 32) {
        for (row = 0; row < 6; row++) {
            s8 *text = D_80238AA0[(preset - 25) * 6 + row].text;
            content->rows[row] = (u8 *)cursor;
            strcpy_0002c950((unsigned char *)cursor, (const unsigned char *)text);
            cursor = cursor + strlen(text);
            cursor++;
        }
        content->field5F5 = 6;
    } else {
        for (row = 0; row < 4; row++) {
            content->rows[row] = (u8 *)cursor;
            strcpy_0002c950((unsigned char *)cursor, (const unsigned char *)D_80239064[row].text);
            cursor = cursor + strlen(D_80239064[row].text);
            cursor++;
        }
        content->field5F5 = 4;
    }
    content->field5F3 = 0x17;
    content->field5FE = 2;
    content->field5F0 = 6;
    content->field5F6 = 16;
    content->key = key;
    panel->field25 = 1;
    content->field5F4 = preset - 25;
    panel->field23 = 0;
    panel->field22 = 0;
    panel->field24 = 0;
    return content;
}

PanelContent *func_002A5120(Panel *panel, s32 key, PanelSlot *parameters)
{
    u16 index;
    u16 count;
    u16 *choices = (u16 *)parameters->field04;
    PanelContent *content;
    index = 0;
    count = 0;
    for (; index < 14; index++) {
        if (choices[index] == 0xFFFF) break;
        count++;
    }
    panel->content = resource_alloc(sizeof(*content));
    bzero(panel->content, sizeof(*content));
    content = panel->content;
    content->field5F3 = 0x17;
    content->field5FE = 2;
    content->key = key;
    content->field5F0 = 0;
    content->field5F6 = count;
    panel->field25 = 1;
    content->field5F4 = count < 4 ? count : 4;
    content->field5F5 = count;
    return content;
}

void func_002A51F0(Panel *panel, s32 index)
{
    s16 row;
    s32 line_y;
    s16 alpha = ((s16 *)((u8 *)panel + 0x18))[index];
    if (alpha) {
        PanelContent *content = panel->content;
        s32 x = panel->field2C;
        s32 y = panel->field30;
        s32 offset = (s8)panel->field22 * 16 + 4;
        func_000523b4(alpha);
        for (row = 0; row < 6; row++) {
            line_y = row * 16 + 6;
            func_0004f2ac(content->rows[row], x + 24, y + (s32)line_y);
        }
        panel_draw_selection_cursor(x + 4, y + offset);
    }
}

void func_002A52B0(Panel *panel, s32 index)
{
    s16 row;
    s32 line_y;
    s16 alpha = ((s16 *)((u8 *)panel + 0x18))[index];
    if (alpha) {
        PanelContent *content = panel->content;
        s32 x = panel->field2C;
        s32 y = panel->field30;
        s32 offset = (s8)panel->field22 * 16 + 4;
        func_000523b4(alpha);
        for (row = 0; row < 4; row++) {
            line_y = row * 16 + 6;
            func_0004f2ac(content->rows[row], x + 24, y + (s32)line_y);
        }
        panel_draw_selection_cursor(x + 4, y + offset);
    }
}

void func_002A5370(u8 alternate)
{
    void **resources;
    g_cutscene_scene_manager->field_0014 = (u32)resource_alloc(3 * sizeof(void *));
    resources = (void **)g_cutscene_scene_manager->field_0014;
    if (!alternate)
        resources[0] = resource_load_decompressed(0x01DEE82C);
    else
        resources[0] = resource_load_decompressed(0x01DF7BF8);
    resources[2] = resource_load_decompressed(0x01DC873E);
    resources[1] = resource_load_decompressed(0x01DCB92C);
}

static inline void load_menu_chunks(u8 k) {
    void **p = resource_alloc(12);
    g_cutscene_scene_manager->field_0014 = (u32)p;
    if (k == 0) {
        p[0] = resource_load_decompressed(0x1DEE82C);
    } else {
        p[0] = resource_load_decompressed(0x1DF7BF8);
    }
    p[2] = resource_load_decompressed(0x1DC873E);
    p[1] = resource_load_decompressed(0x1DCB92C);
}

void func_002A53F8(u16 *choices) {
    choices[0] = D_8019715E;
    if (choices[0] & 0x200) {
        load_menu_chunks(1);
    } else {
        load_menu_chunks(0);
    }
    choices[1] = 0xFFFF;
    choices[0xE] = 0;
}

#define PAIR COMBAT_DRAW_PAIR
#define LOAD_PALETTE(data, limit) \
    PAIR(0xFD100000, (u32)(data)); \
    PAIR(0xE8000000, 0); \
    PAIR(0xF5000100, 0x07000000); \
    PAIR(0xE6000000, 0); \
    PAIR(0xF0000000, limit); \
    PAIR(0xE7000000, 0);
#define LOAD_TILE(data, load_size, tile) \
    PAIR(0xFD500000, (u32)(data)); \
    PAIR(0xF5500000, 0x07000000); \
    PAIR(0xE6000000, 0); \
    PAIR(0xF3000000, load_size); \
    PAIR(0xE7000000, 0); \
    PAIR(tile, 0); \
    PAIR(0xF2000000, 0x3C03C);
#define DRAW_RECTANGLE(x, y, extent) PANEL_RECT(x, (u16)(y), (x)+(extent), ((u16)(y))+(extent), 0, 0)

void func_002A54A8(u16 *choices, Panel *panel)
{
    struct TileResources *resources = *(struct TileResources **)((u8 *)g_cutscene_scene_manager + 0x14);
    PanelContent *content = panel->content;
    u16 row;
    u16 index;
    u16 x, y;
    PAIR(0xE7000000, 0);
    PAIR(0xE3001001, 0x8000);
    PAIR(0xD7000002, 0x80008000);
    LOAD_PALETTE(resources->framePalette + 0x3E0, 0x0703C000);
    LOAD_TILE(resources->frameImage + 0x34C8, 0x0703F800, 0xF5400200);
    x = panel->field2C + 4;
    for (row = 0; row < content->field5F4; row++) {
        if (content->field5F1 + row < content->field5F5) {
            y = panel->field30 + 4 + row * 17;
            DRAW_RECTANGLE(x, y, 15);
        }
    }
    index = content->field5F1;
    for (row = 0; row < content->field5F4; row++, index++) {
        if (content->field5F1 + row < content->field5F5) {
            u16 item = choices[index];
            s8 *text;
            u32 tileOffset;
            if (item & 0x200) {
                item &= 0x1FF;
                text = item_get_name(item);
            } else {
                text = equipment_get_name(item);
            }
            tileOffset = item * 256 + 256;
            y = panel->field30 + 4 + row * 17;
            PAIR(0xE7000000, 0);
            PAIR(0xE3001001, 0x8000);
            LOAD_PALETTE(resources->palette, 0x073FC000);
            LOAD_TILE(resources->palette + tileOffset, 0x0707F400, 0xF5480400);
            DRAW_RECTANGLE(x, y, 16);
            PAIR(0xE7000000, 0);
            func_0004ef34(text, (u16)x + 22, (u16)y);
            if (choices[index + 14] != 0) {
                PAIR(0xE7000000, 0);
                func_0004ef34(s_multipliers[choices[index + 14] - 1], (u16)x + 112, (u16)y);
            }
        }
    }
}

void func_002A5CA0(void) {
    void **p = (void **)g_cutscene_scene_manager->field_0014;
    if (p != 0) {
        resource_free(p[0]);
        resource_free(p[2]);
        resource_free(p[1]);
        resource_free(p);
        g_cutscene_scene_manager->field_0014 = 0;
    }
}

#define SHEET ((PanelSheet *)g_panel_list)
#define SYNC() PAIR(0xE7000000, 0)
#define POS(n) ((u32)(((s16)((n)*4) > 0) ? (s16)((n)*4) : 0) & 0xfff)
#define MIN_ZERO(x) ((x) < 0 ? (x) : 0)
#define CLIP(n) MIN_ZERO((s16)((n)*4) * 8)

static __inline__ void loadPalette(u8 *palette) {
    PAIR(0xFD100000, (u32)palette);
    PAIR(0xE8000000, 0);
    PAIR(0xF5000100, 0x07000000);
    PAIR(0xE6000000, 0);
    PAIR(0xF0000000, 0x0703C000);
    PAIR(0xE7000000, 0);
}

static __inline__ void drawScrollMarker(s32 left, s32 top, s32 right, s32 bottomEdge, u16 textureS)
{
    SYNC();
    PAIR(0xE4000000 | (POS(right) << 12) | POS(bottomEdge - 5), (POS(left) << 12) | POS(top));
    PAIR(0xE1000000, ((u32)(textureS - ((s16)(left * 4) < 0 ? CLIP(left) : 0)) << 16) |
          (u16)(0 - ((top * 4) < 0 ? CLIP(top) : 0)));
    PAIR(0xF1000000, 0x04000400);
    SYNC();
}

void func_002A5CFC(Panel *panel, s32 index)
{
    u32 work[4];
    s16 alpha = ((s16 *)((u8 *)panel + 0x18))[index];
    PanelContent *content;
    if (!alpha) return;
    content = panel->content;
    func_000523b4(alpha);
    func_002A54A8((u16 *)g_cutscene_scene_manager->panel_slots[6]->field04, panel);
    switch (content->field5F0) {
    case 0:
        if (content->field5F2 + content->field5F4 < content->field5F5) {
            s32 frame;
            s32 rightEdge, bottomEdge;
            if (!panel->link04) {
                frame = (g_panel_list->fieldD0 >> 2) & 3;
            } else {
                frame = 0;
            }
            PAIR(0xE3001001, 0x8000);
            PAIR(0xFD100000, (u32)(SHEET->palette + 0xA0));
    PAIR(0xE8000000, 0);
    PAIR(0xF5000100, 0x07000000);
    PAIR(0xE6000000, 0);
    PAIR(0xF0000000, 0x0703C000);
    PAIR(0xE7000000, 0);
            PAIR(0xD7000002, 0x80008000);
            PAIR(0xFD500000, (u32)(SHEET->image + 0xB20));
            PAIR(0xF5500000, 0x07000000);
            PAIR(0xE6000000, 0);
            PAIR(0xF3000000, 0x070FF200);
            PAIR(0xE7000000, 0);
            PAIR(0xF5400800, 0);
            PAIR(0xF2000000, 0x000FC03C);
            rightEdge = panel->field34;
            bottomEdge = panel->field38;
            drawScrollMarker(rightEdge - 20, bottomEdge - 20, rightEdge - 5, bottomEdge, frame * 512);
        }
        break;
    case 1:
        func_00051c48();
        {
            s32 edge = panel->field34 - 4;
            s32 top = panel->field30 + 6;
            s32 bottom = panel->field38 - 12;
            func_00054164(panel, content->field5F1, content->field5F2, edge, top, bottom);
        }
        break;
    }
}

s32 func_002A6118(Panel *n) {
    Panel *p = g_panel_list->link04;
    s32 r = 0;
    while (p != 0) {
        if (p == n) {
            r = 1;
            break;
        }
        p = p->link04;
    }
    return r;
}

static __inline__ PanelContent *install_choices(Panel *panel, s32 key, PanelSlot *parameters)
{
    u16 index;
    u16 count;
    u16 *choices = (u16 *)parameters->field04;
    PanelContent *content;
    index = 0;
    count = 0;
    for (; index < 14; index++) {
        if (choices[index] == 0xFFFF) break;
        count++;
    }
    panel->content = resource_alloc(sizeof(*content));
    bzero(panel->content, sizeof(*content));
    content = panel->content;
    content->field5F3 = 0x17;
    content->field5FE = 2;
    content->key = key;
    content->field5F0 = 0;
    content->field5F6 = count;
    panel->field25 = 1;
    content->field5F4 = count < 4 ? count : 4;
    content->field5F5 = count;
    return content;
}

static __inline__ void install_resources(u8 alternate)
{
    void **resources;
    *(void ***)((u8 *)g_cutscene_scene_manager + 0x14) = resource_alloc(3 * sizeof(void *));
    resources = *(void ***)((u8 *)g_cutscene_scene_manager + 0x14);
    if (!alternate)
        resources[0] = resource_load_decompressed(0x01DEE82C);
    else
        resources[0] = resource_load_decompressed(0x01DF7BF8);
    resources[2] = resource_load_decompressed(0x01DC873E);
    resources[1] = resource_load_decompressed(0x01DCB92C);
}

void func_002A6150(s32 slot_index, s32 preset)
{
    PanelContent *content;
    PanelSlot *slot;
    Panel *panel = 0;
    if (preset == 3) {
        slot = g_cutscene_scene_manager->panel_slots[slot_index];
        if (slot) {
            Panel *node;
            u8 found = 0;
            Panel *wanted = slot->panel;
            for (node = g_panel_list->link04; node; node = node->link04) {
                if (node == wanted) { found = 1; break; }
            }
            if (found) panel_destroy(slot->panel);
        }
    }
    cutscene_panel_free_slot(slot_index);
    {
        PanelSlot *allocated = resource_alloc(sizeof(*slot));
        g_cutscene_scene_manager->panel_slots[slot_index] = allocated;
        slot = allocated;
    }
    bzero(slot, sizeof(*slot));
    switch (preset) {
    case 0: case 1: case 2:
        panel = func_00051eb0(0x100, 0, func_00052484, 100, 100, 110, 110, 70, 80, 250, 120);
        func_002A47C0(panel, (preset + 0x100) | 0x10000);
        break;
    case 3:
        panel = func_00051eb0(0x1000, 0, func_00054b84, 100, 100, 110, 110, 70, 80, 250, 120);
        func_002A47C0(panel, (preset + 0x1000) | 0x20000);
        panel->content->field5F1 = 0;
        panel->field23 = 0;
        panel->field22 = 0;
        panel->field24 = -2;
        break;
    case 25: case 26: case 27: case 28: case 29: case 30:
        panel = func_00051eb0(0x1000, 0, func_002A51F0, 110, 210, 210, 210, 110, 100, 210, 210);
        func_002A4F78(panel, preset + 0x20000);
        break;
    case 31:
        install_resources(0);
        panel = func_00051eb0(0x100, 0,func_002A5CFC, 70, 206, 250, 206, 70, 130, 250, 206);
        slot->field04 = resource_alloc(0x38);
        bzero(slot->field04, 0x38);
        func_002A4B44(slot->field04);
        install_choices(panel, 0x100, slot);
        break;
    case 32:
        panel = func_00051eb0(0x1000, 0,func_002A52B0, 100, 176, 220, 176, 100, 100, 220, 176);
        func_002A4F78(panel, preset + 0x20000);
        break;
    case 33: {
        s32 sub = 1;
        s32 height = 34;
        if (g_cutscene_dispatch_state->width >= 281 || g_cutscene_dispatch_state->height >= 191) {
            sub = 0; height = 51;
        }
        panel = func_00051eb0(0x100, 0,func_00052484, 160, 120, 160, 120, 39, 80, 281,height+84);
        content = func_002A47C0(panel, sub | 0x112);
        content->key = (content->key & 0xFF00) + 33;
        break;
    }
    case 34:
        panel = func_00051eb0(0x100, 0,func_002A5CFC, 100, 155, 220, 155, 100, 130, 220, 155);
        slot->field04 = resource_alloc(0x38);
        bzero(slot->field04, 0x38);
        {
            u16 *choices = slot->field04;
            choices[0] = D_8019715E;
            if (choices[0] & 0x200) install_resources(1);
            else install_resources(0);
            choices[1] = 0xFFFF;
            choices[14] = 0;
        }
        install_choices(panel, 0x100,slot);
        break;
    case 35: case 36:
        panel = func_00051eb0(0x100, 0,func_002A5CFC, 100, 155, 220, 155, 100, 130, 220, 155);
        slot->field04 = resource_alloc(0x38);
        bzero(slot->field04, 0x38);
        {
            u16 *choices = slot->field04;
            choices[0] = D_8019715E;
            if (choices[0] & 0x200) install_resources(1);
            else install_resources(0);
            choices[1] = 0xFFFF;
            choices[14] = 0;
        }
        install_choices(panel, 0x100,slot);
        break;
    }
    slot->panel = panel;
    content = panel->content;
    if (content) slot->key = content->key;
}

s32 func_002A68C0(Panel *panel, PanelSlot *slot)
{
    PanelContent *content = panel->content;
    s32 result = -1;
    u8 category = content->field5F4;
    s16 count = (-(category != 7) & 6) | 4;
    s8 wrap = count;
    u16 buttons;
    switch (content->field5F0) {
    case 6:
        if (panel->field18 != 0xFF) break;
        buttons = D_800E8100;
        if (buttons & 0x8000) {
            if (category == 7) {
                D_80193C12 = D_80239064[(s8)panel->field22].value;
                D_8018F51C = (void *)D_80239064[(s8)panel->field22].text;
            } else {
                u8 *totals = *(u8 **)((u8 *)g_cutscene_scene_manager + 0x19F4);
                ScoredOption *option;
                if (!totals) {
                    totals = resource_alloc(5);
                    *(u8 **)((u8 *)g_cutscene_scene_manager + 0x19F4) = totals;
                    bzero(totals, 5);
                }
                option = &D_80238AA0[content->field5F4 * 6 + (s8)panel->field22];
                totals[0] += option->scores[0];
                totals[1] += option->scores[1];
                totals[2] += option->scores[2];
                totals[3] += option->scores[3];
                totals[4] += option->scores[4];
                D_8018F51C = option->text;
            }
            func_0003fb94(&D_800EB1F0, 3);
            result = 0;
            content->field5F0 = 3;
        } else if (buttons & 0x4000) {
            func_0003fb94(&D_800EB1F0, 1);
        } else if (D_800E8700 & 0x800) {
            func_0003fb94(&D_800EB1F0, 2);
            {
                s8 moved = --panel->field22;
                if (moved < 0) panel->field22 = wrap + moved;
            }
        } else if (D_800E8700 & 0x400) {
            func_0003fb94(&D_800EB1F0, 2);
            if ((s8)++panel->field22 >= count) panel->field22 -= wrap;
        }
        break;
    case 3:
        func_00052284(panel);
        content->field5F0++;
        break;
    }
    return result;
}

s32 func_002A6B44(struct Panel *panel) {
    PanelContent *content = panel->content;
    s32 result = -1;
    switch (content->field5F0) {
        case 0:
            if (panel->field18 == 0xFF && (D_800C4B28 & 0xFF3F)) {
                func_0003fb94(&D_800EB1F0, 3);
                result = 0;
                content->field5F0 = 3;
            }
            break;
        case 3:
            func_00052284(panel);
            content->field5F0++;
            break;
    }
    return result;
}

s32 func_002A6BE4(Panel *panel)
{
    Panel *selection;
    /* The retail frame reserves eight local bytes. */
    u8 frame_padding[8];
    s32 result = -1;
    s32 secondary;
    PanelContent *content;

    (void)frame_padding;
    g_panel_list->fieldD4 = result;
    if (panel->field16 & 4) {
        panel = func_0005526c(0x100);
        selection = func_0005526c(4);
        secondary = 1;
    } else {
        selection = panel;
        secondary = 0;
    }
    if (!panel || !(content = panel->content)) {
        return result;
    }
    switch (content->field5F0) {
    case 0:
        if (content->field5F7) {
            content->field5F0 = 5;
        }
        break;
    case 3:
        break;
    case 5:
        func_00055014(panel);
        content->field5F0++;
        break;
    case 6:
        if (panel->field18 == 0xFF && (u16)panel->field28 == 0) {
            u16 buttons = D_800E8100;
            if (buttons & 0x8000) {
                if (secondary && ((PanelCursor *)selection)->cursor) {
                    func_0003fb94(&D_800EB1F0, 1);
                } else {
                    func_0003fb94(&D_800EB1F0, 6);
                }
                func_00052284(selection);
                if (selection != panel) {
                    func_00052284(panel);
                }
                result = (s8)selection->field22;
                content->field5F0 = 3;
            } else if (buttons & 0x4000) {
                if (selection->field24 != -1) {
                    func_0003fb94(&D_800EB1F0, 1);
                    {
                        u8 index = (u8)selection->field24;
                        selection->field22 = index;
                        result = (s8)index;
                    }
                    func_00052284(selection);
                    if (selection != panel) {
                        func_00052284(panel);
                    }
                    content->field5F0 = 3;
                }
            } else {
                PanelCursor *cursor = (PanelCursor *)selection;
                u16 directions = D_800E8700;
                if (directions & 0x800) {
                    u16 previous;
                    s32 current;
                    s8 value;
                    current = cursor->cursor;
                    previous = current;
                    value = current ? (s8)previous - 1 : 0;
                    selection->field22 = value;
                    if ((u8)previous != value) {
                        func_0003fb94(&D_800EB1F0, 2);
                    }
                } else if (directions & 0x400) {
                    u8 previous;
                    s8 value;
                    previous = cursor->cursor;
                    value = (s8)previous + 1 < cursor->count ? (s8)previous + 1 : (s8)previous;
                    cursor->cursor = value;
                    if ((u8)previous != (s8)selection->field22) {
                        func_0003fb94(&D_800EB1F0, 2);
                    }
                }
            }
        }
        break;
    }
    g_panel_list->fieldD4 = result;
    return result;
}

void func_002A6E50(void)
{
    Panel *panel = panel_list_get_tail();
    u8 index;
    if (!panel) return;
    g_panel_list->fieldD2 = 0;
    if (panel->field16 & 4) panel = func_0005526c(0x100);
    for (index = 0; index < 14; index++) {
        PanelSlot *found = g_cutscene_scene_manager->panel_slots[index];
        if (!found) continue;
        {
            PanelSlot *slot = found;
            if (panel->content->key != slot->key) continue;
            switch (slot->key & 0xFF) {
            case 0:
                slot->status = panel_list_update_input();
                break;
            case 25: case 26: case 27: case 28: case 29: case 30: case 32:
                slot->status = func_002A68C0(panel, slot);
                break;
            case 33: {
                s32 status = -1;
                PanelContent *content = panel->content;
                switch (content->field5F0) {
                case 0:
                    if (panel->field18 == 0xFF && (D_800C4B28 & 0xFF3F)) {
                        func_0003fb94(&D_800EB1F0, 3);
                        status = 0;
                        content->field5F0 = 3;
                    }
                    break;
                case 3:
                    func_00052284(panel);
                    content->field5F0++;
                    break;
                }
                slot->status = status;
                break;
            }
            default:
                slot->status = func_002A6BE4(func_00055308());
                break;
            }
            func_0005a0f4();
            break;
        }
    }
    g_panel_list->fieldD2 = 1;
}

static MenuOption D_80239064[] = {
    { D_802393BC, 1, { 0 } },
    { D_802393AC, 2, { 0 } },
    { D_802393A0, 3, { 0 } },
    { rodata_002a8bc0, 4, { 0 } },
};

static u16 D_80239084[12][4] = {
    { 2, 168, 142, 222 },
    { 103, 155, 231, 0xFFFF },
    { 48, 155, 220, 0xFFFF },
    { 117, 191, 243, 253 },
    { 117, 207, 243, 236 },
    { 117, 207, 243, 253 },
    { 113, 192, 260, 0xFFFF },
    { 22, 154, 234, 0xFFFF },
    { 113, 192, 260, 0xFFFF },
    { 88, 155, 0xFFFF, 0xFFFF },
    { 127, 191, 253, 232 },
    { 40, 159, 221, 0xFFFF },
};
static u16 D_802390E4[4][2] = { { 15, 178 }, { 118, 193 }, { 114, 194 }, { 89, 156 } };
static u8 s_multipliers[2][8] = { " x2", " x3" };
static u8 s_pad_80239104[12] = { 0 };
