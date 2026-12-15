/*
 * Paid recovery menu for the five squad slots in D_8022D134. The Obj27 at task
 * offset 0x18 holds the selected squad slot, window geometry and panel pointers. Its
 * Ovl16List view filters the scene actors for zero HP and petrification.
 *
 * To change eligibility, keep ovl16_entry_mark, the scene's marked actor check and
 * the persistent treatment rules consistent. The draw and input paths use
 * shop_recovery_calculate_fee for the same slot. This menu reports the choice to the
 * dialogue task, which confirms the quote and charges Goth.
 *
 * Panel 2 shows the balance, 0x401 shows eligible members and 4 holds the Yes and No
 * choices. Only marked slots occupy screen rows.
 */

#include "game/battle_image_record.h"
#include "game/class_sprite_table.h"
#include "game/combat_draw_commands.h"
#include "game/member_sprite_count.h"
#include "game/ovl16_callbacks.h"
#include "game/ovl16_list.h"
#include "game/ovl16_rectangle.h"
#include "game/ovl16_task.h"
#include "game/panel_list_aliases.h"
#include "game/sound_channel_services.h"
#include "game/task27_object.h"

typedef struct {
    Ovl16List list;
    Panel *first;
    Panel *second;
} ShopWindows;

typedef struct {
    s32 cms;
    s32 cmt;
    s32 masks;
    s32 maskt;
} TexMode27;

typedef struct {
    u16 w;
    u16 h;
    s16 s;
    s16 t;
} Icon27A;

typedef struct {
    s16 x0;
    s16 y0;
    s16 x1;
    s16 y1;
    s16 s;
    s16 t;
} Atlas27;

typedef struct Ovl16Label4 {
    char text[4];
} Ovl16Label4;

typedef struct Ovl16Label3 {
    char text[3];
} Ovl16Label3;

typedef struct {
    s16 x0;
    s16 y0;
    s16 x1;
    s16 y1;
} Rect27;

static u8 *D_8022D100;
static u8 *D_8022D104;
static void *D_8022D108;
static u8 *D_8022D10C;
static u8 *D_8022D110;
static u8 *D_8022D114;
static u8 *D_8022D118;
static void *D_8022D11C;

extern TexMode27 D_8022C918[];
extern Icon27A D_8022C8A0[];
extern Atlas27 D_8022CA38[];
extern u16 D_8022CA98[];
extern u8 D_80187C59[];
extern u16 D_800E9BE4[];
extern u8 D_800EB1F0[];
extern u16 D_800E8100;
extern s32 g_player_goth[];

static const Ovl16Label4 D_8022D090 = { "Yes" };
static const Ovl16Label3 D_8022D094 = { "No" };
static const Rect27 D_8022D098 = { 0, 0, 0, 0 };
static Rect27 D_8022D0A0 = { 30, 240, 0, 240 };
static u8 padD0A8[8] = { 0 };

extern u8 *D_8022D120;
extern u16 D_8022C9D8[][16];
extern u16 D_800E79B0;
extern s16 D_8022CB64[2][8];
extern BattleRosterRecord *D_8022D134[];
extern u8 D_8022CB84[];

int __builtin_abs(int value);
void *battle_scene_get_cached_resource(s32 id);
u32 func_00201E38(s32 format, u32 width);
int class_get_icon_index(int primary, int secondary);
void func_00052284(struct Panel *);
void *resource_load_decompressed(unsigned int id);
void func_00051cc0(void);
void *resource_free(void *p);
void panel_destroy_all(void);
void panel_init_rect_motion(void *w);

void shop_recovery_draw_balance_panel(Panel *panel, int selector);
void shop_recovery_draw_confirmation_panel(Panel *panel, int selector);
void shop_recovery_draw_member_panel(Panel *panel, int selector);

/* === Menu textures and digits === */

#define LOAD_ICON(bank, index, stride, load, tile, mask, size) { \
    OVL16_GFX(0xFD100000, (u32)(bank + 0x200)); \
    OVL16_GFX(0xE8000000, 0); \
    OVL16_GFX(0xF5000100, 0x07000000); \
    OVL16_GFX(0xE6000000, 0); \
    OVL16_GFX(0xF0000000, 0x073FC000); \
    OVL16_GFX(0xE7000000, 0); \
    OVL16_GFX(0xFD500000, (u32)(bank + ((u8)(index) * (stride) + 0x400))); \
    OVL16_GFX(0xF5500000, 0x07000000 | mask); \
    OVL16_GFX(0xE6000000, 0); \
    OVL16_GFX(0xF3000000, load); \
    OVL16_GFX(0xE7000000, 0); \
    OVL16_GFX(tile, mask); \
    OVL16_GFX(0xF2000000, size); \
    OVL16_GFX(0xE7000000, 0); \
}

#define TILE_MODES(mode) \
    (COMBAT_DRAW_FIELD((mode)->cmt, 18, 2) | COMBAT_DRAW_FIELD((mode)->maskt, 14, 4) | \
     COMBAT_DRAW_FIELD((mode)->cms, 8, 2) | COMBAT_DRAW_FIELD((mode)->masks, 4, 4))
#define TILE_SIZE(w, h) \
    (COMBAT_DRAW_FIELD(((w) - 1) * 4, 12, 12) | COMBAT_DRAW_FIELD(((h) - 1) * 4, 0, 12))
#define LINE_WORDS(words) ((words) < 1 ? 1 : (words))
#define LOAD_BLOCK(last, words) \
    (0x07000000 | COMBAT_DRAW_FIELD((last) < 2047 ? (last) : 2047, 12, 12) | \
     COMBAT_DRAW_FIELD((2048 + LINE_WORDS(words) - 1) / LINE_WORDS(words), 0, 12))

#define SUBPIXEL(value) ((u32)(s32)((value) * 4.0f) & 0xFFF)

/* Load the palette and indexed image using the tile settings for mode. */
void shop_recovery_load_indexed_texture(void *pal, void *img, u16 w, u16 h, u16 mode)
{
    TexMode27 *m = &D_8022C918[mode];
    OVL16_GFX(0xFD100000, (u32)pal);
    OVL16_GFX(0xE8000000, 0);
    OVL16_GFX(0xF5000100, 0x07000000);
    OVL16_GFX(0xE6000000, 0);
    OVL16_GFX(0xF0000000, 0x0703C000);
    OVL16_GFX(0xE7000000, 0);
    OVL16_GFX(0xFD500000, (u32)img);
    OVL16_GFX(0xF5500000, 0x07000000 | COMBAT_DRAW_FIELD(m->cmt, 18, 2) |
              COMBAT_DRAW_FIELD(m->maskt, 14, 4) | COMBAT_DRAW_FIELD(m->cms, 8, 2) |
              COMBAT_DRAW_FIELD(m->masks, 4, 4));
    OVL16_GFX(0xE6000000, 0);
    OVL16_GFX(0xF3000000, LOAD_BLOCK((((w * h + 3) >> 2) - 1), w / 16));
    OVL16_GFX(0xE7000000, 0);
    OVL16_GFX(0xF5400000 | COMBAT_DRAW_FIELD(((w >> 1) + 7) >> 3, 9, 9), TILE_MODES(m));
    OVL16_GFX(0xF2000000, TILE_SIZE(w, h));
}

#define RECT_COORD(v) ((u32)OVL16_POSITIVE((u32)(v) << 2) & 0xFFF)
#define RECT_CLIP(v, step) OVL16_MIN_ZERO(((s16)((u32)(v) << 2) * (step)) >> 7)

/* Draw icon k at (x, y), compensating for clipping at the left and top edges. */
void shop_recovery_draw_icon_rect(s32 x, s32 y, s32 k)
{
    Icon27A *e = &D_8022C8A0[(u16)k];
    OVL16_GFX(0xE7000000, 0);
    {
        OVL16_GFX(0xE4000000 | (RECT_COORD(x + e->w) << 12) | RECT_COORD(y + e->h),
                         (RECT_COORD(x) << 12) | RECT_COORD(y));
        OVL16_GFX(0xE1000000,
                         COMBAT_DRAW_FIELD(((u32)e->s << 5) - ((s16)((u32)x << 2) < 0 ? RECT_CLIP(x, 1024) : 0), 16, 16) |
                         COMBAT_DRAW_FIELD(((u32)e->t << 5) - ((y) * 4 < 0 ? RECT_CLIP(y, 1024) : 0), 0, 16));
        OVL16_GFX(0xF1000000, 0x04000400);
    }
    OVL16_GFX(0xE7000000, 0);
}

/* Draw an atlas entry using its stored rectangle relative to (x, y). */
static void func_0027D4AC(s32 x, s32 y, u16 id)
{
    Atlas27 *a = &D_8022CA38[id];
    s32 pad;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    {
        COMBAT_DRAW_PAIR(0xE4000000 | (RECT_COORD(a->x1 + x) << 12) | RECT_COORD(a->y1 + y),
                         (RECT_COORD(a->x0 + x) << 12) | RECT_COORD(y + a->y0));
        COMBAT_DRAW_PAIR(0xE1000000,
                         COMBAT_DRAW_FIELD(((u32)a->s << 5) - ((s16)((u32)(a->x0 + x) << 2) < 0 ? RECT_CLIP(a->x0 + x, 1024) : 0), 16, 16) |
                         COMBAT_DRAW_FIELD(((u32)a->t << 5) - ((y + a->y0) * 4 < 0 ? RECT_CLIP(y + a->y0, 1024) : 0), 0, 16));
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Draw the magnitude from right to left in cells seven pixels wide and nine high. A
 * negative width suppresses leading zeros. Width zero chooses one to three digits.
 */
void shop_recovery_draw_number(s32 x, s32 y, s32 number, s32 digits)
{
    s32 skipLeading = 0;
    s32 magnitude;
    s32 digitX;
    s32 column;
    magnitude = __builtin_abs(number);
    if (digits == 0) {
        if (magnitude < 10) {
            digits = 1;
        } else {
            digits = magnitude < 100 ? 2 : 3;
        }
    } else if (digits < 0) {
        digits = -digits;
        skipLeading = 1;
    }
    number = magnitude;
    /*
     * Retain the units digit even for zero. Higher digits beyond
     * the field are discarded.
     */
    digitX = x + (digits - 1) * 7;
    for (column = 0; column < digits; column++) {
        s32 digit = number % 10;
        if (((skipLeading != 0) & (number == 0)) && column != 0) {
            goto advance_column;
        }
        OVL16_GFX(0xE7000000, 0);
        OVL16_RECT(digitX, y, digitX + 7, y + 9, digit * 7 * 32, 0, 1024, 1024);
        OVL16_GFX(0xE7000000, 0);
advance_column:
        number /= 10;
        digitX -= 7;
    }
    OVL16_GFX(0xE7000000, 0);
}

/* === Member icons === */

/* Offset the backdrop according to whether the member uses size 2. */
void shop_recovery_draw_icon_backdrop(s32 x, s32 y, s32 mode)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022CAB8);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_8022CA98);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8022D108);
    COMBAT_DRAW_PAIR(0xF5500000, 0x0709C250);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, LOAD_BLOCK(1023, 2));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400400, 0x0009C250);
    COMBAT_DRAW_PAIR(0xF2000000, TILE_SIZE(32, 128));
    if (mode == 2) {
        func_0027D4AC(x - 2, y + 12, 0);
    } else {
        func_0027D4AC(x - 3, y + 11, 0);
    }
}

/* Draw the eight row status strip selected by icon, skipping -1. */
void shop_recovery_draw_status_strip(s32 x, s32 y, s16 icon)
{
    BattleImageRecord *img;
    u8 *tex;
    s32 row;
    if (icon != -1) {
        img = battle_scene_get_cached_resource(0x321B8C);
        row = icon * 8;
        tex = (u8 *)img + (func_00201E38(img->siz, img->w) * row + 8);
        OVL16_GFX(0xE7000000, 0);
        OVL16_GFX(0xFD100000, (u32)((u8 *)img + (func_00201E08(1, img->w, img->h) + 8)));
        OVL16_GFX(0xE8000000, 0);
        OVL16_GFX(0xF5000100, 0x07000000);
        OVL16_GFX(0xE6000000, 0);
        OVL16_GFX(0xF0000000, 0x073FC000);
        OVL16_GFX(0xE7000000, 0);
        OVL16_GFX(0xFD500000, (u32)tex);
        OVL16_GFX(0xF5500000, 0x07000000);
        OVL16_GFX(0xE6000000, 0);
        OVL16_GFX(0xF3000000, LOAD_BLOCK(((img->w * 8 + 1) >> 1) - 1, img->w / 8));
        OVL16_GFX(0xE7000000, 0);
        OVL16_GFX(0xF5480000 | COMBAT_DRAW_FIELD((img->w + 7) >> 3, 9, 9), 0);
        OVL16_GFX(0xF2000000, TILE_SIZE(img->w, 8));
        OVL16_GFX(0xE7000000, 0);
        OVL16_GFX(0xE4000000 | (OVL16_COORD(x + 0x38) << 12) | OVL16_COORD(y + 8),
                         (OVL16_COORD(x) << 12) | OVL16_COORD(y));
        OVL16_GFX(0xE1000000,
                         COMBAT_DRAW_FIELD(0 - ((s16)((x) * 4) < 0 ? OVL16_CLIP(x, 1024) : 0), 16, 16) |
                         COMBAT_DRAW_FIELD(0 - ((y) * 4 < 0 ? OVL16_CLIP(y, 1024) : 0), 0, 16));
        OVL16_GFX(0xF1000000, 0x04000400);
        OVL16_GFX(0xE7000000, 0);
    }
}

/* Use the original class pair for icon size and the adjusted pair for artwork. */
void shop_recovery_draw_member_icon(Ovl16ListEntry *entry, s32 x, s32 y, s16 mark)
{

    u8 primary, secondary;
    s32 firstClass, secondClass;
    u8 kind;
    s32 icon;
    u8 *bank;

    OVL16_GFX(0xE7000000, 0);
    OVL16_GFX(0xE200001C, 0x504240);
    OVL16_GFX(0xE3001001, 0);
    OVL16_GFX(0xFD180000, (u32)D_8022D118);
    OVL16_GFX(0xF5180000, 0x07054150);
    OVL16_GFX(0xE6000000, 0);
    OVL16_GFX(0xF3000000, 0x073FF080);
    OVL16_GFX(0xE7000000, 0);
    OVL16_GFX(0xF5181000, 0x54150);
    OVL16_GFX(0xF2000000, 0x7C07C);
    OVL16_GFX(0xE7000000, 0);
    OVL16_RECT(x + 2, y - 3, x + 22, y + 29, 0, 0, 3072, 2048);
    OVL16_GFX(0xE7000000, 0);
    OVL16_GFX(0xE7000000, 0);
    OVL16_GFX(0xDE000000, (u32)D_8022CAB8);

    firstClass = entry->primary_class_id.word;
    primary = firstClass;
    secondClass = entry->secondary_class_id.word;
    secondary = secondClass;
    /*
     * When the class table byte matches the secondary ID, use the
     * primary for both icon IDs.
     */
    if (D_80187C59[(u8)primary * 72] == (u8)secondary) {
        secondary = primary;
    }
    kind = class_get_unit_size((u8)firstClass, (u8)secondClass);
    icon = class_get_icon_index((u8)primary, (u8)secondary);
    switch ((u8)kind) {
    case 0:
        /* The texture index wraps to one byte after adding the sprite count minus one. */
        icon = (func_00040FF4(0, entry->member_index) + 255) + icon;
        /* Fall through to the 16-pixel icon. */
    case 1:
        /* Mask 0x80 chooses the alternate bank for the 16 by 24 icon. */
        bank = (g_class_sprite_table[(u8)secondary].flags & 0x80) ? D_8022D114 : D_8022D10C;
        LOAD_ICON(bank, icon, 0x180, 0x070BF400, 0xF5480400, 0x80200, 0x3C05C);
        OVL16_RECT(x + 6, y, x + 22, y + 24, 0, 0, 1024, 1024);
        OVL16_GFX(0xE7000000, 0);
        break;
    case 2:
        /* Size 2 uses a separate bank with 0x380 bytes per 32 by 28 icon. */
        LOAD_ICON(D_8022D110, icon, 0x380, 0x071BF200, 0xF5480800, 0, 0x7C06C);
        OVL16_RECT(x, y, x + 32, y + 28, 0, 0, 1024, 1024);
        OVL16_GFX(0xE7000000, 0);
        break;
    }
}

/* === Member selection and row layout === */

/* Keep the original squad slot in the halfword at object offset 0x10. */
#define SELECTED_SLOT(object) (*(s16 *)(object)->unk10)

/*
 * Poll one list update. Return 0 while waiting or moving, 1 for an affordable
 * selection, 2 for cancel and 3 for insufficient funds. The list
 * does not take payment.
 */
static s32 func_0027E8B0(void *record)
{
    Obj27 *object = record;
    Ovl16List *list = (Ovl16List *)&object->w18;
    s16 delta = 0;
    /* The repeat delay at +0x1C also gates confirm and cancel. */
    if (--object->h1C > 0) {
        return 0;
    }
    *(s16 *)((u8 *)object + 0x1C) = 0;
    if (D_800E8100 & 0x8000) {
        /* A balance exactly equal to the fee is sufficient. */
        return ((u32)g_player_goth[0] < shop_recovery_calculate_fee(SELECTED_SLOT(object))) ? 3 : 1;
    }
    if (D_800E8100 & 0x4000) {
        return 2;
    }
    /*
     * Scan in one direction until a marked slot or the list edge. A direction sets a
     * five tick delay even when the cursor cannot move.
     */
    while (1) {
        if (D_800E9BE4[0] & 0x800) {
            delta--;
            list->delay = 5;
            if (SELECTED_SLOT(object) + delta < 0) {
                break;
            }
        } else if (D_800E9BE4[0] & 0x400) {
            delta++;
            list->delay = 5;
            if (SELECTED_SLOT(object) + delta >= 5) {
                break;
            }
        } else {
            break;
        }
        if (ovl16_entry_mark(list, list->entries[SELECTED_SLOT(object) + delta]) != 0) {
            SELECTED_SLOT(object) += delta;
            func_0003fb94((SoundChannel *)D_800EB1F0, 2);
            break;
        }
    }
    return 0;
}

/* Draw Yes above No. Selection 1 places the cursor on the first line. */
void shop_recovery_draw_yes_no(Obj27 *object)
{
    Ovl16Label4 yes = D_8022D090;
    Ovl16Label3 no = D_8022D094;
    Panel *panel = object->w24;
    s32 x = panel->field2C;
    s32 y = panel->field30;

    ovl16_emit(0xDE000000, (u32)D_8022CAB8);
    func_0004ef34(yes.text, x + 26, y + 1);
    func_0004ef34(no.text, x + 26, y + 19);
    ovl16_draw_cursor(x, y + 2 + (1 - D_8022CB2A) * 18, 2);
}

/* Show all seven balance digits and add the upper icons once field18 exceeds 64. */
void shop_recovery_draw_goth_balance(Obj27 *object)
{
    s32 funds;
    Panel *panel;
    s32 x;
    s32 y;

    funds = g_player_goth[0];
    OVL16_GFX(0xDE000000, (u32)D_8022CAB8);
    panel = object->w20;
    x = panel->field2C;
    y = panel->field30;
    if (panel->field18 != 0) {
        shop_recovery_load_indexed_texture(D_8022C9D8, D_8022D120, 80, 17, 2);
        shop_recovery_draw_number(x + 8, y + 8, funds, 7);
        OVL16_GFX(0xFD100000, (u32)(D_8022D104 + 0x320));
        OVL16_GFX(0xE8000000, 0);
        OVL16_GFX(0xF5000100, 0x07000000);
        OVL16_GFX(0xE6000000, 0);
        OVL16_GFX(0xF0000000, 0x0703C000);
        OVL16_GFX(0xE7000000, 0);
        OVL16_GFX(0xFD500000, (u32)(D_8022D100 + 0x2828));
        OVL16_GFX(0xF5500000, 0x07000000);
        OVL16_GFX(0xE6000000, 0);
        OVL16_GFX(0xF3000000, 0x0717F2AB);
        OVL16_GFX(0xE7000000, 0);
        OVL16_GFX(0xF5400600, 0);
        OVL16_GFX(0xF2000000, 0x000BC07C);
        shop_recovery_draw_icon_rect(x + 60, y + 10, 12);
        OVL16_GFX(0xE7000000, 0);
        OVL16_GFX(0xED000000, 0x004FC3BC);
        OVL16_GFX(0xE7000000, 0);
        if (object->w20->field18 > 64) {
            shop_recovery_draw_icon_rect(x + 8, y - 6, 13);
            shop_recovery_draw_icon_rect(x + 32, y - 6, 14);
        }
    }
}

/*
 * Recompute each marked slot's price and choose the digit palette with the same
 * unsigned funds test used for selection. The fee field omits leading zeros.
 */
void shop_recovery_draw_fee_list(Obj27 *object)
{
    Panel *panel = object->win;
    Ovl16List *list = (Ovl16List *)&object->w18;
    s16 x = panel->field2C;
    s16 y = panel->field30;
    s16 width = object->w;
    s32 right;
    s16 slot;

    ovl16_emit(0xDE000000, (u32)D_8022CAB8);
    y += 3;
    right = x + width;

    for (slot = 0; slot < 5; slot++) {
        Ovl16ListEntry *entry = list->entries[slot];
        s16 mark = ovl16_entry_mark(list, entry);
        if (mark != 0) {
            s16 baseY = y;
            /*
             * Size 2 draws the price two pixels lower. Both row
             * layouts advance 36 pixels.
             */
            s32 offset = class_get_unit_size(entry->primary_class_id.bytes.low, entry->secondary_class_id.bytes.low) == 2 ? 22 : 20;
            s32 cost;
            s16 palette;
            shop_recovery_load_indexed_texture(D_8022D104 + 0x320, D_8022D100 + 0x2828, 48, 32, 2);
            shop_recovery_draw_icon_rect(right - 26, baseY + offset + 1, 12);
            cost = shop_recovery_calculate_fee(slot);
            /*
             * Palette 1 means the current balance falls short. Palette 0
             * includes exact payment.
             */
            palette = ((u32)g_player_goth[0] < cost);
            shop_recovery_load_indexed_texture(D_8022C9D8[palette * 2], D_8022D120, 80, 17, 2);
            shop_recovery_draw_number(right - 80, baseY + offset, cost, -7);
            if (class_get_unit_size(entry->primary_class_id.bytes.low, entry->secondary_class_id.bytes.low) == 2) {
                y += 28 + 8;
            } else {
                y += 24 + 12;
            }
        }
    }
}

/* Print names in squad order, skipping unmarked slots to align with fees. */
void shop_recovery_draw_name_list(Obj27 *object)
{
    Panel *panel = object->win;
    Ovl16List *list = (Ovl16List *)&object->w18;
    s16 x = panel->field2C;
    s16 y = panel->field30;
    s16 slot;

    ovl16_emit(0xDE000000, (u32)D_8022CAB8);
    y += 3;
    x += 5;
    for (slot = 0; slot < 5; slot++) {
        Ovl16ListEntry *entry = list->entries[slot];
        s16 mark = ovl16_entry_mark(list, entry);
        if (mark != 0) {
            func_0004ef34((void *)shop_recovery_get_display_name(slot), x + 30, y + 2);
            if (class_get_unit_size(entry->primary_class_id.bytes.low, entry->secondary_class_id.bytes.low) == 2) {
                y += 28 + 8;
            } else {
                y += 24 + 12;
            }
        }
    }
}

/* Pair each visible member with strip 12 for zero HP or strip 4 for petrification. */
void shop_recovery_draw_member_status_list(Obj27 *object)
{
    Panel *panel = object->win;
    Ovl16List *list = (Ovl16List *)&object->w18;
    s16 x = panel->field2C;
    s16 y = panel->field30;
    s16 slot;

    ovl16_emit(0xDE000000, (u32)D_8022CAB8);
    y += 3;
    x += 5;
    for (slot = 0; slot < 5; slot++) {
        Ovl16ListEntry *entry = list->entries[slot];
        s16 mark = ovl16_entry_mark(list, entry);
        if (mark != 0) {
            s32 kind = class_get_unit_size(entry->primary_class_id.bytes.low, entry->secondary_class_id.bytes.low);
            shop_recovery_draw_icon_backdrop(x, y + 1, kind);
            shop_recovery_draw_member_icon(entry, x, y + 1, mark);
            if (mark == 1) {
                shop_recovery_draw_status_strip(x - 15, y + 20, 12);
            } else if (mark == 2) {
                shop_recovery_draw_status_strip(x - 7, y + 20, 4);
            }
            if (kind == 2) {
                y += 28 + 8;
            } else {
                y += 24 + 12;
            }
        }
    }
}

/* Find the cursor Y by counting marked slots before the selected squad slot. */
void shop_recovery_draw_list_cursor(Obj27 *object)
{
    Panel *panel = object->win;
    Ovl16List *list = (Ovl16List *)&object->w18;
    s16 x = panel->field2C;
    s16 y = panel->field30;
    Ovl16Gfx *scissor;
    s16 slot;

    y += 3;
    ovl16_emit(0xE7000000, 0);
    scissor = gTitleCardDisplayListCursor++;
    /* Convert a 320 or 240 boundary to 319 or 239 before encoding quarter pixels. */
    scissor->command = 0xED000000 | SUBPIXEL(object->win->field30 < 0 ? 0 : object->win->field30);
    scissor->argument = ((object->win->field34 == 320 ? 319 * 4 : SUBPIXEL(object->win->field34)) << 12) |
                        (object->win->field38 == 240 ? 239 * 4 : SUBPIXEL(object->win->field38));
    ovl16_emit(0xE7000000, 0);
    for (slot = 0; slot < 5; slot++) {
        Ovl16ListEntry *entry = list->entries[slot];
        if (ovl16_entry_mark(list, entry)) {
            if (slot == SELECTED_SLOT(object)) {
                u8 kind = class_get_unit_size(entry->primary_class_id.bytes.low, entry->secondary_class_id.bytes.low);
                if (kind == 2) {
                    y += 7;
                } else {
                    y += 8;
                }
                ovl16_draw_cursor(x - 16, y + 2, 1);
                break;
            }
            if (class_get_unit_size(entry->primary_class_id.bytes.low, entry->secondary_class_id.bytes.low) == 2) {
                y += 28 + 8;
            } else {
                y += 24 + 12;
            }
        }
    }
}

/*
 * Clear the first entry through the existing pointer, then reset the input delay and
 * list mask. The rest of the entries are left in place.
 */
void shop_recovery_clear_first_entry_and_list_flags(void *entry)
{
    Obj27 *object = entry;

    u16 previous;

    *object->w18 = 0;
    previous = object->h1E;
    object->h1C = 0;
    object->h1E = previous ^ previous;
}

/*
 * Size the list for eligible actors. Return 0 for no rows or 1 with the first marked
 * squad slot selected and the member panel callback installed.
 */
s32 shop_recovery_init_member_list(void *record)
{
    Obj27 *object = record;
    Ovl16List *list = (Ovl16List *)&object->w18;
    s16 slot;
    s16 any = 0;

    object->h = 0;
    list->flags ^= list->flags;
    /*
     * Enable both checks in ovl16_entry_mark. Battle mask 2 gives mark 2, then zero
     * HP overrides it with mark 1. A null actor always gives zero.
     */
    list->flags |= 3;
    for (slot = 0; slot < 5; slot++) {
        if (ovl16_entry_mark(list, list->entries[slot]) != 0) {
            Ovl16ListEntry *entry = list->entries[slot];
            if (class_get_unit_size(entry->primary_class_id.bytes.low, entry->secondary_class_id.bytes.low) == 2) {
                object->h += 28 + 8;
            } else {
                object->h += 24 + 12;
            }
            any = 1;
        }
    }
    if (!any) {
        return 0;
    }
    /*
     * Each marked row adds 36 pixels. Add 11 for the panel and
     * anchor its bottom at Y 230.
     */
    object->h += 11;
    SELECTED_SLOT(object) = 0;
    object->w = 124;
    object->x = 30;
    object->y = 230 - object->h;
    for (slot = 0; slot < 5; slot++) {
        if (ovl16_entry_mark(list, list->entries[SELECTED_SLOT(object)])) {
            break;
        }
        (SELECTED_SLOT(object))++;
    }
    object->fn = shop_recovery_draw_member_panel;
    object->win = 0;
    return 1;
}

/* === Yes and No prompts === */

/*
 * Confirm returns the highlighted value, 1 for Yes or 0 for No. Cancel returns No.
 * Up selects Yes and down selects No. Return -1 while waiting.
 */
static inline s16 ShopYesNo27(void)
{
    if (D_800E79B0 & 0x8000) {
        return D_8022CB2A;
    }
    if (D_800E79B0 & 0x4000) {
        return 0;
    }
    if (D_800E9BE4[0] & 0x800) {
        if (D_8022CB2A != 1) {
            func_0003fb94((SoundChannel *)D_800EB1F0, 2);
        }
        D_8022CB2A = 1;
    } else if (D_800E9BE4[0] & 0x400) {
        if (D_8022CB2A != 0) {
            func_0003fb94((SoundChannel *)D_800EB1F0, 2);
        }
        D_8022CB2A = 0;
    }
    return -1;
}

/*
 * Return 0 while waiting, 1 for Yes or 2 for No. Ignore input until the confirmation
 * panel exists and field18 exceeds 200. An answer requests panel closure.
 */
s32 shop_recovery_poll_confirmation(void)
{
    Obj27 *o = D_8022CB20;
    ShopWindows *windows = (ShopWindows *)&o->w18;
    s16 r;
    if (o->w24 == 0) {
        return 0;
    }
    D_8022CB28 = 2;
    if (o->w24->field18 <= 200) {
        return 0;
    }
    r = ShopYesNo27();
    if (r == 1) {
        func_0003fb94((SoundChannel *)D_800EB1F0, 0);
        if (windows->second != 0 && !(windows->second->field28 & 2)) {
            func_00052284(windows->second);
            return 1;
        }
        return 1;
    }
    if (r == 0) {
        func_0003fb94((SoundChannel *)D_800EB1F0, 1);
        if (windows->second != 0 && !(windows->second->field28 & 2)) {
            func_00052284(windows->second);
            return 2;
        }
        return 2;
    }
    return 0;
}

/*
 * Default to Yes and open panel 4. Mode 1 uses the initial prompt rectangle and mode
 * 0 uses the price confirmation rectangle from D_8022CB64.
 */
void shop_recovery_open_confirmation(s16 mode)
{
    Obj27 *o = D_8022CB20;
    D_8022CB2A = 1;
    { Ovl16Gfx *_g = (Ovl16Gfx *)(gTitleCardDisplayListCursor++); _g->command = ((unsigned int)(((unsigned int)(0xDE) & ((0x01 << (8)) - 1)) << (24))); _g->argument = (unsigned int)(D_8022CAB8); };
    if (mode == 0) {
        o->w24 = func_00051eb0(4, 0, shop_recovery_draw_confirmation_panel, D_8022CB64[0][0], D_8022CB64[0][1],
                               D_8022CB64[0][2], D_8022CB64[0][3], D_8022CB64[0][4],
                               D_8022CB64[0][5], D_8022CB64[0][6], D_8022CB64[0][7]);
    } else if (mode == 1) {
        o->w24 = func_00051eb0(4, 0, shop_recovery_draw_confirmation_panel, D_8022CB64[1][0], D_8022CB64[1][1],
                               D_8022CB64[1][2], D_8022CB64[1][3], D_8022CB64[1][4],
                               D_8022CB64[1][5], D_8022CB64[1][6], D_8022CB64[1][7]);
    }
}

/* === Menu resources and panel motion === */

/* Load the shared menu images, including the icon banks and the digit texture. */
void shop_recovery_load_menu_resources(void)
{
    D_8022D108 = resource_load_decompressed(0x1DB3672);
    D_8022D10C = resource_load_decompressed(0x1DBB2AC);
    D_8022D110 = resource_load_decompressed(0x1DB47A0);
    D_8022D114 = resource_load_decompressed(0x1DC3320);
    D_8022D118 = resource_load_decompressed(0x1DF98EA);
    D_8022D11C = resource_load_decompressed(0x1DB156C);
    D_8022D120 = resource_load_decompressed(0x1DC2EE8);
    D_8022D100 = resource_load_decompressed(0x1DC873E);
    D_8022D104 = resource_load_decompressed(0x1DCB92C);
    func_00051cc0();
}

/* Free the nine resources acquired by shop_recovery_load_menu_resources. */
void shop_recovery_free_menu_resources(void)
{
    resource_free(D_8022D108);
    resource_free(D_8022D10C);
    resource_free(D_8022D110);
    resource_free(D_8022D114);
    resource_free(D_8022D118);
    resource_free(D_8022D11C);
    resource_free(D_8022D120);
    resource_free(D_8022D100);
    resource_free(D_8022D104);
    panel_destroy_all();
}

/* Set the destination rectangle and request a panel move when both arguments exist. */
static inline void Win27_MoveTo(Panel *w, s16 *r)
{
    if (w == 0 || r == 0) {
        return;
    }
    w->field1E = 8;
    w->field26 |= 1;
    w->field3C = r[0];
    w->field40 = r[1];
    w->field44 = r[2];
    w->field48 = r[3];
    panel_init_rect_motion(w);
}

/* Copy the four coordinates into the panel's second rectangle at +0x4C. */
static inline void Win27_SetRect4C(Panel *w, Rect27 *r)
{
    w->field4C = r->x0;
    w->field50 = r->y0;
    w->field54 = r->x1;
    w->field58 = r->y1;
}

/* Request closure only for a present panel with mask 2 clear in field28. */
static inline void Win27_Close(Panel *w)
{
    if (w != 0 && !(w->field28 & 2)) {
        func_00052284(w);
    }
}

/* === Menu task and dialogue responses === */

/*
 * Handle one child task message and return zero. The dialogue task reads the state
 * to distinguish ready (0x109), selection (0x10A), cancel or empty list (0x10B) and
 * insufficient funds (0x10C).
 */
s32 shop_recovery_run_menu_task(u16 msg, Task27 *t)
{
    Obj27 *o = (Obj27 *)((u8 *)t + 0x18);
    /*
     * ShopWindows overlays the list at Obj27 +0x18. The panel pointers at +0x20 and
     * +0x24 reach beyond the 0x38 byte Task27 stride.
     */
    ShopWindows *windows = (ShopWindows *)&o->w18;
    Rect27 a;
    Rect27 b;
    Rect27 r;
    Rect27 r2;
    Rect27 r3;
    s16 res;
    switch (msg) {
        case 0x11:
            shop_recovery_release_task(t);
            break;
        case 0x10:
            (*(u8 * *)((u8 *)(t) + (0))) = D_8022CB84;
            /*
             * Use all five actor pointers in place. Only the row
             * layout skips empty slots.
             */
            o->w18 = (s32 *)D_8022D134;
            o->w14 = 0;
            o->h1C = 0;
            o->w24 = 0;
            o->w20 = 0;
            D_8022CB20 = o;
            D_8022CB28 = 0;
            t->state = 0x100;
            o->h1E ^= o->h1E; /* retail loads the field and xors it (lhu/xor/sh); "= 0" is two instructions shorter */
            break;
        case 0x100:
            a = D_8022D098;
            b = D_8022D098;
            /* Start the balance at zero width and expand it from X 30 to 116. */
            a.y0 = b.y0 = 0xCD;
            a.y1 = b.y1 = 0xE1;
            b.x0 = a.x0 = a.x1 = 0x1E;
            b.x1 = 0x74;
            o->w20 = func_00051eb0(2, 0, shop_recovery_draw_balance_panel, a.x0, a.y0, a.x1, a.y1, b.x0, b.y0, b.x1, b.y1);
            t->state = 0x109;
            break;
        case 0x102:
            r = D_8022D0A0;
            r2 = D_8022D098;
            res = shop_recovery_init_member_list(o);
            /* An empty list reports the same result as cancel. */
            if (res == 0) {
                t->state = 0x10B;
                break;
            }
            r.x1 = o->x + o->w;
            if (o->win == 0) {
                o->win = func_00051eb0(0x401, 0, o->fn, r.x0, r.y0, r.x1, r.y1, o->x, o->y, (s16)(o->x + o->w),
                                       (s16)(o->y + o->h));
            }
            r.x1 = r.x0 + o->w;
            Win27_SetRect4C((Panel *)o->win, &r);
            /*
             * Place the balance five pixels above the list and wait
             * nine ticks before polling.
             */
            r2.y0 = o->y - 0x19;
            r2.y1 = o->y - 5;
            r2.x0 = o->x;
            r2.x1 = r2.x0 + 0x56;
            Win27_MoveTo((Panel *)o->w20, &r2.x0);
            r2.x0 = r2.x1 = 10;
            Win27_SetRect4C((Panel *)o->w20, &r2);
            t->hE = 9;
            t->hC = 0x103;
            t->state = 0;
            break;
        case 0x103:
            res = func_0027E8B0(o);
            D_8022CB28 = 1;
            if (res == 1) {
                func_0003fb94((SoundChannel *)D_800EB1F0, 0);
                t->state = 0x10A;
            } else if (res == 2) {
                func_0003fb94((SoundChannel *)D_800EB1F0, 1);
                t->state = 0x10B;
            } else if (res == 3) {
                /*
                 * The dialogue task sends this response back to list input
                 * without opening a quote.
                 */
                func_0003fb94((SoundChannel *)D_800EB1F0, 9);
                t->state = 0x10C;
            }
            break;
        case 0x106:
            /*
             * Close the confirmation and member panels, then move the balance back
             * after three ticks.
             */
            Win27_Close(windows->second);
            Win27_Close((Panel *)o->win);
            t->hE = 3;
            t->hC = 0x107;
            t->state = 0;
            break;
        case 0x107:
            r3 = D_8022D098;
            r3.y0 = 0xCD;
            r3.y1 = 0xE1;
            r3.x0 = 0x1E;
            r3.x1 = 0x74;
            Win27_MoveTo((Panel *)o->w20, &r3.x0);
            r3.x0 = r3.x1 = 10;
            Win27_SetRect4C((Panel *)o->w20, &r3);
            t->state = 0x109;
            break;
        case 0x108:
            /* On exit, close all three panels and delay task release by 15 ticks. */
            Win27_Close(windows->second);
            Win27_Close(windows->first);
            Win27_Close((Panel *)o->win);
            t->hE = 0xF;
            t->hC = 0x11;
            t->state = 0;
            break;
        case 0x109:
        case 0x10A:
        case 0x10B:
        case 0x10C:
            break;
    }
    /* Refresh the handles by panel ID even on updates that only publish a response. */
    o->win = panel_find_by_id(0x401);
    o->w20 = panel_find_by_id(2);
    o->w24 = panel_find_by_id(4);
    return 0;
}

/* Return the newly initialized menu child, or null if the task pool is full. */
Task27 *shop_recovery_create_menu_task(void)
{
    return shop_recovery_create_task(shop_recovery_run_menu_task);
}

/*
 * Read the selected squad slot from a task pointer. Task +0x28 is the embedded Obj27
 * at +0x18 plus its selection offset of 0x10.
 */
short shop_recovery_get_selected_slot(void *state)
{
    return ((Obj27 *)state)->h28;
}

/* === Panel callbacks === */

/* Apply the balance panel's alpha byte and draw the available Goth. */
void shop_recovery_draw_balance_panel(Panel *panel, int selector)
{
    Obj27 *o = D_8022CB20;
    Ovl16Gfx *g = gTitleCardDisplayListCursor;
    g->command = 0xFA000000;
    gTitleCardDisplayListCursor = g + 1;
    g->argument = ((unsigned char *)o->w20)[0x19] | 0xFFFFFF00;
    shop_recovery_draw_goth_balance(o);
}

/* Apply the confirmation panel's alpha byte and draw the two choices. */
void shop_recovery_draw_confirmation_panel(Panel *panel, int selector)
{
    Obj27 *o = D_8022CB20;
    Ovl16Gfx *g = gTitleCardDisplayListCursor;
    g->command = 0xFA000000;
    gTitleCardDisplayListCursor = g + 1;
    g->argument = ((u8 *)o->w24)[0x19] | 0xFFFFFF00;
    shop_recovery_draw_yes_no(o);
}

/* Draw names, fees and status icons before placing the cursor over the selected row. */
void shop_recovery_draw_member_panel(Panel *panel, int selector)
{
    Ovl16Gfx *g = gTitleCardDisplayListCursor;
    Obj27 *o = D_8022CB20;
    u8 *q;
    g->command = 0xFA000000;
    q = (u8 *)o->win;
    gTitleCardDisplayListCursor = g + 1;
    g->argument = q[0x19] | 0xFFFFFF00;
    shop_recovery_draw_name_list(o);
    shop_recovery_draw_fee_list(D_8022CB20);
    shop_recovery_draw_member_status_list(D_8022CB20);
    shop_recovery_draw_list_cursor(D_8022CB20);
}
