/*
 * Create and draw layered cutscene sprites, including edge indicators.
 * Step actor height and facing changes, interpolate colors and apply
 * sepia to scene images.
 */
#include "common/types.h"
#include "game/battle_image_record.h"
#include "game/battle_scene.h"
#include "game/boot_memory_copy.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_scene.h"
#include "game/image_1f_view.h"
#include "game/loader_scene.h"

typedef float f32;

typedef struct {
    s16 mode, progress, duration;
    float height;
} HeightChange;

typedef struct { s32 m[16]; } Mtx29;

struct LoaderSpriteEntry {
    u8 channels[16], deltas[16];
    void *callback;
    int x, y, slot, sourceArt, record, delay, frame;
    short field40, sequence, field44, field46, field48;
    u8 layer, field4B, selector;
};

typedef struct {
    void *data;
    s16 h4;
} Grid29;

typedef struct {
    s16 x[4];
    s16 y[4];
} Quad29;

typedef struct {
    u16 h[8];
} Vtx29;

typedef struct {
    u8 kind;
    u8 r;
    u8 g;
    u8 b;
    u8 c[3];
} Tint29;

typedef struct { u8 from[3], to[3]; s16 draw, duration, elapsed; } ColorChange;

typedef struct {
    s16 duration, elapsed;
    u8 from[3], current[3], to[3];
    u8 pad0D[0x43];
} ColorRecord;

typedef struct {
    s16 total;
    s16 t;
    u8 cur[3];
    u8 from[3];
    u8 to[3];
} Fade29;

typedef struct {
    s16 phase[4];
} PhaseTable;

typedef struct {
    s16 start, distance, rate, elapsed, direction;
} PhaseChange;

typedef struct {
    s16 v[12];
} Steps29A;

extern u8 D_8018FC19;
extern f32 D_8022A720;
extern f32 D_8022A734;
extern f32 D_8022A738;
extern f32 D_8022A73C;
extern f32 D_8022A740;
extern f32 D_8022A744;
extern f32 D_8022A748;
extern f32 D_801D0700;
extern f32 D_801D0704;
extern f32 D_801D0710;
extern f32 D_801D0720;
extern f32 D_801D072C;
extern f32 D_801D0730;
extern f32 D_801D083C;
extern const double D_80239180;
extern const double D_80239188;
extern CombatDrawCommand *gTitleCardDisplayListCursor;

#define TITLE_COMMAND(a, b) { \
    CombatDrawCommand *command = gTitleCardDisplayListCursor++; \
    command->first = (a); \
    command->second = (b); \
}

extern Mtx29 *D_801969B0;
extern s32 D_8022A9F0[][2];
extern s32 D_8022AAE0[][2];
extern u8 *D_801D0770;
extern u8 *volatile D_801D07A0;
extern s32 D_80197178;
extern s32 D_8022AB48[][2];
extern u8 D_802394F0[12];

u8 D_802394FC[12];

extern u8 D_800E9C12;
extern s8 D_801CFC70;
extern float D_8022A778;
extern float D_8022A78C;
extern float D_8022A790;
extern float D_8022A794;
extern float D_8022A798;
extern float D_8022A79C;
extern float D_8022A7A0;
extern volatile u8 D_801D0828;
extern volatile u8 D_801D0829;
extern volatile u8 D_801D082A;
extern volatile u8 D_801D082B;
extern volatile u8 D_801D082C;
extern PhaseTable D_80239190;
extern Steps29A D_80239198;

void *resource_alloc(u32 bytes);
void *resource_free(void *pointer);
void bzero(void *p, int n);
s32 func_002A13EC(s32 a, s32 b, s32 c, s32 d);
void *func_0002CD70(void *p, s32 c, u32 n);
void guRotate(void *m, f32 a, f32 x, f32 y, f32 z);
void guScale(void *m, f32 x, f32 y, f32 z);
void guTranslate(void *m, f32 x, f32 y, f32 z);
u32 func_00201E9C(s32 format, u32 width);
u16 func_00201FB8(u16 c);

/* Each RGBA pixel here is word aligned and passed in one register. */
typedef struct { u8 r, g, b, a; } Rgba201 __attribute__((aligned(4)));
u32 func_00201F00(Rgba201 in);
void func_00207A70(void);
void func_00205760(s32 a);
void func_0029D468(u16 *p, s16 a, s16 b, s32 c);
void func_00205778(s32 a);
void func_0025FC94(s32 code, u8 *first, u8 *second, u8 *third);
s32 func_002A08C0(s32 i, s32 a, s32 b, s32 c, f32 x, f32 y, f32 z, s32 d, s32 e);

static void func_0029B5A4(void);

void func_0029A4C0(s32 *in)
{
    f32 v[7];
    s32 i;
    for (i = 0; i < 7; i++) {
        v[i] = *in++ / 1000.0f;
    }
    D_8022A740 = v[0];
    D_8022A744 = v[1];
    D_8022A748 = v[2];
    D_8022A734 = v[3];
    D_8022A738 = v[4];
    D_8022A73C = v[5];
    D_8022A720 = v[6];
    if (D_8018FC19 == 2) {
        D_801D0710 = v[6];
        D_801D0720 = v[3];
        D_801D072C = v[4];
        D_801D0704 = v[5];
        D_801D0730 = v[0];
        D_801D083C = v[1];
        D_801D0700 = v[2];
    }
}

void func_0029A59C(s32 slot, s32 mode, s32 height, s32 duration)
{
    HeightChange *change;
    if ((change = (HeightChange *)g_cutscene_scene_manager->drifts[slot]) == 0)
        g_cutscene_scene_manager->drifts[slot] = resource_alloc(sizeof(*change));
    change = (HeightChange *)g_cutscene_scene_manager->drifts[slot];
    change->mode = mode;
    change->progress = 0;
    change->duration = duration;
    change->height = height;
    if (change->mode == -1) {
        u8 *actor = (u8 *)g_cutscene_scene_manager->actors[slot];
        float delta = change->height - ((struct BodyActor *)actor)->y;
        if (D_80239180 <= delta || delta <= D_80239188) {
            change->height = delta / duration;
        } else {
            resource_free(change);
            g_cutscene_scene_manager->drifts[slot] = 0;
        }
    }
}

void func_0029A6B4(void)
{
    s32 i;
    HeightChange *change;
    u8 *u;
    for (i = 0; i < 0x1C; i++) {
        change = (HeightChange *)g_cutscene_scene_manager->drifts[i];
        if (change == 0) {
            continue;
        }
        if (++change->progress == change->duration) {
            resource_free(change);
            g_cutscene_scene_manager->drifts[i] = 0;
        } else {
            u = (u8 *)g_cutscene_scene_manager->actors[i];
            if (change->mode == -1 || change->mode - 1 == change->progress % change->mode) {
                ((struct BodyActor *)u)->y += change->height;
                if (!(u[0x145] & 4)) {
                    *(f32 *)((struct BodyActor *)u)->pad128 += change->height;
                }
            }
        }
    }
}

s32 func_0029A7C4(u8 i, s32 kind, s32 sub, s32 mode, s32 x, s32 y, s32 layer, s32 time, s32 flags)
{
    struct LoaderSpriteEntry *e;

    if (g_cutscene_scene_manager->edge_records[i] != 0) {
        resource_free(g_cutscene_scene_manager->edge_records[i]);
    }
    e = resource_alloc(sizeof(*e));
    g_cutscene_scene_manager->edge_records[i] = e;
    e->layer = layer;
    e->slot = i;
    if (kind != -1) {
        e->sourceArt = kind;
    }
    if (sub != -1) {
        e->field44 = sub;
    }
    e->sequence = func_002A13EC(e->sourceArt, e->field44, mode, 0);
    e->record = -1;
    e->delay = 0;
    e->frame = 0;
    if (x != -1 || y != -1) {
        e->x = x;
        e->y = -y;
    }
    e->callback = func_0029F5E8;
    e->field4B = mode;
    e->field46 = 0;
    e->field40 = 180;
    e->field48 = time;
    e->selector = flags;
    func_0002CD70(e, 0xFF, 0x10);
    bzero(e->deltas, sizeof(e->deltas));
    func_0029E7E0((u8 *)e);
    return 0;
}

void func_0029A930(s16 layer, u8 front)
{
    s32 i;
    {
        CombatDrawCommand *g = gTitleCardDisplayListCursor++;
        g->first = 0xDE000000;
        g->second = (u32)D_8022A9F0;
    }
    for (i = 0; i < 30; i++) {
        struct LoaderSpriteEntry *e = g_cutscene_scene_manager->edge_records[i];
        if (e == 0 || e->layer != layer) {
            continue;
        }
        if ((u16)e->field44 == 800 || (u16)e->field44 == 801) {
            if (front == 0) {
                continue;
            }
        } else if (front != 0) {
            continue;
        }
        gTitleCardDisplayListCursor->first = 0xDE000000;
        gTitleCardDisplayListCursor->second = (u32)D_8022AAE0;
        gTitleCardDisplayListCursor++;
        gTitleCardDisplayListCursor->first = 0xFB000000;
        gTitleCardDisplayListCursor->second = 1;
        gTitleCardDisplayListCursor++;
        gTitleCardDisplayListCursor->first = 0xD7000002;
        gTitleCardDisplayListCursor->second = 0x80008000;
        gTitleCardDisplayListCursor++;
        guTranslate(D_801969B0, e->x, e->y, 0.0f);
        gTitleCardDisplayListCursor->first = 0xDA380000;
        gTitleCardDisplayListCursor->second = (u32)D_801969B0;
        gTitleCardDisplayListCursor++;
        D_801969B0++;
        if (e->field40 != 180) {
            guRotate(D_801969B0, e->field40 + 180, 0.0f, 0.0f, 1.0f);
            {
                CombatDrawCommand *g = gTitleCardDisplayListCursor++;
                g->first = 0xDA380001;
                g->second = (u32)D_801969B0++;
            }
        }
        if (e->field48 != 100) {
            f32 s = e->field48 / 100.0f;
            guScale(D_801969B0, s, s, s);
            {
                CombatDrawCommand *g = gTitleCardDisplayListCursor++;
                g->first = 0xDA380001;
                g->second = (u32)D_801969B0++;
            }
        }
        ((int (*)(struct LoaderSpriteEntry *, u8, u8))e->callback)(e, 0xFF, (u8)layer);
        {
            CombatDrawCommand *g = gTitleCardDisplayListCursor++;
            g->first = 0xE7000000;
            g->second = 0;
        }
        {
            CombatDrawCommand *g = gTitleCardDisplayListCursor++;
            g->first = 0xD8380002;
            g->second = 0x40;
        }
    }
    {
        CombatDrawCommand *g = gTitleCardDisplayListCursor++;
        g->first = 0xDE000000;
        g->second = (u32)D_8022A9F0;
    }
}

void func_0029AC44(s32 i)
{
    s32 k;
    s32 end;
    if (i == -1) {
        i = 0;
        end = 30;
    } else {
        end = i + 1;
    }
    for (k = i; k < end; k++) {
        if (g_cutscene_scene_manager->edge_records[k] != 0) {
            resource_free(g_cutscene_scene_manager->edge_records[k]);
            g_cutscene_scene_manager->edge_records[k] = 0;
        }
    }
}

static inline void SepiaImg29(void *pixels, s32 format, s32 height, s32 width)
{
    s32 count;
    s32 i;
    count = func_00201E9C(format, width);
    count *= height;
    if (format == 2) {
        u16 *pixel = pixels;
        for (i = 0; i < count; i++, pixel++) {
            *pixel = func_00201FB8(*pixel);
        }
    } else if (format == 3) {
        union { u32 word; Rgba201 color; } *pixel = pixels;
        for (i = 0; i < count; i++, pixel++) {
            pixel->word = func_00201F00(pixel->color);
        }
    }
}

void func_0029ACD8(void *pixels, s32 format, s32 height, s32 width)
{
    SepiaImg29(pixels, format, height, width);
}

static inline void SepiaBank29(u8 *bank)
{
    u8 *e = bank + 8;
    s32 k;
    for (k = 0; k < bank[3]; k++) {
        u8 *hdr = e;
        SepiaImg29(hdr + 0x10, 2, ((Size1F *)hdr)->h, ((Size1F *)hdr)->w);
        e = (*(u8 * *)((u8 *)(hdr) + (0xC)));
    }
}

static inline void SepiaOne29(u8 *img)
{
    BattleImageRecord *image = (BattleImageRecord *)img;
    img += 8;
    SepiaImg29(img, image->siz, image->h, image->w);
}

void func_0029AD9C(u8 *bank)
{
    SepiaBank29(bank);
}

void func_0029AE5C(u8 *img)
{
    SepiaOne29(img);
}

void func_0029AF24(void)
{
    s32 k;
    if (D_8018FC19 == 2) {
        if (D_801D0770[0] == 0x36 && D_801D0770[1] == 0x34) {
            SepiaOne29(D_801D0770);
        } else {
            SepiaBank29(D_801D0770);
        }
        if (D_801D07A0 != 0) {
            SepiaBank29(D_801D07A0);
        }
    } else {
        for (k = 0; k < 20; k++) {
            if (((u8 *)g_cutscene_scene_manager->field_1C04[k]) != 0) {
                if (((u8 *)g_cutscene_scene_manager->field_1C04[k])[0] == 0x36 && ((u8 *)g_cutscene_scene_manager->field_1C04[k])[1] == 0x34) {
                    SepiaOne29((u8 *)g_cutscene_scene_manager->field_1C04[k]);
                }
                if (((u8 *)g_cutscene_scene_manager->field_1C04[k])[0] == 0x37 && ((u8 *)g_cutscene_scene_manager->field_1C04[k])[1] == 0x34) {
                    SepiaOne29((u8 *)g_cutscene_scene_manager->field_1C04[k]);
                } else {
                    SepiaBank29((u8 *)g_cutscene_scene_manager->field_1C04[k]);
                }
            }
        }
    }
    func_00207A70();
    func_00205760(1);
    func_0029B5A4();
}

static void func_0029B388(s32 a, s32 b)
{
    Vtx29 *v;
    s32 i;
    s32 j;
    Quad29 p;
    Quad29 first;
    Quad29 c;
    v = resource_alloc(0x3A0);
    ((Grid29 *)g_cutscene_scene_manager->grid)->data = v;
    c.x[0] = -a;
    c.x[1] = -a;
    c.x[2] = a;
    c.x[3] = a;
    c.y[0] = b;
    c.y[1] = -b;
    c.y[2] = -b;
    c.y[3] = b;
    for (i = 0; i < 4; i++) {
        p.x[1] = 0x140;
        p.y[1] = 0xD8;
        switch (i) {
            case 0:
                p.x[1] = -0x140;
                break;
            case 1:
                p.x[1] = -0x140;
                p.y[1] = -0xD8;
                break;
            case 2:
                p.y[1] = -0xD8;
                break;
        }
        p.x[1] /= 2;
        p.y[1] /= 2;
        for (j = 0; j < 1; j++) {
            p.x[0] = c.x[i] + 10;
            p.y[0] = c.y[i] + 10;
            p.x[0] /= 2;
            p.y[0] /= 2;
            func_0029D468((v++)->h, p.x[0], p.y[0], 10);
            func_0029D468((v++)->h, p.x[1], p.y[1], 200);
            if (j == 0 && i == 0) {
                first.x[0] = p.x[0];
                first.x[1] = p.x[1];
                first.y[0] = p.y[0];
                first.y[1] = p.y[1];
            }
        }
    }
    func_0029D468((v++)->h, first.x[0], first.y[0], 10);
    func_0029D468((v++)->h, first.x[1], first.y[1], 200);
}

static void func_0029B5A4(void)
{
    Grid29 *g;
    if (g_cutscene_scene_manager->grid != 0) {
        resource_free(((Grid29 *)g_cutscene_scene_manager->grid)->data);
        resource_free(g_cutscene_scene_manager->grid);
    }
    g = resource_alloc(8);
    g_cutscene_scene_manager->grid = g;
    g->h4 = -1;
    func_0029B388(0xA0, 0x78);
}

void func_0029B60C(void)
{
    if (g_cutscene_scene_manager->grid != 0) {
        resource_free(((Grid29 *)g_cutscene_scene_manager->grid)->data);
        resource_free(g_cutscene_scene_manager->grid);
        g_cutscene_scene_manager->grid = 0;
        func_00205778(1);
    }
}

void func_0029B660(void)
{
    Grid29 *g = (Grid29 *)g_cutscene_scene_manager->grid;
    s32 v;
    s32 i;
    if (g == 0) {
        return;
    }
    memcpy_aligned((void *)D_80197178, g->data, 0x3A0);
    v = D_80197178;
    {
        CombatDrawCommand *_g = gTitleCardDisplayListCursor++;
        _g->first = 0xDE000000;
        _g->second = (u32)D_8022AB48;
    }
    for (i = 0; i < 4; i++) {
        {
            CombatDrawCommand *_g = gTitleCardDisplayListCursor++;
            _g->first = 0x01004008;
            _g->second = v;
        }
        v += 0x20;
        {
            CombatDrawCommand *_g = gTitleCardDisplayListCursor++;
            _g->first = 0x06000206;
            _g->second = 0x604;
        }
    }
    v = D_80197178;
    {
        CombatDrawCommand *_g = gTitleCardDisplayListCursor++;
        _g->first = 0x01008010;
        _g->second = v;
    }
    {
        CombatDrawCommand *_g = gTitleCardDisplayListCursor++;
        _g->first = 0x06000408;
        _g->second = 0x80C;
    }
    {
        CombatDrawCommand *_g = gTitleCardDisplayListCursor++;
        _g->first = 0xE7000000;
        _g->second = 0;
    }
    D_80197178 += 0x3A0;
}

void func_0029B78C(s32 *a)
{
    s16 i = (s16)a[0];
    u8 *p;
    if (g_cutscene_scene_manager->field_1944[i] != 0) {
        resource_free(g_cutscene_scene_manager->field_1944[i]);
    }
    p = resource_alloc(7);
    g_cutscene_scene_manager->field_1944[i] = p;
    p[0] = a[7];
    p[1] = a[1];
    p[2] = a[2];
    p[3] = a[3];
    p[4] = a[4];
    p[5] = a[5];
    p[6] = a[6];
}

void func_0029B82C(void)
{
    s32 i;
    for (i = 0; i < 0x1C; i++) {
        if (g_cutscene_scene_manager->field_1944[i] != 0) {
            resource_free(g_cutscene_scene_manager->field_1944[i]);
        }
    }
}

void func_0029B87C(u8 *u)
{
    Tint29 *p = (Tint29 *)g_cutscene_scene_manager->field_1944[u[0xE7]];
    if (p != 0) {
        Tint29 *t = p;
        TITLE_COMMAND(0xE7000000, 0x00000000);
        TITLE_COMMAND(0xE7000000, 0x00000000);
        TITLE_COMMAND(0xE3000A01, 0x00100000);
        TITLE_COMMAND(0xE7000000, 0x00000000);
        if (t->kind == 1) {
            TITLE_COMMAND(0xE200001C, 0x00104240);
            {
                CombatDrawCommand *_g = gTitleCardDisplayListCursor++;
                ((u32 *)_g)[0] = 0xFC629603;
                ((u32 *)_g)[1] = 0x2F2D7BFD;
            }
        } else {
            TITLE_COMMAND(0xE200001C, 0x00104240);
            {
                CombatDrawCommand *_g = gTitleCardDisplayListCursor++;
                ((u32 *)_g)[0] = 0xFC2296C3;
                ((u32 *)_g)[1] = 0xF22FFA3D;
            }
        }
        TITLE_COMMAND(0xFB000000, ((t->r << 24) | (t->g << 16) | (t->b << 8) | 1));
        u[0x142] = t->c[0];
        u[0x143] = t->c[1];
        u[0x144] = t->c[2];
    }
}

void func_0029B9E0(s32 i)
{
    if (g_cutscene_scene_manager->field_1944[i] != 0) {
        resource_free(g_cutscene_scene_manager->field_1944[i]);
        g_cutscene_scene_manager->field_1944[i] = 0;
    }
}

int func_0029BA30(int color)
{
    return ((color & 0xF800) << 0x10) | ((color & 0x7C0) << 0xD) | ((color & 0x3E) << 0xA) | 0xFF;
}

int func_0029BA58(unsigned int color)
{
    return ((color >> 0x10) & 0xF800) | ((color >> 0xD) & 0x7C0) | ((unsigned int) (color & 0xF800) >> 0xA) | 1;
}

void func_0029BA80(s32 i, s32 r, s32 g, s32 b, s32 a0, s32 a1, s32 a2, s32 dur, s32 time)
{
    s16 j;
    s16 end;
    ColorChange *rec;
    j = 0;
    end = 0x1C;
    if (i != -1) {
        j = i;
        end = i + 1;
    }
    for (; j < end; j++) {
        if (g_cutscene_scene_manager->field_0248[j] != 0) {
            resource_free(g_cutscene_scene_manager->field_0248[j]);
        }
        if (i != -1 || g_cutscene_scene_manager->actors[j] != 0) {
            rec = resource_alloc(sizeof(*rec));
            g_cutscene_scene_manager->field_0248[j] = rec;
            rec->from[0] = r;
            rec->from[1] = g;
            rec->from[2] = b;
            rec->to[0] = a0;
            rec->to[1] = a1;
            rec->to[2] = a2;
            rec->duration = dur;
            rec->elapsed = 0;
            rec->draw = time;
        }
    }
}

void func_0029BBD8(u8 *actor)
{
    s16 color[3];
    s16 component, output;
    ColorChange *found, *change;
    s32 slot = *(s32 *)(actor + 0xE4);
    CombatDrawCommand *command = g_display_list_cursor;
    CutsceneSceneManager *scene = g_cutscene_scene_manager;
    command->first = 0xE7000000;
    command->second = 0;
    found = (ColorChange *)scene->field_0248[slot];
    g_display_list_cursor = command + 1;
    if (found) {
        change = found;
        if (change->elapsed >= change->duration) {
            change->elapsed = change->duration;
            for (component = 0; component < 3; component++)
                color[component] = change->to[component];
        } else {
            change->elapsed++;
            for (component = 0; component < 3; component++) {
                color[component] = change->to[component] - change->from[component];
                color[component] = change->from[component] + (s32)((float)change->elapsed /
                                   change->duration * color[component]);
            }
        }
        if (change->draw) {
            COMBAT_DRAW_PAIR(0xFC62FEC3, 0x200D723D);
            COMBAT_DRAW_PAIR(0xFB000000, ((u32)(u8)color[0] << 24) | ((u8)color[1] << 16)
                          | ((u8)color[2] << 8) | 1);
        }
        for (output = 0; output < 3; output++)
            (actor + output)[0x142] = color[output];
    }
}

s32 func_0029BDC4(s32 i)
{
    ColorChange *change = g_cutscene_scene_manager->field_0248[i];
    s32 r = 0;
    if (change != 0) {
        r = change->elapsed != change->duration;
    }
    return r;
}

void func_0029BDF8(s32 slot)
{
    s16 start, end, index, component;
    if (slot == -1) {
        start = 0;
        end = 30;
    } else {
        start = slot;
        end = slot + 1;
    }
    for (index = start; index < end; index++) {
        u8 *actor = (u8 *)g_cutscene_scene_manager->actors[index];
        resource_free(g_cutscene_scene_manager->field_0248[index]);
        g_cutscene_scene_manager->field_0248[index] = 0;
        if (actor) {
            for (component = 0; component < 3; component++)
                *(actor + component + 0x142) = 0xFF;
        }
    }
}

void func_0029BEF4(s32 command, void *indices)
{
    u8 units[4];
    u32 slot;
    u8 saved_flag;
    s32 index;
    u8 *view = 0;
    func_0002CD70(D_802394F0, -1, 12);
    func_0002CD70(D_802394FC, -1, 12);
    func_0002CD70(units, -1, 4);
    if (D_8018FC19 == 0)
        view = ((u8 **)&g_cutscene_scene_manager->field_1C54)[(u8)g_cutscene_scene_manager->layer_1CB0];
    for (slot = 0; slot < 28; slot++) {
        struct BodyActor *actor = g_cutscene_scene_manager->actors[slot];
        if (!actor) {
            continue;
        }
        for (index = 0; index < 4; index++) {
            BattleRosterRecord *unit;
            if (slot != ((s32 *)indices)[index]) {
                continue;
            }
            if (actor->unitIndex == 0xFF) {
                units[index] = slot;
                actor->unitIndex = slot;
            } else {
                units[index] = actor->unitIndex;
            }
            unit = &g_battle_scene_context->roster[actor->unitIndex];
            unit->primary_class_id.word = 0x101;
            *(s32 *)&unit->world_x = actor->x;
            *(s32 *)unit->world_y_bytes = actor->y;
            {
                float z = actor->z;
                u8 mode = D_8018FC19;
                *(s32 *)&unit->world_z = z;
                if (mode == 0) {
                    *(s32 *)&unit->world_x += *(float *)(view + 0x40);
                    *(s32 *)&unit->world_z += *(float *)(view + 0x44);
                }
            }
            unit->element = func_0025FD00((s16)command);
            break;
        }
    }
    if (D_8018FC19 == 0) {
        D_801D0710 = D_8022A778;
        D_801D0720 = D_8022A78C;
        D_801D072C = D_8022A790;
        D_801D0704 = D_8022A794;
        D_801D0730 = D_8022A798;
        D_801D083C = D_8022A79C;
        D_801D0700 = D_8022A7A0;
    }
    {
        u8 *flag;
        D_802394F0[0] = units[0];
        D_802394F0[1] = units[1];
        D_802394FC[0] = units[2];
        D_802394FC[1] = units[3];
        flag = &D_800E9C12;
        saved_flag = *flag;
        *flag = 1;
        func_0025FC94((s16)command, D_802394F0, D_802394FC, 0);
        D_801CFC70 = 1;
        *flag = saved_flag;
    }
}

int func_0029C19C(void)
{
    int value;

    value = (s8)D_801CFC70;
    if (!(value >= 0)) {
        return 1;
    }
    return value;
}

static __inline__ void store_color(s32 *start, s32 *end, s32 duration, s32 slot)
{
    s32 channel;
    ColorRecord *record = (ColorRecord *)g_cutscene_scene_manager->field_1BB4[slot];
    if (record) resource_free(record);
    g_cutscene_scene_manager->field_1BB4[slot] = resource_alloc(0x50);
    for (channel = 0; channel < 3; channel++) {
        ((ColorRecord *)g_cutscene_scene_manager->field_1BB4[slot])->from[channel] = start[channel];
        ((ColorRecord *)g_cutscene_scene_manager->field_1BB4[slot])->current[channel] = start[channel];
        ((ColorRecord *)g_cutscene_scene_manager->field_1BB4[slot])->to[channel] = end[channel];
    }
    ((ColorRecord *)g_cutscene_scene_manager->field_1BB4[slot])->duration = duration;
    ((ColorRecord *)g_cutscene_scene_manager->field_1BB4[slot])->elapsed = 0;
}

void func_0029C1B8(s32 *start, s32 *to, s32 duration, s32 slot)
{
    u32 index;
    s32 blue;
    if (slot == -1) {
        for (index = 0; index < 20; index++)
            store_color(start, to, duration, index);
    } else {
        store_color(start, to, duration, slot);
    }
    D_801D082C = 0x5F;
    D_801D0828 = ((volatile s32 *)start)[0];
    D_801D0829 = ((volatile s32 *)start)[1];
    blue = ((volatile s32 *)start)[2];
    D_801D082B = 0xFF;
    D_801D082A = blue;
}

void func_0029C404(void)
{
    u32 i;
    s32 k;
    Fade29 *f;
    void *p;
    for (i = 0; i < 20; i++) {
        p = g_cutscene_scene_manager->field_1BB4[i];
        if (p == 0) {
            continue;
        }
        f = p;
        if (f->t == f->total) {
            for (k = 0; k < 3; k++) {
                f->cur[k] = f->to[k];
            }
        } else if (f->t < f->total) {
            f->t++;
            for (k = 0; k < 3; k++) {
                f->cur[k] = f->from[k] - (f->from[k] - f->to[k]) * f->t / f->total;
            }
        }
    }
    p = g_cutscene_scene_manager->field_1BB4[0];
    if (p != 0) {
        f = p;
        D_801D0828 = f->cur[0];
        D_801D0829 = f->cur[1];
        D_801D082A = f->cur[2];
    }
}

void func_0029C530(void)
{
    u32 i;
    for (i = 0; i < 20; i++) {
        if (g_cutscene_scene_manager->field_1BB4[i] != 0) {
            resource_free(g_cutscene_scene_manager->field_1BB4[i]);
            g_cutscene_scene_manager->field_1BB4[i] = 0;
        }
    }
    D_801D082C = 0;
}

void func_0029C5A0(s32 i, s32 v)
{
    s32 end;
    u8 *u;
    if (i == -1) {
        i = 0;
        end = 28;
    } else {
        end = i + 1;
    }
    for (; i < end; i++) {
        u = (u8 *)g_cutscene_scene_manager->actors[i];
        if (u != 0) {
            if (v != -1) {
                ((struct BodyActor *)u)->y = v;
            }
            *(s32 *)((struct BodyActor *)u)->pad128 = 0;
            u[0x145] = (u[0x145] & ~1) | 4;
        }
    }
}

void func_0029C624(s32 slot, s32 first, s32 last, s32 direction, s32 duration)
{
    PhaseChange *change;
    s32 step;
    PhaseTable phases;
    s32 distance;
    s32 rounded_frames;
    u16 initial;

    phases = D_80239190;
    step = -direction;
    if (g_cutscene_scene_manager->field_0168[slot] == 0) {
        g_cutscene_scene_manager->field_0168[slot] = resource_alloc(sizeof(*change));
    }
    change = g_cutscene_scene_manager->field_0168[slot];
    if (step == 1) {
        distance = phases.phase[last] - phases.phase[first];
    } else {
        distance = phases.phase[first] - phases.phase[last];
    }
    if (distance < 0) {
        distance += 12;
    }
    rounded_frames = duration - duration % 3;
    change->distance = distance;
    change->direction = step;
    initial = phases.phase[first];
    change->elapsed = 0;
    change->start = initial;
    change->rate = rounded_frames / distance;
}

void func_0029C790(void)
{
    Steps29A tab = D_80239198;
    u32 i;
    s16 *o;
    s16 v;
    for (i = 0; i < 28; i++) {
        o = (s16 *)g_cutscene_scene_manager->field_0168[i];
        if (o == 0) {
            continue;
        }
        if (o[3] == 0) {
            o[1]--;
            o[3] = o[2];
            o[0] = v = o[0] + o[4];
            if (v < 0) {
                o[0] = v + 12;
            } else if (v >= 12) {
                o[0] = v - 12;
            }
            func_002A08C0(i, -1, -1, tab.v[o[0]], -1.0f, -1.0f, -1.0f, -1, 1);
            if (o[1] == 0) {
                resource_free(o);
                o = 0;
                g_cutscene_scene_manager->field_0168[i] = 0;
            }
        }
        if (o != 0) {
            o[3]--;
        }
    }
}

s32 func_0029C92C(s32 index)
{
    return g_cutscene_scene_manager->field_0168[index] != 0;
}
