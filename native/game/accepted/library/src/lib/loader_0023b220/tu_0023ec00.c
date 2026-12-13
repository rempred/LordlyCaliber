#include "common/types.h"
#include "game/battle_image_record.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_types.h"
#include "game/boot_archive_record.h"
#include "game/character_record.h"
#include "game/class_sprite.h"
#include "game/cold_boot_task.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/image_1f_view.h"
#include "game/image_pixel_write.h"

typedef float f32;

typedef struct {
    s32 (*draw)(u8 *o);
    s32 sx;
    s32 sy;
    s32 sz;
    u8 unk10[8];
    void *img;
    u8 unk1C[4];
    f32 mf[4][4];
    u16 flags;
    s16 unk62;
    s16 unk64;
    s16 id;
} Ent23;

typedef struct {
    u8 buffer[0x100];
    u8 *source;
    u8 *start;
    u8 *cursor;
    s32 length;
    s32 ticks;
    u32 size;
    s32 line;
    s16 x, y;
} BootMessage;

typedef struct {
    u8 *image;
    s16 x, y;
} Window;

typedef struct {
    s16 x;
    s16 y;
    s16 z;
    u8 pad6[6];
    s8 nx;
    s8 ny;
    s8 nz;
    u8 a;
} Vtx23;

typedef struct {
    s32 (*draw)(u8 *);
    float matrix[4][4];
    s16 field_44, field_46, field_48;
    u32 color;
    s16 extent;
} StatBar;

typedef struct {
    u8 id;
    u8 pad[3];
    u8 *text;
} Title23;

typedef struct {
    u8 *font;
    u8 *text;
    s16 x;
    s16 y;
} Caption23;

typedef struct {
    s32 w0;
    s32 w4;
    s16 h8;
    s16 hA;
    s32 w[16];
    void *owner;
} Spr23;

typedef struct {
    s32 x0;
    s32 y0;
    s32 x1;
    s32 y1;
} Rect23;

typedef struct {
    u8 *actor;
    BattleImageRecord *image;
    s32 bounds[4];
    s16 x, y;
} BootSprite;

typedef struct {
    Ent23 ent[4];
    void *asset_1A0;
    u8 reserved_1A4[0x98];
    u16 field_23C;
    u8 reserved_23E[2];
    u8 class_id;
    void *resource;
    u16 *pixels;
    BootMessage message;
    Window window;
    s16 y0, y1;
    StatBar bars[7];
    u8 *img5C4;
    Caption23 caption;
    BootSprite sprites[2];
    Window image_window;
    u8 reserved_614[4];
    CharacterRecord record;
    u8 reserved_64C[4];
    u16 flags;
    s16 field_652;
    u8 saved_654, saved_655;
    s16 fade;
} BootContext;

extern BootContext *D_801EFE48;
extern CombatDrawCommand *gTitleCardDisplayListCursor;

/* Screen coordinates use quarter pixels. Advance texture coordinates only
 * along the clipped edges, reversing the horizontal step for mirrored bands. */
#define TITLE_QUARTERS(v) ((s16)((v) << 2))
#define TITLE_CLAMP(v) (TITLE_QUARTERS(v) > 0 ? TITLE_QUARTERS(v) : 0)
#define TITLE_LEFT(x) COMBAT_DRAW_FIELD(TITLE_CLAMP(x), 12, 12)
#define TITLE_TOP(y) COMBAT_DRAW_FIELD(TITLE_CLAMP(y), 0, 12)
#define TITLE_STEP(v, step) ((TITLE_QUARTERS(v) * (step)) >> 7)
#define TITLE_MIN_ZERO(v) ((v) < 0 ? (v) : 0)
#define TITLE_MAX_ZERO(v) ((v) > 0 ? (v) : 0)
#define TITLE_X_SKIP(x) (TITLE_QUARTERS(x) < 0 ? TITLE_MIN_ZERO(TITLE_STEP(x, 1024)) : 0)
#define TITLE_MIRROR_SKIP(x) (TITLE_QUARTERS(x) < 0 ? TITLE_MAX_ZERO(TITLE_STEP(x, -1024)) : 0)
#define TITLE_Y_SKIP(y) (((y) << 2) < 0 ? TITLE_MIN_ZERO(TITLE_STEP(y, 1024)) : 0)
#define TITLE_START(x, y, s, t) (COMBAT_DRAW_FIELD((s) - TITLE_X_SKIP(x), 16, 16) | \
                                  COMBAT_DRAW_FIELD((t) - TITLE_Y_SKIP(y), 0, 16))

#define TITLE_COMMAND(a, b) { \
    CombatDrawCommand *command = gTitleCardDisplayListCursor++; \
    command->first = (a); \
    command->second = (b); \
}

extern CombatDrawCommand D_801F0230[];
extern u16 D_801EFE50[];

static const u8 D_801F04D0[48] = "There is no details message of@nthis charcter.";

extern CombatDrawCommand D_801F01D0[];
extern CombatDrawCommand D_801F0250[];
extern Vtx23 *D_80197178;
extern u8 *D_801969B0;
extern u8 D_801F02B8[];
extern u32 D_801EFE70[];
extern u8 D_801F0320[];
extern Title23 D_801EFF04[27];
extern s8 D_801EFE8C[][2];
extern s8 D_801EFE8D[][2];
extern u8 D_801EFE34[];
extern CombatDrawCommand D_801F0380[];
extern u8 D_801CEAAB;
extern ResourceArchiveTemplate D_801F0490;
extern u8 D_801976DA[];
extern u8 D_800E9C12[];
extern u8 D_801CEAAE;
extern u8 D_801CEAAD;
extern u8 D_801CEAAC;
extern void *D_801EFE4C;
extern s32 D_800E9C0A;

void func_0004ef18(void);
void func_00050604(void);
void func_0004ef34(void *, s32, s32);
void D_801B5CAC(s32 a, s32 b, s32 c);
void bzero(void *p, int n);
void guMtxF2L(void *mf, void *m);
void func_000225d0(void *m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);
void guMtxIdent(void *m);
void guMtxIdentF(float matrix[4][4]);
void func_00022e90(f32 mf[4][4], f32 r, f32 p, f32 h);
void guMtxCatF(f32 m[4][4], f32 n[4][4], f32 r[4][4]);
void D_801AD9D4(Spr23 *s, s32 a);
void D_801ADD88(Spr23 *s, s32 x, s32 y, s32 a, s32 b);
s32 D_801C49A0(s32 x, s32 y, s16 h, s32 a, s32 b, u16 c, void *out);
s32 D_801C8B68(u8 *u);
s32 D_801C8BA4(u8 *u);
u16 D_801C8FB8(u8 *u);
s32 D_801C8C90(u8 *u);
s32 D_801BE9A8(s32 siz, s32 w);
void D_801BA0DC(void *timg, s32 a, s32 b, s32 fmt, s32 siz, s32 stride, s32 height, s32 uls, s32 ult,
    s32 lrs, s32 lrt, s32 c, s32 d, s32 e, s32 f, s32 g, s32 h, s32 i);
s32 D_801BEA0C(s32 siz, s32 w);
void *func_000016C4(void *pointer);
void *resource_alloc(u32);
void *func_0023D090(s32);
void func_0023E494(void);
u32 resource_read_header_size(u32);
void *resource_dma_read(void *, u32);
void *resource_free(void *);
void func_0023E9E0(u8 **);
void D_8017A714(void);
u32 D_801BF59C(u8 *img, u8 *pal, u32 fmt, u32 siz, u32 w, u32 h, u32 x, u32 y);

void func_0023EC00(void)
{
  BootContext *c = D_801EFE48;
  c->y0 = 0x14;
  c->y1 = 0xA2;
  c->window.x = 0x14;
  c->window.y = 0xF2;
  c->field_652 = 0;
}

static inline s32 fadeOut23(s16 *f, u8 step)
{
    if (*f != 0xFF) {
        *f = step + *f;
        if (*f < 0xFF) {
            return 0;
        }
        *f = 0xFF;
        return 1;
    }
    return 0;
}

static inline void close23(BootContext *s)
{
    if (s->window.y >= s->y1) {
        s->window.y -= 8;
        if (s->window.y <= s->y1) {
            s->window.y = s->y1;
            s->y1 = 0xF2;
        }
    }
}

s32 func_0023EC2C(void)
{
    BootContext *s = D_801EFE48;
    u8 step = 25;
    s16 *f = &s->field_652;
    close23(s);
    return fadeOut23(f, step);
}

static inline s32 fade23(s16 *f, u8 step)
{
    if (*f != 0) {
        *f -= step;
        if (*f > 0) {
            return 0;
        }
        *f = 0;
        return 1;
    }
    return 0;
}

static inline void open23(BootContext *s)
{
    if (s->window.y != s->y1) {
        s->window.y += 8;
        if (s->window.y >= s->y1) {
            s->window.y = s->y1;
        }
    }
}

s32 func_0023ECC8(void)
{
    BootContext *s = D_801EFE48;
    u8 step = 25;
    s16 *f = &s->field_652;
    open23(s);
    return fade23(f, step);
}

static void func_0023ED48(void)
{
    BootContext *s = D_801EFE48;
    s16 x = s->window.x;
    s16 y = s->window.y;
    TITLE_COMMAND(0xDE000000, (unsigned int)(D_801F0230));
    TITLE_COMMAND(0xFD100000, (u32)s->pixels);
    TITLE_COMMAND(0xE8000000, 0);
    TITLE_COMMAND(0xF5000100, 0x07000000);
    TITLE_COMMAND(0xE6000000, 0);
    TITLE_COMMAND(0xF0000000, 0x073FC000);
    TITLE_COMMAND(0xE7000000, 0);
    TITLE_COMMAND(0xFD500000, (u32)s->resource);
    TITLE_COMMAND(0xF5500000, 0x07000000);
    TITLE_COMMAND(0xE6000000, 0);
    TITLE_COMMAND(0xF3000000, 0x073BF19A);
    TITLE_COMMAND(0xE7000000, 0);
    TITLE_COMMAND(0xF5480A00, 0);
    TITLE_COMMAND(0xF2000000, 0x0009C0BC);
    TITLE_COMMAND(0xE7000000, 0);
    TITLE_COMMAND(0xE4000000 | TITLE_LEFT(x + 46) | TITLE_TOP(y + 54),
                  TITLE_LEFT(x + 6) | TITLE_TOP(y + 6));
    TITLE_COMMAND(0xE1000000, TITLE_START(x + 6, y + 6, 0, 0));
    TITLE_COMMAND(0xF1000000, 0x04000400);
    TITLE_COMMAND(0xE7000000, 0);
    TITLE_COMMAND(0xE7000000, 0);
}

static void func_0023F068(void)
{
    BootMessage *message;
    if (D_801EFE48->flags & 0x20)
        return;
    message = &D_801EFE48->message;
    message->ticks += 256;
    while (message->ticks > 256) {
        u8 *cursor = message->cursor;
        s16 character = *cursor;
        s16 lead = character & 0xFF;
        if (character == 0) {
            message->ticks = 256;
            D_801EFE48->flags |= 0x20;
        } else {
            u32 first = lead & 0xFFFF;
            if (first <= 0x80 || (((u32)(lead - 0xA0) < 0x40) | (first >= 0xFD))) {
                if (character == '@') {
                    message->cursor = cursor + 2;
                    switch (cursor[1]) {
                    case 'c':
                        message->length = 0;
                        break;
                    case 's':
                        message->ticks = -0x800;
                        break;
                    case 'w':
                        message->ticks = -0x2000;
                        break;
                    case 'n':
                        message->buffer[message->length++] = '\n';
                        if (++message->line < 3)
                            message->ticks += 256;
                        break;
                    }
                } else {
                    message->buffer[message->length++] = *message->cursor++;
                }
            } else {
                message->buffer[message->length++] = *message->cursor++;
                message->buffer[message->length++] = *message->cursor++;
            }
        }
        message->ticks -= 256;
    }
    message->buffer[message->length] = 0;
}

void func_0023F20C(void)
{
    unsigned char *state = *(unsigned char **)0x801EFE48;

    *(unsigned short *)(state + 0x650) |= 0x10;
}

int func_0023F224(void)
{
    return (*(unsigned short *)((signed char *)(*(void **)0x801EFE48) + (0x650))) & 0x20;
}

#define COMMAND(first_word, second_word) { \
    CombatDrawCommand *command = g_display_list_cursor++; \
    command->first = (first_word); \
    command->second = (second_word); \
}

#define COORD(value) ((u32)(s32)((value) * 4.0f) & 0xfff)
#define PIPE_SYNC() COMMAND(0xE7000000, 0)
#define MAX_ZERO(n) ((n) < 0 ? 0 : (n))
#define MIN_HEIGHT(n) ((n) <= 240 ? (n) : 240)

static void func_0023F238(void)
{
    BootContext *context = D_801EFE48;
    BootMessage *message = &context->message;
    if (context->flags & 0x10) {
        Window *window = &context->window;
        PIPE_SYNC();
        PIPE_SYNC();
        COMMAND(0xED000000 | COORD(MAX_ZERO(window->x + 48)) << 12 | COORD(MAX_ZERO(window->y + 8)),
                COORD(window->x + 274 == 320 ? 319 : window->x + 274) << 12 |
                COORD(MIN_HEIGHT(window->y + 53) == 240 ? 239 : MIN_HEIGHT(window->y + 53)));
        PIPE_SYNC();
        func_0004ef18();
        func_00050604();
        PIPE_SYNC();
        COMMAND(0xF9000000, 0xFFFFFF01);
        COMMAND(0xE2001E01, 1);
        COMMAND(0xE3001001, 0x8000);
        COMMAND(0xFD100000, (u32)D_801EFE50);
        COMMAND(0xE8000000, 0);
        COMMAND(0xF5000100, 0x07000000);
        COMMAND(0xE6000000, 0);
        COMMAND(0xF0000000, 0x0703C000);
        PIPE_SYNC();
        func_0004ef34(message->buffer, window->x + message->x, window->y + message->y);
        if (message->line >= 3) {
            message->y -= 14;
            message->line--;
        }
        PIPE_SYNC();
        COMMAND(0xE2001E01, 0);
        PIPE_SYNC();
        COMMAND(0xED000000, 0x004FC3BC);
        PIPE_SYNC();
    }
}

void func_0023F604(void)
{
    if (D_801EFE48->flags & 0x10) {
        func_0023F068();
    }
}

static inline u8 *find_message(u8 *text, u32 size, u8 id)
{
    u32 offset = 0;
    u8 *cursor = text;

    if (offset < size) {
        int marker = '$';
        s32 key = id;
        u32 limit = size;

        do {
            if (*cursor++ == marker) {
                s32 number = (cursor[0] - '0') * 100 + (cursor[1] - '0') * 10
                           + (cursor[2] - '0');
                cursor += 3;
                offset += 3;
                if (key == number)
                    return cursor;
            }
        } while (++offset < limit);
    }
    return (u8 *)D_801F04D0;
}

void func_0023F638(u8 class_id)
{
    BootContext *context = D_801EFE48;
    BootMessage *message;
    void *resource = class_load_sprite(class_id, 0, &context->pixels);

    context->class_id = class_id;
    context->resource = resource;
    message = &D_801EFE48->message;
    message->cursor = message->start = find_message(message->source, message->size, class_id);
    message->length = 0;
    message->ticks = 256;
    message->line = 0;
    message->x = 50;
    message->y = 8;
}

void func_0023F760(void)
{
    unsigned char *state = *(unsigned char **)0x801EFE48;

    *(unsigned short *)(state + 0x650) |= 4;
}

void func_0023F778(void)
{
    BootContext *s = D_801EFE48;
    if (s->flags & 4) {
        {
            CombatDrawCommand *_g = gTitleCardDisplayListCursor++;
            _g->first = 0xDE000000;
            _g->second = (u32)D_801F01D0;
        }
        D_801B5CAC((s32)s->window.image, s->window.x, s->window.y);
        {
            CombatDrawCommand *_g = gTitleCardDisplayListCursor++;
            _g->first = 0xE7000000;
            _g->second = 0;
        }
        func_0023ED48();
        func_0023F238();
    }
}

static void func_0023F804(void)
{
    Window *window;
    s32 i;
    TITLE_COMMAND(0xDE000000, (unsigned int)(D_801F0250));
    i = 0;
    {
        CombatDrawCommand *_g = gTitleCardDisplayListCursor++;
        _g->first = 0xFA000000;
        window = &D_801EFE48->image_window;
        _g->second = (u8)D_801EFE48->field_652;
    }
    do {
        D_801B594C((Size1F *)window->image, 0, 0, ((Size1F *)window->image)->w,
                   16, window->x, i * 16);
        i++;
        TITLE_COMMAND(0xE7000000, 0);
    } while (i < 8);
    D_801B594C((Size1F *)window->image, 0, 0, ((Size1F *)window->image)->w,
                   ((Size1F *)window->image)->h, window->x, i * 16);
    TITLE_COMMAND(0xE7000000, 0);
}

static void func_0023F938(s16 a, s16 b, s16 c)
{
    Vtx23 *v = D_80197178;
    s32 i;
    for (i = 0; i < 16; i++) {
        bzero(D_80197178, 0x10);
        if ((u32)(i % 4) >= 2) {
            D_80197178->x = 0;
        } else {
            D_80197178->x = -a;
        }
        if (i == 0 || i == 3 || (u32)(i - 4) < 4 || (u32)(i - 13) < 2) {
            D_80197178->y = b;
        } else {
            D_80197178->y = -b;
        }
        if ((u32)i < 4 || (u32)(i - 5) < 2 || i == 8 || i == 11) {
            D_80197178->z = c;
        } else {
            D_80197178->z = -c;
        }
        if ((u32)i < 4) {
            D_80197178->nz = 0x7F;
        } else if ((u32)(i - 4) < 4) {
            D_80197178->ny = 0x7F;
        } else if ((u32)(i - 8) < 4) {
            D_80197178->ny = -0x7F;
        } else {
            D_80197178->nz = -0x7F;
        }
        D_80197178->a = 0xFF;
        D_80197178++;
    }
    {
        CombatDrawCommand *_g = gTitleCardDisplayListCursor++;
        _g->first = 0x01010020;
        _g->second = (u32)v;
    }
    for (i = 0; i < 16; i += 4) {
        {
            CombatDrawCommand *_g = gTitleCardDisplayListCursor++;
            _g->first = 0x06000000 | (COMBAT_DRAW_FIELD(i * 2, 16, 8) |
                        COMBAT_DRAW_FIELD((i + 1) * 2, 8, 8) | COMBAT_DRAW_FIELD((i + 2) * 2, 0, 8));
            _g->second = COMBAT_DRAW_FIELD(i * 2, 16, 8) | COMBAT_DRAW_FIELD((i + 2) * 2, 8, 8) |
                         COMBAT_DRAW_FIELD((i + 3) * 2, 0, 8);
        }
        TITLE_COMMAND(0xE7000000, 0);
    }
}

s32 func_0023FBD8(u8 *o)
{
    StatBar *bar = (StatBar *)o;
    TITLE_COMMAND(0xE7000000, 0);
    func_000225d0(D_801969B0, -160.0f, 160.0f, -120.0f, 120.0f, 1.0f, 2000.0f, 1.0f);
    guMtxIdent(D_801969B0 + 0x40);
    TITLE_COMMAND(0xDA380007, (u32)((D_801969B0 += 0x40) - 0x40));
    TITLE_COMMAND(0xDA380002, (u32)((D_801969B0 += 0x40) - 0x40));
    TITLE_COMMAND(0xDE000000, (u32)(D_801F02B8));
    TITLE_COMMAND(0xDB0A0000, (u32)(bar->color));
    TITLE_COMMAND(0xDB0A0004, (u32)(bar->color));
    guMtxF2L(bar->matrix, D_801969B0);
    TITLE_COMMAND(0xDA380001, (u32)(D_801969B0));
    TITLE_COMMAND(0xFA000000, (u32)((u8)D_801EFE48->field_652));
    func_0023F938(bar->field_44, bar->field_46, bar->field_48);
    TITLE_COMMAND(0xD8380002, (u32)(0x40));
    D_801969B0 += 0x40;
    return 0;
}

void func_0023FDCC(BootActor *actor)
{
    BootContext *context = D_801EFE48;
    CharacterRecord *record = &context->record;
    u16 value;

    record->primary_class_id = actor->primary_class;
    record->secondary_class_id = actor->secondary_class;
    func_8016F11C(record, 8);
    actor->stats[0] = record->max_hp;
    actor->stats[1] = record->strength;
    value = record->vitality;
    actor->stats[2] = value;
    actor->stats[3] = record->intelligence;
    actor->stats[4] = record->mentality;
    actor->stats[5] = record->agility;
    actor->stats[6] = record->dexterity;

    {
        s32 index;
        s32 row_offset;
        u16 *stat;
        for (stat = actor->stats, index = 0, row_offset = 0; index < 7; index++, stat++, row_offset--) {
            StatBar *bar = &D_801EFE48->bars[index];
            bar->field_44 = 0;
            bar->field_46 = 2;
            bar->field_48 = 2;
            bar->color = D_801EFE70[index];
            bar->extent = (*stat / 150.0f) * 60.0f;
            guMtxIdentF(bar->matrix);
            value = 10;
            bar->matrix[3][0] = 105.0f;
            bar->draw = func_0023FBD8;
            bar->matrix[3][1] = 75 + 8 * row_offset;
            bar->matrix[3][2] = -value;
        }
    }
}

void func_0023FF6C(void)
{
    f32 m[4][4];
    s32 i;
    StatBar *bar;
    f32 (*mtx)[4];
    if (!(D_801EFE48->flags & 2)) {
        return;
    }
    for (i = 0; i < 7; i++) {
        bar = &D_801EFE48->bars[i];
        mtx = bar->matrix;
        if (bar->field_44 < bar->extent) {
            bar->field_44 += 2;
            if (bar->field_44 < bar->extent) {
                goto rot;
            }
        }
        bar->field_44 = bar->extent;
    rot:
        func_00022e90(m, 5.0f, 0.0f, 0.0f);
        guMtxCatF(m, mtx, mtx);
    }
}

static void func_00240048(void)
{
    Size1F *s = (Size1F *)D_801EFE48->img5C4;
    TITLE_COMMAND(0xDE000000, (unsigned int)(D_801F0320));
    TITLE_COMMAND(0xFA000000, (COMBAT_DRAW_FIELD((u8)D_801EFE48->field_652, 0, 8)));
    TITLE_COMMAND(0xE3001001, 0x8000);
    TITLE_COMMAND(0xFD100000, (u32)((u8 *)s + (D_801BE978(0, s->w, s->h) + 8)));
    TITLE_COMMAND(0xE8000000, 0);
    TITLE_COMMAND(0xF5000100, 0x07000000);
    TITLE_COMMAND(0xE6000000, 0);
    TITLE_COMMAND(0xF0000000, 0x0703C000);
    TITLE_COMMAND(0xE7000000, 0);
    D_801B5CAC((s32)s, 0xFF, 0x2B);
    TITLE_COMMAND(0xE7000000, 0);
}

void func_002401C8(u8 id)
{
    BootContext *c = D_801EFE48;
    Caption23 *cap = &c->caption;
    u32 i;
    u8 *s;
    s32 w;
    s32 k;
    c->caption.text = D_801EFE34;
    for (i = 0; i < 27; i++) {
        if (D_801EFF04[i].id == id) {
            cap->text = D_801EFF04[i].text;
        }
    }
    s = cap->text;
    w = 0;
    while (*s != 0) {
        k = (*s++ - 'A') * 2;
        w -= ((s8 *)D_801EFE8C)[k];
        w += 16 - ((s8 *)D_801EFE8D)[k];
    }
    cap->x = 0x113 - w;
    cap->y = 0x1E;
}

static inline s32 FontCell23(u8 c)
{
    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'A';
    }
    return 58;
}

static void func_0024027C(void)
{
    BootContext *c = D_801EFE48;
    Caption23 *cap = &c->caption;
    u8 *s;
    s32 x;
    s32 y;
    s32 ch;
    s16 idx;
    s32 k;
    s32 row;
    s32 ss;
    s32 tt;
    s32 *ps = &ss;
    TITLE_COMMAND(0xE7000000, 0);
    TITLE_COMMAND(0xE3001001, 0x8000);
    TITLE_COMMAND(0xFD100000, (u32)c->caption.font);
    TITLE_COMMAND(0xE8000000, 0);
    TITLE_COMMAND(0xF5000100, 0x07000000);
    TITLE_COMMAND(0xE6000000, 0);
    TITLE_COMMAND(0xF0000000, 0x0703C000);
    TITLE_COMMAND(0xE7000000, 0);
    TITLE_COMMAND(0xFA000000, (COMBAT_DRAW_FIELD((u8)c->field_652, 0, 8)));
    s = cap->text;
    x = cap->x;
    y = cap->y;
    while (*s != 0) {
        ch = *s++;
        k = (ch - 'A') * 2;
        idx = FontCell23(ch);
        *ps = (s16)(idx % 16) * 16;
        row = idx / 16;
        *(&tt) = row * 16;
        x -= ((s8 *)D_801EFE8C)[k];
        if (k != 60) {
            TITLE_COMMAND(0xFD48007F, (u32)(cap->font + 0x20));
            TITLE_COMMAND(0xF5480200, 0x07000000);
            TITLE_COMMAND(0xE6000000, 0);
            TITLE_COMMAND(0xF4000000 | COMBAT_DRAW_FIELD(ss << 1, 12, 12) | COMBAT_DRAW_FIELD(tt << 2, 0, 12),
                          0x07000000 | COMBAT_DRAW_FIELD((ss + 16) << 1, 12, 12) |
                          COMBAT_DRAW_FIELD((tt + 16) << 2, 0, 12));
            TITLE_COMMAND(0xE7000000, 0);
            TITLE_COMMAND(0xF5400200, 0);
            TITLE_COMMAND(0xF2000000 | COMBAT_DRAW_FIELD(ss << 2, 12, 12) | COMBAT_DRAW_FIELD(tt << 2, 0, 12),
                          COMBAT_DRAW_FIELD((ss + 16) << 2, 12, 12) | COMBAT_DRAW_FIELD((tt + 16) << 2, 0, 12));
            TITLE_COMMAND(0xE7000000, 0);
            TITLE_COMMAND(0xE4000000 | TITLE_LEFT(x + 16) | TITLE_TOP(y + 16),
                          TITLE_LEFT(x) | TITLE_TOP(y));
            TITLE_COMMAND(0xE1000000, TITLE_START(x, y, ss << 5, tt << 5));
            TITLE_COMMAND(0xF1000000, 0x04000400);
            TITLE_COMMAND(0xE7000000, 0);
        }
        x += 16 - ((s8 *)D_801EFE8D)[k];
        TITLE_COMMAND(0xE7000000, 0);
    }
}

void func_00240720(u8 *u)
{
    BootSprite *e = &D_801EFE48->sprites[0];
    s32 *xy = e->bounds;
    Spr23 s;

    s = *(Spr23 *)(((u8 *)((BattleRosterRecord *)u)->primary_children[0]) + 0x44);
    s.w0 = ((BattleRosterRecord *)u)->body_resource_key;
    s.owner = ((BattleRosterRecord *)u)->primary_children[0];
    D_801AD9D4(&s, 0);
    D_801ADD88(&s, ((BattleRosterRecord *)u)->primary_class_id.word,
               ((BattleRosterRecord *)u)->secondary_class_id.word, D_801C8B68(u), D_801C8BA4(u));
    e->image = (BattleImageRecord *)D_801C49A0(
        ((BattleRosterRecord *)u)->primary_class_id.word, ((BattleRosterRecord *)u)->secondary_class_id.word,
        s.hA, D_801C8B68(u), D_801C8BA4(u), D_801C8FB8(u), xy);
    e->actor = u;
    e->x = 0xF0 - e->bounds[2];
    e->y = e->bounds[1] + 0x87;
    if (D_801C8C90(u) != 0) {
        e = &D_801EFE48->sprites[1];
        xy = e->bounds;
        s = *(Spr23 *)(((u8 *)((BattleRosterRecord *)u)->primary_children[1]) + 0x44);
        s.w0 = ((BattleRosterRecord *)u)->body_resource_key;
        s.owner = ((BattleRosterRecord *)u)->primary_children[1];
        D_801AD9D4(&s, 0);
        D_801ADD88(&s, ((BattleRosterRecord *)u)->primary_class_id.word,
                   ((BattleRosterRecord *)u)->secondary_class_id.word, D_801C8B68(u), D_801C8BA4(u));
        e->image = (BattleImageRecord *)D_801C49A0(
            ((BattleRosterRecord *)u)->primary_class_id.word, ((BattleRosterRecord *)u)->secondary_class_id.word,
            s.hA, D_801C8B68(u), D_801C8BA4(u), D_801C8FB8(u), xy);
        e->actor = u;
        e->x = 0xE4 - e->bounds[2];
        e->y = e->bounds[1] + 0x8A;
    }
}

void func_00240964(BattleImageRecord *img, s16 x, s16 y)
{
    s32 stride = D_801BE9A8(2, img->w);
    BattleImageRecord *mask = (BattleImageRecord *)((u8 *)img + (stride * img->h + 8));
    s32 band = 0x800 / stride;
    s32 row;
    s32 n;
    for (row = 0; row < img->h; row += band) {
        n = band;
        if (img->h - row < band) {
            n = img->h - row;
        }
        D_801BA0DC(mask->data, 0x100, 0, 4, 1, D_801BEA0C(1, mask->w), mask->h, 0, row,
                      D_801BEA0C(1, mask->w) - 1, row + n - 1, 0, 0, 0, 0, 0, 0, 0);
        D_801BA0DC(img->data, 0, 1, 0, 2, D_801BEA0C(2, img->w), img->h, 0, row,
                      D_801BEA0C(2, img->w) - 1, row + n - 1, 0, 0, 0, 0, 0, 0, 0);
        TITLE_COMMAND(0xE7000000, 0);
        TITLE_COMMAND(0xE4000000 | TITLE_LEFT(x + img->w) | TITLE_TOP(y + row + n),
                      TITLE_LEFT(x) | TITLE_TOP(y + row));
        TITLE_COMMAND(0xE1000000,
                      COMBAT_DRAW_FIELD(((D_801BEA0C(img->siz, img->w) - 1) << 5) - TITLE_MIRROR_SKIP(x), 16, 16) |
                      COMBAT_DRAW_FIELD((row << 5) - TITLE_Y_SKIP(y + row), 0, 16));
        TITLE_COMMAND(0xF1000000, 0xFC000400);
        TITLE_COMMAND(0xE7000000, 0);
        TITLE_COMMAND(0xE7000000, 0);
    }
}

static void func_00240D20(void)
{
    BootContext *c = D_801EFE48;
    u8 **target;
    TITLE_COMMAND(0xDE000000, (unsigned int)(D_801F0380));
    TITLE_COMMAND(0xFA000000, (COMBAT_DRAW_FIELD((u8)c->field_652, 0, 8)));
    target = &c->sprites[0].actor;
    if (battle_actor_secondary_class_is_one(c->sprites[0].actor)) {
        func_00240964(c->sprites[0].image, c->sprites[0].x - 10, c->sprites[0].y - 5);
        func_00240964(c->sprites[0].image, c->sprites[0].x + 10, c->sprites[0].y);
        func_00240964(c->sprites[0].image, c->sprites[0].x - 3, c->sprites[0].y + 5);
    } else {
        func_00240964(c->sprites[0].image, c->sprites[0].x, c->sprites[0].y);
    }
    if (D_801C8C90(*target)) {
        func_00240964(D_801EFE48->sprites[1].image, D_801EFE48->sprites[1].x,
                                 D_801EFE48->sprites[1].y);
    }
    TITLE_COMMAND(0xE7000000, 0);
    TITLE_COMMAND(0xE7000000, 0);
    TITLE_COMMAND(0xE3000A01, 0);
    TITLE_COMMAND(0xE7000000, 0);
}

void func_00240EB0(void)
{
    unsigned char *state = *(unsigned char **)0x801EFE48;

    *(unsigned short *)(state + 0x650) |= 2;
}

void func_00240EC8(void)
{
    s32 i;
    u8 *o;
    if (D_801EFE48->flags & 2) {
        func_0023F804();
        for (i = 0; i < 7; i++) {
            o = (u8 *)D_801EFE48 + 0x378 + i * 0x54;
            (*(void (**)(u8 *))o)(o);
        }
        func_00240048();
        func_0024027C();
        func_00240D20();
    }
}

s32 func_00240F50(void)
{
    BootContext *c = D_801EFE48;
    s32 r;
    c->fade -= 8;
    if ((s16)c->fade > 0) {
        r = 0;
        D_801CEAAB = c->fade;
    } else {
        r = 1;
        D_801CEAAB = 0;
        c->fade = 0;
    }
    return r;
}

s32 func_00240F98(void)
{
    BootContext *c = D_801EFE48;
    c->fade += 8;
    if (c->fade >= 0xFF) {
        D_801CEAAB = 0xFF;
        c->fade = 0xFF;
        return 1;
    }
    D_801CEAAB = c->fade;
    return 0;
}

void func_00240FF0(void)
{
    BootContext *s = D_801EFE48;
    s32 i;
    if (s->resource != 0) {
        func_000016C4(s->resource);
        s->resource = 0;
        s->pixels = 0;
    }
    D_801EFE48->flags &= 3;
    for (i = 0; i < 2; i++) {
        BootSprite *e = &D_801EFE48->sprites[i];
        if (e->image != 0) {
            func_000016C4(e->image);
            e->image = 0;
        }
    }
    D_801EFE48->flags &= ~2;
}

static inline void init_template(ResourceArchiveTemplate *out)
{
    *out = D_801F0490;
}

static inline void load_first(s32 handle)
{
    BootContext *context = D_801EFE48;
    context->asset_1A0 = func_0023D090(handle);
}

static inline void load_text(s32 handle)
{
    BootContext *context;
    ResourceArchiveTemplate arc, req;
    init_template(&arc);
    init_template(&req);
    context = D_801EFE48;
    arc.input.size = resource_read_header_size(handle);
    arc.input.buffer = resource_alloc(arc.input.size);
    resource_dma_read(arc.input.buffer, handle);
    boot_resource_archive_load_many(&arc.input, &req.request, 1);
    resource_free(arc.input.buffer);
    context->message.size = req.request.size;
    context->message.source = req.request.buffer;
}

static inline void load_image(s32 handle)
{
    BootContext *context = D_801EFE48;
    context->image_window.image = func_0023D090(handle);
    context->image_window.x = 200;
    context->image_window.y = 0;
}

void func_002410A0(void)
{
    D_801EFE48 = resource_alloc(sizeof(BootContext));
    bzero(D_801EFE48, sizeof(BootContext));
    load_first(0x36BC52);
    func_0023E494();
    load_text(0x36A070);
    func_0023E9E0(&D_801EFE48->window.image);
    load_image(0x36AB9C);
    {
        BootContext *first = D_801EFE48;
        void *asset = func_0023D090(0x36AA92);
        BootContext *second = D_801EFE48;
        first->img5C4 = asset;
        second->caption.font = func_0023D090(0x1DD375A);
    }
    D_801EFE48->saved_654 = *D_801976DA;
    *D_801976DA = 24;
    D_801EFE48->saved_655 = *D_800E9C12;
    *D_800E9C12 = 1;
    D_801CEAAC = D_801CEAAD = D_801CEAAE = 0;
    D_801EFE48->fade = 255;
    D_801EFE48->field_23C = 0;
    D_801EFE48->flags |= 1;
    func_00050604();
}

void func_0024128C(void)
{
    BootContext *s;
    void **pp;
    s32 i;
    s32 off;
    (*(u8 *)((u8 *)(&D_800E9C0A) + (8))) = D_801EFE48->saved_655;
    *D_801976DA = D_801EFE48->saved_654;
    for (i = 0, off = 0x1AC; i < 6; off += 0x18) {
        pp = (void **)((u8 *)D_801EFE48 + off);
        i++;
        if (*pp != 0) {
            func_000016C4(*pp);
            *pp = 0;
        }
    }
    s = D_801EFE48;
    if (s->asset_1A0 != 0) {
        func_000016C4(s->asset_1A0);
        s->asset_1A0 = 0;
        s = D_801EFE48;
    }
    if (s->ent[3].img != 0) {
        func_000016C4(s->ent[3].img);
        s->ent[3].img = 0;
    }
    s = D_801EFE48;
    if (s->ent[2].img != 0) {
        func_000016C4(s->ent[2].img);
        s->ent[2].img = 0;
    }
    func_000016C4(D_801EFE4C);
    s = D_801EFE48;
    {
        void *p = s->window.image;
        D_801EFE4C = 0;
        if (p != 0) {
            func_000016C4(p);
            s->window.image = 0;
        }
    }
    s = D_801EFE48;
    if (s->message.source != 0) {
        func_000016C4(s->message.source);
        s->message.source = 0;
        s = D_801EFE48;
    }
    if (s->resource != 0) {
        func_000016C4(s->resource);
        s->resource = 0;
        s->pixels = 0;
    }
    s = D_801EFE48;
    if (s->image_window.image != 0) {
        func_000016C4(s->image_window.image);
        s->image_window.image = 0;
        s = D_801EFE48;
    }
    if (s->img5C4 != 0) {
        func_000016C4(s->img5C4);
        s->img5C4 = 0;
    }
    s = D_801EFE48;
    {
        void *p = s->caption.font;
        i = 0;
        if (p != 0) {
            func_000016C4(p);
            s->caption.font = 0;
        }
    }
    for (off = 0x5D4; i < 2; off += 0x1C) {
        pp = (void **)((u8 *)D_801EFE48 + off + 4);
        i++;
        if (*pp != 0) {
            func_000016C4(*pp);
            *pp = 0;
        }
    }
    D_8017A714();
    func_000016C4(D_801EFE48);
    D_801EFE48 = 0;
}

void func_00241494(u8 *dst, s32 dx, s32 dy, u8 *src, Rect23 r)
{
    u8 *sImg = src + 8;
    u8 *sPal = sImg + D_801BE978(src[3], ((Size1F *)src)->w, ((Size1F *)src)->h);
    u8 *dImg = dst + 8;
    u8 *dPal = dImg + D_801BE978(dst[3], ((Size1F *)dst)->w, ((Size1F *)dst)->h);
    s32 i, j;
    for (j = 0; j < r.y1 - r.y0; j++) {
        for (i = 0; i < r.x1 - r.x0; i++) {
            D_801BEF14(dImg, (u16 *)dPal, dst[2], dst[3], ((Size1F *)dst)->w, ((Size1F *)dst)->h, dx + i, dy + j,
                          D_801BF59C(sImg, sPal, src[2], src[3], ((Size1F *)src)->w, ((Size1F *)src)->h,
                                        r.x0 + i, r.y0 + j));
        }
    }
}
