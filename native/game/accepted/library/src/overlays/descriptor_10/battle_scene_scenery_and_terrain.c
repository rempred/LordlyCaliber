/*
 * Build and draw the battle backdrop, scene objects and animated units.
 * Load terrain triangles for func_001FF7EC to sample ground height
 * and prepare the formation display from both battle squads.
 */
#include "common/types.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/battle_image_parts.h"
#include "game/battle_image_strip.h"
#include "game/battle_panel_draw.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_types.h"
#include "game/battle_scene.h"
#include "game/battle_scene_color_internal.h"
#include "game/battle_scene_steps.h"
#include "game/battle_scene_units.h"
#include "game/boot_archive_record.h"
#include "game/boot_memory_copy.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/combat_pose_record.h"
#include "game/combat_selector.h"
#include "game/combat_state.h"
#include "game/descriptor_10_resource_header.h"
#include "game/formation_panel.h"
#include "game/image_1f_view.h"
#include "game/resource_arena.h"

typedef struct { u8 *img; } ImgRef1F8;

typedef struct { u16 magic; } ImgHdr1F8;

typedef struct ImagePart {
    u16 x, y, width, height;
    u8 field08[4];
    struct ImagePart *next;
} ImagePart;

typedef struct ImageRecord {
    Descriptor10ResourceHeader header;
    u32 field08;
    struct ImageRecord *next;
} ImageRecord;

typedef struct SprPart1F8 {
    s16 x;
    s16 y;
    u16 w;
    u16 h;
    u8 unk8[4];
    struct SprPart1F8 *next;
} SprPart1F8;

typedef struct { s16 x, y, z; } Point;

typedef struct { u16 corner[3]; } Triangle;

typedef struct { double x, y, z, offset; } Plane;

typedef struct { u32 unused[2], pointCount, triangleCount; s32 coordinates[0]; } Mesh;

typedef struct {
    u8 *sprite;
    u8 pad04[8];
    float firstZ;
    u8 pad10[0x20];
    u8 *secondSprite;
    u8 pad34[8];
    float secondZ;
    u8 pad40[0x20];
    BattleSceneUnit *units;
    u32 unitCount;
    BattleRosterRecord *objects;
    u8 *effects;
    u32 objectCount, triangleCount;
    Point *points;
    Triangle *triangles;
    Plane *planes;
    u8 pad84[0x1C];
} Scene;

typedef float f32;

typedef struct SignedImagePart {
    s16 x;
    u16 y, width, height;
    u8 field08[4];
    struct SignedImagePart *next;
} SignedImagePart;

typedef struct DrawImage {
    u16 tag;
    union {
        u16 value;
        struct { u8 kind, format; } bytes;
    } type;
    u16 width, height;
} DrawImage;

typedef union DrawMatrix {
    u32 words[16];
    double alignment;
} DrawMatrix;

typedef struct Light1F8 {
    f32 pos[3];
    f32 dir[3];
    f32 scale[3];
    u8 rgba[4];
    s32 on;
    u8 unk2C[4];
} Light1F8;

typedef struct {
    s16 origin_x;
    s16 origin_y;
    u8 unk_04[4];
    s16 lower_x;
    s16 lower_y;
    u16 upper_x;
    u16 upper_y;
    u16 flags;
    u8 unk_12[2];
    Func001F1218State state;
} PrimaryRecord;

typedef union {
    Func001F1218State update;
    Func001F0E64Record selector;
} SecondaryState;

typedef struct {
    int (*draw)(u8 *);
    u8 pad_04[0x10];
    u8 draw_mode;
    u8 pad_15[7];
    s16 position[3];
    u8 pad_22[0x12];
    s16 fade_level;
    u8 pad_36[0xA];
    BattleRosterRecord *owner;
    SecondaryState state;
} SecondaryCore;

typedef struct {
    SecondaryCore core;
    u32 flags;
} SecondaryRecord;

typedef struct {
    SecondaryRecord *record;
    u8 pad_04[0x20];
    s16 min_x, min_z, max_z, max_x, max_y, min_y;
    u8 pad_30[6];
    s16 first_frame;
    u16 frame_limit;
    u16 frame_step;
    u8 unk_3C[0xC];
    s32 extent;
} SecondaryEntry;

typedef struct {
    u8 unk_00[2];
    u8 id;
    u8 unk_03[4];
    s8 value;
} WorkingRecord;

extern s32 D_801CEAB4;
extern s32 D_801D079C;
extern s32 D_801D07CC;
extern unsigned char D_8018F481;
extern unsigned char D_801CEAB8[][4];
/* Interior symbols for the point and triangle pointers in D_801D0770. */
extern Point *D_801D07E8;
extern Triangle *D_801D07EC;
extern Scene D_801D0770;
extern u8 *D_80197774;
extern int D_801CEAB0;

static const ResourceArchiveTemplate D_801D0178 = { { 0, 0, 0, 0 } };
static const double D_801D0188;

extern short D_80220E70;
extern short D_80220E72;
extern short D_80220E74;
extern DrawMatrix *D_801969B0;
extern CombatDrawVertex *D_80197178;
extern CombatDrawCommand D_801CEB10[];
extern CombatDrawCommand D_801CEB20[];
extern u8 D_801D0828[];
extern u8 D_80220E71;
extern u8 D_80220E73;
extern u8 D_80220E75;
extern CombatDrawCommand D_801CEBA0[];
extern CombatDrawCommand D_801CEB30[];
extern CombatDrawCommand D_801CEC18[];
extern Plane *D_801D07F0;
extern s32 D_801D07E4;
extern s16 D_801D07F4;
extern s16 D_801D07F6;
extern s16 D_801D07F8;
extern s16 D_801D07FA;
extern s16 D_801D07FC;
extern s16 D_801D07FE;
extern s16 D_801D0800;
extern s16 D_801D0802;
extern s16 D_801D0804;
extern s16 D_801D0806;
extern s16 D_801D0808;
extern s16 D_801D080A;
extern u8 D_801D080C;
extern u8 D_801D080D;
extern Light1F8 D_801D0774[2];
extern u8 D_801976DA;
extern u8 D_801936A7;
extern u8 D_8018F557;
extern u8 D_8018F558;
extern u8 D_8018F559;
extern u8 D_801CEAA9;
extern u8 *D_801D07D0;
extern u32 D_801D07D4;
extern u32 D_801D07D8;
extern u32 D_801D07E0;
extern void *D_800C4BB8;
extern u8 D_800E7A0C;
extern u16 *D_800A8204[3];
extern void *D_801D0748[];
extern void *D_801D074C;
extern void *D_801D0750;
extern void *D_801D0754;
extern const ResourceArchiveTemplate D_801D02B0;
extern u8 D_801CEC80[];
extern s16 D_801D0758;
extern s16 D_801D075A;
extern s16 D_801D075C;
extern s16 D_801D075E;
extern s16 D_801D0760;
extern CombatDrawCommand D_801CEC98[];
char D_801CE890[24] = "%s has changed class.";
u8 D_801CE8A8[20] = "Supportive Attack";
BattleSceneContext *g_battle_scene_context = 0;
BattleCommandStream *g_battle_command_stream = 0;
s32 D_801CE8C4 = 0;
u32 D_801CE8C8 = 0;

extern const double D_801D02C0;

extern int rand(void);
void *resource_alloc(u32 bytes);
void *resource_free(void *data);
extern u32 resource_read_header_size(u32);
extern void *resource_dma_read(void *, u32);
extern u32 func_0000ABE0(const u8 *);
extern u32 boot_lzss_decompress(u8 *, const u8 *);
extern void func_00205988(int, int);
extern void func_002073CC(int, int);
extern s16 battle_scene_decode_unit_row(int, int, s16 *);
extern s16 battle_scene_decode_object_row(int, int, s16 *);
extern void battle_scene_append_primary_node(void *);
extern int func_001F70CC(u8 *);
extern double __builtin_fsqrt(double);
void func_000225d0(void *m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);
void guTranslate(void *matrix, float x, float y, float z);
void guScale(void *matrix, float x, float y, float z);
void func_00023018(void *m, f32 r, f32 p, f32 y);
extern u8 func_00205794(void);
extern void *func_00206888(int, CombatPoseIndexedRecord *, u32, u8 *);
extern float __builtin_sqrtf(float);
void func_00019e10(void);
void *resource_load_decompressed(u32 handle);
void func_00209170(void);
void func_002091F4(void);
void *battle_scene_get_cached_resource(s32);
s32 battle_get_clash_flag_40(void);
void func_00209F74(s32, s32, s32, s32, s32);
void *battle_roster_lookup_actor(unsigned int index);

float func_001FF7EC(s16 a, s16 b);
void func_001FFAD0(void);
void func_00200684(void);
static void func_002013D0(void);

void func_001F8D70(void) {
    D_801CEAB4 = !D_801CEAB4;
}

int func_001F8D88(void)
{
    return D_801CEAB4;
}

void func_001F8D94(void) {
    s32 *p = &D_801D079C;
    *p = !*p;
}

void func_001F8DAC(void) {
    s32 *p = &D_801D07CC;
    *p = !*p;
}

int func_001F8DC4(void)
{
    return D_801D079C;
}

int func_001F8DD0(void)
{
    return D_801D07CC;
}

#define STRIP_PIXEL(v, shift) COMBAT_DRAW_FIELD((s16)((v) * 4) > 0 ? (s16)((v) * 4) : 0, shift, 12)
#define STRIP_DELTA(v) (((s16)((v) << 2) * 1024) >> 7)
#define STRIP_CLIP(v) (STRIP_DELTA(v) < 0 ? STRIP_DELTA(v) : 0)

void func_001F8DDC(Size1F *img, s32 s, s32 t, s32 w, s32 h, s32 x, s32 y) {
    s32 bpr;
    s32 rows;
    s32 i;
    s32 n;
    s32 stride;
    s32 tt;
    if (w == 0) {
        return;
    }
    bpr = func_00201E38(img->unk0[3], w);
    rows = 0x1000 / bpr;
    if (img->unk0[2] == 2) {
        rows = 0x800 / bpr;
    }
    for (i = 0; i < h; i += rows) {
        n = rows;
        if (h - i < rows) {
            n = h - i;
        }
        stride = func_00201E9C(img->unk0[3], img->w);
        tt = t + i;
        func_001FD56C((u8 *)img + 8, 0, 0, img->unk0[2], img->unk0[3], stride, img->h, s, tt,
                                 s + func_00201E9C(img->unk0[3], w) - 1, tt + n - 1, 0, 0, 0, 0, 0,
                                 0, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE4000000 | STRIP_PIXEL(x + w, 12) | STRIP_PIXEL(y + i + n, 0),
                         STRIP_PIXEL(x, 12) | STRIP_PIXEL(y + i, 0));
        COMBAT_DRAW_PAIR(0xE1000000,
                         COMBAT_DRAW_FIELD((s << 5) - ((s16)(x * 4) < 0 ? STRIP_CLIP(x) : 0), 16, 16) |
                         COMBAT_DRAW_FIELD((tt << 5) - ((y + i) * 4 < 0 ? STRIP_CLIP(y + i) : 0), 0, 16));
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

#undef STRIP_PIXEL
#undef STRIP_CLIP
#undef STRIP_DELTA

void func_001F913C(Size1F *s, s32 a, s32 b) {
    func_001F8DDC(s, 0, 0, s->w, s->h, a, b);
}

void func_001F9170(CombatDrawVertex *vertex, int xInput, int yInput, int uInput, int vInput)
{
    short x = xInput;
    short y = yInput;
    short u = uInput;
    short v = vInput;
    bzero(vertex, 16);
    vertex->x = x;
    vertex->y = y;
    vertex->u = (unsigned int)u << 6;
    vertex->v = (unsigned int)v << 6;
    vertex->field_0C[3] = 255;
}

static void func_001F91E8(ImgRef1F8 *ref)
{
    Descriptor10ResourceHeader *image = (Descriptor10ResourceHeader *)ref->img;
    u8 *pixels;
    int rows, half_y;
    CombatDrawVertex *start;
    int stride, remaining, width, left, right, strip_height, row;
    stride = func_00201E38(2, image->width);
    remaining = image->height;
    width = image->width;
    pixels = (u8 *)(image + 1);
    rows = 0x1000 / stride;
    left = -(width / 2);
    right = width / 2;
    half_y = remaining / 2;
    start = D_80197178;
    row = 0;
    while (remaining > 0) {
        write_strip_vertex((Vtx1F8 *)D_80197178++, left, half_y - row, 0, row);
        write_strip_vertex((Vtx1F8 *)D_80197178++, right, half_y - row, width, row);
        if (rows >= remaining) {
            row += remaining;
            write_strip_vertex((Vtx1F8 *)D_80197178++, left, half_y - row, 0, row);
            write_strip_vertex((Vtx1F8 *)D_80197178++, right, half_y - row, width, row);
            break;
        }
        remaining -= rows;
        row += rows;
    }
    remaining = image->height;
    row = 0;
    while (start + 2 < D_80197178) {
        strip_height = rows;
        if (remaining < rows) strip_height = remaining;
        COMBAT_DRAW_PAIR(0xFD100000 | ((func_00201E9C(2, width) - 1) & 0xFFF), (u32)pixels);
        COMBAT_DRAW_PAIR(0xF5100000 | LINE(func_00201E9C(2, width) * 2), 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_00201E9C(2, width)) | YBOUND(row + strip_height - 1));
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5100000 | LINE(func_00201E9C(2, width) * 2), 0);
        COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(func_00201E9C(2, width)) | YBOUND(row + strip_height - 1));
        COMBAT_DRAW_PAIR(0x01004008, (u32)start);
        COMBAT_DRAW_PAIR(0x06000406, 0x602);
        start += 2;
        remaining -= strip_height;
        row += strip_height;
    }
}

#define EMIT(a, b) { CombatDrawCommand *cmd = gfx++; cmd->first = (a); cmd->second = (b); }

void func_001F962C(void *vertices, void *commands, u8 *image, u8 mode, int offset_x, int offset_y)
{
    Vtx1F8 *vtx = *(Vtx1F8 **)vertices;
    CombatDrawCommand *gfx = *(CombatDrawCommand **)commands;
    ImagePart *part = (ImagePart *)(image + 8);
    int i;
    for (i = 0; i < image[3]; part = part->next, i++) {
        ImagePart *current = part;
        u8 *pixels;
        int stride, alpha_stride, rows, top;
        Vtx1F8 *start;
        int remaining;
        int width, left, right, row;
        stride = func_00201E38(2, current->width);
        alpha_stride = func_00201E38(1, current->width);
        start = vtx;
        remaining = current->height;
        pixels = (u8 *)(current + 1);
        rows = 0x1000 / (stride + alpha_stride);
        width = current->width;
        left = current->x + offset_x;
        right = left + width;
        top = current->y + offset_y;
        row = 0;
        while (remaining > 0) {
            write_strip_vertex(vtx++, left, -(top + row), 0, row);
            write_strip_vertex(vtx++, right, -(top + row), width, row);
            if (rows >= remaining) {
                row += remaining;
                write_strip_vertex(vtx++, left, -(top + row), 0, row);
                write_strip_vertex(vtx++, right, -(top + row), width, row);
                break;
            }
            write_strip_vertex(vtx++, left, -(top + row + rows), 0, row + rows);
            write_strip_vertex(vtx++, right, -(top + row + rows), width, row + rows);
            row += rows - 1;
            remaining -= rows - 1;
        }
        remaining = current->height;
        row = 0;
        while (start < vtx) {
            int strip_height = rows;
            if (remaining < rows) strip_height = remaining - 1;
            if (mode == 0) {
                EMIT(0xFD100000 | ((func_00201E9C(2, current->width) - 1) & 0xFFF), (u32)pixels);
                EMIT(0xF5100000 | LINE(func_00201E9C(2, current->width) * 2), 0x07000000);
                EMIT(0xE6000000, 0);
                EMIT(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_00201E9C(2, current->width)) | YBOUND(row + strip_height));
                EMIT(0xE7000000, 0);
                EMIT(0xF5100000 | LINE(func_00201E9C(2, current->width) * 2), 0);
                EMIT(0xF2000000 | YBOUND(row), XBOUND(func_00201E9C(2, current->width)) | YBOUND(row + strip_height));
            } else {
                EMIT(0xFD880000 | ((func_00201E9C(1, current->width) - 1) & 0xFFF), (u32)(pixels + stride * current->height));
                EMIT(0xF5880000 | LINE(func_00201E9C(1, current->width)), 0x07000000);
                EMIT(0xE6000000, 0);
                EMIT(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_00201E9C(1, current->width)) | YBOUND(row + strip_height - 1));
                EMIT(0xE7000000, 0);
                EMIT(0xF5880000 | LINE(func_00201E9C(1, current->width)), 0);
                EMIT(0xF2000000 | YBOUND(row), XBOUND(func_00201E9C(1, current->width)) | YBOUND(row + strip_height - 1));
                EMIT(0xFD100000 | ((func_00201E9C(2, current->width) - 1) & 0xFFF), (u32)pixels);
                EMIT((LINE(func_00201E9C(2, current->width) * 2) | 0xF5100000) | ((rows * alpha_stride / 8) & 0x1FF), 0x07000000);
                EMIT(0xE6000000, 0);
                EMIT(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_00201E9C(2, current->width)) | YBOUND(row + strip_height - 1));
                EMIT(0xE7000000, 0);
                EMIT((LINE(func_00201E9C(2, current->width) * 2) | 0xF5100000) | ((rows * alpha_stride / 8) & 0x1FF), 0x01000000);
                EMIT(0xF2000000 | YBOUND(row), 0x01000000 | XBOUND(func_00201E9C(2, current->width)) | YBOUND(row + strip_height - 1));
            }
            EMIT(0x01004008, (u32)start);
            EMIT(0x06000406, 0x602);
            start += 4;
            row += strip_height - 1;
            remaining -= strip_height - 1;
        }
    }
    *(Vtx1F8 **)vertices = vtx;
    *(CombatDrawCommand **)commands = gfx;
}

static void func_001F9E00(void *vertices, void *commands, u8 *image, u8 mode, int offset_x, int offset_y)
{
    Vtx1F8 *vtx = *(Vtx1F8 **)vertices;
    CombatDrawCommand *gfx = *(CombatDrawCommand **)commands;
    ImagePart *part = (ImagePart *)(image + 8);
    int i;
    for (i = 0; i < image[3]; part = part->next, i++) {
        ImagePart *current = part;
        u8 *pixels;
        int rows;
        Vtx1F8 *start;
        int remaining, width, left, right, top, row, strip_height;
        rows = 0x1000 / (int)func_00201E38(3, current->width);
        start = vtx;
        remaining = current->height;
        pixels = (u8 *)(current + 1);
        width = current->width;
        left = current->x + offset_x;
        right = left + width;
        top = current->y + offset_y;
        row = 0;
        while (remaining > 0) {
            write_strip_vertex(vtx++, left, -(top + row), 0, row);
            write_strip_vertex(vtx++, right, -(top + row), width, row);
            if (rows >= remaining) {
                row += remaining;
                write_strip_vertex(vtx++, left, -(top + row), 0, row);
                write_strip_vertex(vtx++, right, -(top + row), width, row);
                break;
            }
            remaining -= rows;
            row += rows;
        }
        remaining = current->height;
        row = 0;
        while (start + 2 < vtx) {
            strip_height = rows;
            if (remaining < rows) strip_height = remaining - 1;
            EMIT(0xFD180000 | ((func_00201E9C(3, current->width) - 1) & 0xFFF), (u32)pixels);
            EMIT(0xF5180000 | LINE(func_00201E9C(3, current->width) * 2), 0x07000000);
            EMIT(0xE6000000, 0);
            EMIT(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_00201E9C(3, current->width)) | YBOUND(row + strip_height));
            EMIT(0xE7000000, 0);
            EMIT(0xF5180000 | LINE(func_00201E9C(3, current->width) * 2), 0);
            EMIT(0xF2000000 | YBOUND(row), XBOUND(func_00201E9C(3, current->width)) | YBOUND(row + strip_height));
            EMIT(0x01004008, (u32)start);
            EMIT(0x06000406, 0x602);
            start += 2;
            remaining -= strip_height;
            row += strip_height;
        }
    }
    *(Vtx1F8 **)vertices = vtx;
    *(CombatDrawCommand **)commands = gfx;
}

static __inline__ void set_vertex_halfwords(u16 *vertex, s16 x, s16 y, s16 u, s16 v)
{
    bzero(vertex, 0x10);
    vertex[0] = x;
    vertex[1] = y;
    vertex[4] = u << 6;
    vertex[5] = v << 6;
    ((u8 *)vertex)[15] = 255;
}

static void func_001FA240(void *vertices, void *commands, u8 *img) {
    Vtx1F8 *vtx = *(Vtx1F8 **)vertices;
    CombatDrawCommand *gfx = *(CombatDrawCommand **)commands;
    ImagePart *part = (ImagePart *)(img + 8);
    s32 i;
    u8 *pixels;
    s32 rows;
    Vtx1F8 *start;
    s32 remaining;
    s32 left;
    s32 right;
    s32 width;
    s32 row;
    s32 strip_height;
    for (i = 0; i < img[3]; part = part->next, i++) {
        ImagePart *current = part;
        rows = 0x1000 / (s32)func_00201E38(2, current->width); /* Signed divide in retail. */
        start = vtx;
        remaining = current->height;
        rows--;
        pixels = (u8 *)(current + 1);
        width = current->width;
        left = current->x;
        row = 0;
        right = left + width;
        while (remaining > 0) {
            set_vertex_halfwords((u16 *)vtx++, left, -(current->y + row), 0, row);
            set_vertex_halfwords((u16 *)vtx++, right, -(current->y + row), width, row);
            if (rows >= remaining) {
                row += remaining;
                set_vertex_halfwords((u16 *)vtx++, left, -(current->y + row), 0, row);
                set_vertex_halfwords((u16 *)vtx++, right, -(current->y + row), width, row);
                break;
            }
            set_vertex_halfwords((u16 *)vtx++, left, -(current->y + row + rows + 1), 0, row + rows + 1);
            set_vertex_halfwords((u16 *)vtx++, right, -(current->y + row + rows + 1), width, row + rows + 1);
            remaining -= rows;
            row += rows;
        }
        remaining = current->height;
        row = 0;
        while (start < vtx) {
            strip_height = rows;
            if (remaining < rows) {
                strip_height = remaining - 1;
            }
            EMIT(0xFD100000 | ((func_00201E9C(2, current->width) - 1) & 0xFFF), (u32)pixels);
            EMIT(0xF5100000 | LINE(func_00201E9C(2, current->width) * 2), 0x07000000);
            EMIT(0xE6000000, 0);
            EMIT(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_00201E9C(2, current->width)) | YBOUND(row + strip_height));
            EMIT(0xE7000000, 0);
            EMIT(0xF5100000 | LINE(func_00201E9C(2, current->width) * 2), 0);
            EMIT(0xF2000000 | YBOUND(row), XBOUND(func_00201E9C(2, current->width)) | YBOUND(row + strip_height));
            row += strip_height;
            EMIT(0x01004008, (u32)start);
            EMIT(0x06000406, 0x602);
            remaining -= strip_height;
            start += 4;
        }
    }
    *(Vtx1F8 **)vertices = vtx;
    *(CombatDrawCommand **)commands = gfx;
}

void func_001FA714(u8 *img, s16 x, s16 y, s16 s, void *b, void *m, void *a) {
    Size1F *hdr = (Size1F *)img;
    CombatDrawCommand *gfx;
    Vtx1F8 *vtx;
    s32 bpr;
    u8 *timg;
    s32 rows;
    Vtx1F8 *start;
    void *mtx;
    s32 h;
    s32 w;
    s32 xr;
    s32 x0;
    s32 ny;
    s32 row;
    s32 n;
    gfx = *(CombatDrawCommand **)b;
    vtx = *(Vtx1F8 **)a;
    mtx = *(void **)m;
    bpr = func_00201E38(s, hdr->w);
    h = hdr->h;
    timg = (u8 *)hdr + 8;
    start = vtx;
    w = hdr->w;
    rows = 0x1000 / bpr;
    row = 0;
    x0 = x;
    ny = -y;
    xr = w + x0;
    for (; h > 0; h -= rows, row += rows) {
        write_strip_vertex(vtx++, x0, ny - row, 0, row);
        write_strip_vertex(vtx++, xr, ny - row, w, row);
        if (rows >= h) {
            row += h;
            write_strip_vertex(vtx++, x0, ny - row, 0, row);
            write_strip_vertex(vtx++, xr, ny - row, w, row);
            break;
        }
    }
    h = hdr->h;
    row = 0;
    while (start + 2 < vtx) {
        n = rows;
        if (h < rows) {
            n = h;
        }
        if (s == 3) {
            EMIT(0xFD180000 | ((func_00201E9C(3, w) - 1) & 0xFFF), (u32)timg);
            EMIT(0xF5180000 | LINE(func_00201E9C(3, w) * 2), 0x07000000);
            EMIT(0xE6000000, 0);
            EMIT(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_00201E9C(3, w)) | YBOUND(row + n - 1));
            EMIT(0xE7000000, 0);
            EMIT(0xF5180000 | LINE(func_00201E9C(3, w) * 2), 0);
            EMIT(0xF2000000 | YBOUND(row), XBOUND(func_00201E9C(3, w)) | YBOUND(row + n - 1));
        } else {
            EMIT(0xFD100000 | ((func_00201E9C(2, w) - 1) & 0xFFF), (u32)timg);
            EMIT(0xF5100000 | LINE(func_00201E9C(2, w) * 2), 0x07000000);
            EMIT(0xE6000000, 0);
            EMIT(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_00201E9C(2, w)) | YBOUND(row + n - 1));
            EMIT(0xE7000000, 0);
            EMIT(0xF5100000 | LINE(func_00201E9C(2, w) * 2), 0);
            EMIT(0xF2000000 | YBOUND(row), XBOUND(func_00201E9C(2, w)) | YBOUND(row + n - 1));
        }
        EMIT(0x01004008, (u32)start);
        EMIT(0x06000406, 0x602);
        row += n;
        start += 2;
        h -= n;
    }
    *(CombatDrawCommand **)b = gfx;
    *(void **)m = mtx;
    *(Vtx1F8 **)a = vtx;
}

void func_001FAC5C(void *a, void *b, u8 *img, u8 c, s32 d, s32 e) {
    if (*(u16 *)img == 0x3634) {
        func_001FA714(img, -160, -120, 2, b, &D_801969B0, a);
    } else if (img[2] == 1) {
        func_001FA240(a, b, img);
    } else if (img[2] == 3) {
        func_001F9E00(a, b, img, c, d, e);
    } else {
        func_001F962C(a, b, img, c, d, e);
    }
}

inline void func_001FAD18(ImgRef1F8 *pp) {
    u8 *img = pp->img;
    s32 pad[2];
    if (((ImgHdr1F8 *)img)->magic == 0x4235) {
        u8 *dst = (u8 *)&D_80197178;
        void *gp = &g_display_list_cursor;
        if (img[2] == 1) {
            func_001FA240(dst, gp, img);
        } else if (img[2] == 3) {
            func_001F9E00(dst, gp, img, 0, 0, 0);
        } else {
            func_001F962C(dst, gp, img, 0, 0, 0);
        }
    } else {
        func_001F91E8(pp);
    }
}

int func_001FADA4(unsigned int selection)
{
    /* Retail reserves 0x70 bytes beyond saved registers and outgoing arguments. */
    unsigned char stack_space[0x70];
    unsigned int group;
    unsigned char stage;

    if ((selection != 15) & (selection != 19)) {
        group = (selection - 1) % 22;
        rand();
        rand();
        return D_801CEAB8[group][rand() & 3];
    }
    if (selection == 15) {
        stage = D_8018F481;
        if (stage == 46 || stage == 47)
            return 58;
        if (stage == 48)
            return 58;
        rand();
        rand();
        return (rand() & 1) + 21;
    }
    if (selection == 19) {
        switch (D_8018F481) {
        case 7: return 51;
        case 17: return 59;
        case 20: return 52;
        case 31: return 55;
        case 43: return 53;
        case 48: return 54;
        case 46: return 57;
        }
    }
    return 0;
}

/* Keep the width loads in each format branch for the retail call schedule. */
#define MEASURE_RECORD(out, type, item) { \
    if ((type) == 1) { \
        (out) = (int)func_00201E38(2, (item)->header.width) * (item)->header.height; \
    } else if ((type) == 3) { \
        (out) = (int)func_00201E38(3, (item)->header.width) * (item)->header.height; \
    } else { \
        (out) = (int)(func_00201E38(2, (item)->header.width) + \
                      func_00201E38(1, (item)->header.width)) * (item)->header.height; \
    } \
}

static void *func_001FAF0C(void *input)
{
    Descriptor10ResourceHeader *header = input;
    ImageRecord *record, **link;
    int payload, bytes;
    unsigned int index;
    void *copy;

    if (*(u16 *)header == 0x4235) {
        record = (ImageRecord *)(header + 1);
        MEASURE_RECORD(payload, header->field_02, record);
        bytes = payload + 24;
        copy = resource_alloc(bytes);
        memcpy_aligned(copy, header, bytes);
        link = &((ImageRecord *)((u8 *)copy + 8))->next;
        *link = 0;
        for (index = 1; index < header->flags; index++) {
            record = (ImageRecord *)((u8 *)record + (payload + 16));
            MEASURE_RECORD(payload, header->field_02, record);
            bytes = payload + 16;
            *link = resource_alloc(bytes);
            memcpy_aligned(*link, record, bytes);
            link = &(*link)->next;
            *link = 0;
        }
        resource_free(header);
        return copy;
    }
    {
        Descriptor10ResourceHeader *image = input;
        void *single;
        payload = 8 + (int)func_00201E38(image->flags, image->width) * image->height;
        single = resource_alloc(payload);
        memcpy_aligned(single, input, payload);
        resource_free(input);
        return single;
    }
}

inline void func_001FB14C(u8 *p) {
    if (p != ((void *)0)) {
        if (p[0] == 'B' && p[1] == '5') {
            u8 *bank = p;
            u8 *e = *(u8 **)(p + 0x14);
            u32 i;
            for (i = 1; i < bank[3]; i++) {
                u8 *cur = e;
                e = *(u8 **)(cur + 0xC);
                resource_free(cur);
            }
        }
        resource_free(p);
    }
}

static inline void Spr1F8_PartsBox(s32 *r) {
    u8 *s = (D_801D0770.sprite);
    SprPart1F8 *p;
    s32 i;
    r[0] = 9999;
    r[1] = 9999;
    r[2] = -9999;
    r[3] = -9999;
    p = (SprPart1F8 *)(s + 8);
    for (i = 0; i < s[3]; i++) {
        if (p->x < r[0]) {
            r[0] = p->x;
        }
        if (r[2] < p->x + p->w) {
            r[2] = p->x + p->w;
        }
        if (p->y < r[1]) {
            r[1] = p->y;
        }
        if (r[3] < p->y + p->h) {
            r[3] = p->y + p->h;
        }
        p = p->next;
    }
}

static void func_001FB1E4(s32 *bounds) {
    u8 *sprite = D_801D0770.sprite;
    if (sprite == 0) {
        bounds[0] = 0;
        bounds[1] = 0;
        bounds[2] = 0;
        bounds[3] = 0;
    } else if (D_801D0770.sprite[0] == '6' && D_801D0770.sprite[1] == '4') {
        bounds[0] = -((Descriptor10ResourceHeader *)sprite)->width / 2;
        bounds[2] = ((Descriptor10ResourceHeader *)sprite)->width >> 1;
        bounds[1] = -((Descriptor10ResourceHeader *)sprite)->height / 2;
        bounds[3] = ((Descriptor10ResourceHeader *)sprite)->height >> 1;
    } else {
        Spr1F8_PartsBox(bounds);
    }
}

#define scene D_801D0770

static __inline__ void freeSprite(u8 *sprite) {
    if (sprite) {
        if (sprite[0] == 'B' && sprite[1] == '5') {
            u8 *bank = sprite;
            u8 *part = *(u8 **)(sprite + 0x14);
            u32 i;
            for (i = 1; i < bank[3]; i++) {
                u8 *current = part;
                part = *(u8 **)(current + 0xC);
                resource_free(current);
            }
        }
        resource_free(sprite);
    }
}

void func_001FB32C(void)
{
    int bounds[4];
    /* The archive descriptors and the later plane calculation share this stack area. */
    union {
        struct { ResourceArchiveTemplate in, out; } archive;
        double x[3];
    } work;
    double y[3], z[3];
    s16 unitRow[12], objectRow[18];
    u32 i, entryIndex, size;
    s32 objectIndex, objectSlot, objectRepeat;
    s32 source, slot, repeat, deltaX, deltaY;
    s16 kind;
    u8 *packed, *index;
    SecondaryRecord *child;
    BattleRosterRecord *obj;
    BattleSceneUnit *unit;
    Mesh *mesh;
    s32 *coordinate;

    freeSprite(scene.sprite);
    freeSprite(scene.secondSprite);
    resource_free(scene.points);
    resource_free(scene.triangles);
    resource_free(scene.planes);
    for (entryIndex = 0; entryIndex < scene.objectCount; entryIndex++) {
        func_001F0F90(scene.objects[entryIndex].primary_children[0]);
        ((EffectPosition *)scene.objects[entryIndex].primary_children[0])->kind = 0;
    }
    resource_free(scene.objects);
    for (entryIndex = 0; entryIndex < scene.unitCount; entryIndex++) {
        func_00205988(scene.units[entryIndex].pose.field_00, scene.units[entryIndex].variant);
    }
    resource_free(scene.units);
    bzero(&scene, sizeof(scene));
    scene.sprite = D_80197774;
    if (!scene.sprite) {
        size = resource_read_header_size(4);
        packed = resource_alloc_tree_scan(size);
        resource_dma_read(packed, 4);
        entryIndex = ((u32 *)packed)[D_801CEAB0];
        resource_free(packed);
        size = resource_read_header_size(entryIndex);
        if (size) {
            packed = resource_alloc(size);
            resource_dma_read(packed, entryIndex);
            if (packed[2] == '-' && packed[3] == 'l' && packed[4] == 'h') {
                work.archive.in = D_801D0178;
                work.archive.out = D_801D0178;
                work.archive.in.input.buffer = packed;
                work.archive.in.input.size = size;
                boot_resource_archive_load_many(&work.archive.in.input, &work.archive.out.request, 1);
                scene.sprite = work.archive.out.request.buffer;
                resource_free(packed);
                scene.sprite = func_001FAF0C(scene.sprite);
            } else {
                scene.sprite = resource_alloc(func_0000ABE0(packed));
                boot_lzss_decompress(scene.sprite, packed);
                resource_free(packed);
                scene.sprite = func_001FAF0C(scene.sprite);
            }
        }
    }
    size = resource_read_header_size(0x2938C8);
    packed = resource_alloc_tree_scan(size);
    resource_dma_read(packed, 0x2938C8);
    entryIndex = ((u32 *)packed)[D_801CEAB0];
    resource_free(packed);
    size = resource_read_header_size(entryIndex);
    if (size) {
        packed = resource_alloc(size);
        resource_dma_read(packed, entryIndex);
        if (packed[2] == '-' && packed[3] == 'l' && packed[4] == 'h') {
            work.archive.in = D_801D0178;
            work.archive.out = D_801D0178;
            work.archive.in.input.buffer = packed;
            work.archive.in.input.size = size;
            boot_resource_archive_load_many(&work.archive.in.input, &work.archive.out.request, 1);
            scene.secondSprite = work.archive.out.request.buffer;
            resource_free(packed);
        } else {
            scene.secondSprite = resource_alloc(func_0000ABE0(packed));
            boot_lzss_decompress(scene.secondSprite, packed);
            resource_free(packed);
        }

        scene.secondSprite = func_001FAF0C(scene.secondSprite);
    }
    func_001FB1E4(bounds);
    size = resource_read_header_size(0x3126EC);
    packed = resource_alloc_tree_scan(size);
    resource_dma_read(packed, 0x3126EC);
    entryIndex = ((u32 *)packed)[D_801CEAB0];
    resource_free(packed);
    size = resource_read_header_size(entryIndex);
    if (size) {
        packed = resource_alloc_tree_scan(size);
        resource_dma_read(packed, entryIndex);
        mesh = resource_alloc_tree_scan(func_0000ABE0(packed));
        boot_lzss_decompress((u8 *)mesh, packed);
        resource_free(packed);
        if (mesh->triangleCount) {
            scene.triangleCount = mesh->triangleCount;
            scene.points = resource_alloc(mesh->pointCount * sizeof(Point));
            coordinate = mesh->coordinates;
            for (i = 0; i < mesh->pointCount; i++) {
                scene.points[i].z = *coordinate++ * D_801D0188;
                scene.points[i].y = *coordinate++ * D_801D0188;
                scene.points[i].x = *coordinate++ * D_801D0188;
            }
            scene.triangles = resource_alloc(mesh->triangleCount * sizeof(Triangle));
            index = (u8 *)mesh + (mesh->pointCount * 12 + 16);
            for (i = 0; i < mesh->triangleCount; i++) {
                scene.triangles[i].corner[0] = *index++ - 1;
                scene.triangles[i].corner[1] = *index++ - 1;
                scene.triangles[i].corner[2] = *index++ - 1;
            }
            /* Compute the normalized plane for each indexed triangle. */
            scene.planes = resource_alloc(mesh->triangleCount * sizeof(Plane));
            for (i = 0; i < mesh->triangleCount; i++) {
                double a, b, c, d, length;
                Triangle *t = (Triangle *)(i * sizeof(Triangle) + (u32)D_801D07EC);
                Plane *plane = (Plane *)(i * sizeof(Plane) + (u32)scene.planes);
                Point *pa = &D_801D07E8[t->corner[0]];
                Point *pb = &D_801D07E8[t->corner[1]];
                Point *pc = &D_801D07E8[t->corner[2]];
                work.x[0] = pa->x;
                y[0] = pa->y;
                z[0] = pa->z;
                work.x[1] = pb->x;
                y[1] = pb->y;
                z[1] = pb->z;
                work.x[2] = pc->x;
                y[2] = pc->y;
                z[2] = pc->z;
                a = y[0] * (z[1] - z[2]) + y[1] * (z[2] - z[0]) + y[2] * (z[0] - z[1]);
                b = z[0] * (work.x[1] - work.x[2]) + z[1] * (work.x[2] - work.x[0]) + z[2] * (work.x[0] - work.x[1]);
                c = work.x[0] * (y[1] - y[2]) + work.x[1] * (y[2] - y[0]) + work.x[2] * (y[0] - y[1]);

                length = __builtin_fsqrt(a * a + b * b + c * c);
                a /= length;
                b /= length;
                c /= length;
                d = a * work.x[0] + b * y[0] + c * z[0];
                if (d != 0.0) {
                    d = -d;
                }
                plane->x = a;
                plane->y = b;
                plane->z = c;
                plane->offset = d;
            }
        }
        resource_free(mesh);
    }

    scene.unitCount = 0;
    slot = 0;
    while (battle_scene_decode_unit_row(D_801CEAB0, slot++, unitRow) != -1)
        scene.unitCount += (u16)unitRow[7];
    source = 0;
    slot = 0;
    scene.units = resource_alloc(scene.unitCount * sizeof(*scene.units));
    bzero(scene.units, scene.unitCount * sizeof(*scene.units));
    for (; (kind = battle_scene_decode_unit_row(D_801CEAB0, source, unitRow)) != -1; source++) {
        if (kind == -2) {
            func_002073CC((u16)unitRow[0], (u16)unitRow[1]);
            deltaX = unitRow[10] - unitRow[8];
            deltaY = unitRow[11] - unitRow[9];
            for (repeat = 0; repeat < (u16)unitRow[7]; slot++, repeat++) {
                unit = scene.units;
                unit += slot;
                unit->pose.field_00 = (u16)unitRow[0];
                unit->variant = unitRow[1];
                func_001F0E64(&unit->pose,
                              (u16)unitRow[2] + rand() % ((u16)unitRow[6] - (u16)unitRow[2] + 1));
                unit->bounds[0] = unitRow[8];
                unit->bounds[1] = unitRow[9];
                unit->bounds[2] = unitRow[10];
                unit->bounds[3] = unitRow[11];
                unit->position[0] = unitRow[8] + rand() % deltaX;
                unit->position[1] = unitRow[9] + rand() % deltaY;
                unit->position[2] = unitRow[5];
                unit->flags |= 1;
            }
        } else {
            unit = scene.units;
            unit += slot++;
            unit->pose.field_00 = (u16)unitRow[0];
            unit->variant = unitRow[1];
            unit->position[0] = unitRow[3];
            unit->position[1] = unitRow[4];
            unit->position[2] = unitRow[5];
            func_002073CC(unit->pose.field_00, unit->variant);
            func_001F0E64(&unit->pose, (u16)unitRow[2]);
        }
    }

    scene.objectCount = 0;
    objectSlot = 0;
    while (battle_scene_decode_object_row(D_801CEAB0, objectSlot++, objectRow) != -1)
        scene.objectCount += (u16)objectRow[11];
    scene.effects = resource_alloc(scene.objectCount * 0xC0);
    bzero(scene.effects, scene.objectCount * 0xC0);
    scene.objects = resource_alloc(scene.objectCount * sizeof(*scene.objects));
    bzero(scene.objects, scene.objectCount * sizeof(*scene.objects));
    objectSlot = 0;
    for (objectIndex = 0; (kind = battle_scene_decode_object_row(D_801CEAB0, objectIndex, objectRow)) != -1; objectIndex++) {
        if (kind == -2) {
            for (objectRepeat = 0; objectRepeat < (u16)objectRow[11]; objectRepeat++, objectSlot++) {
                SecondaryEntry *entry;

                obj = scene.objects;
                obj += objectSlot;
                entry = (SecondaryEntry *)obj;
                obj->primary_class_id.word = 0x100;
                obj->body_resource_key = (u16)objectRow[0];
                obj->secondary_class_id.word = (u16)objectRow[1];
                entry->min_x = objectRow[12];
                entry->min_z = objectRow[13];
                entry->max_z = objectRow[14];
                entry->max_x = objectRow[15];
                entry->max_y = objectRow[16];
                entry->min_y = objectRow[17];
                entry->first_frame = objectRow[2];
                entry->frame_limit = objectRow[9] + 1;
                entry->frame_step = objectRow[10];
                obj->world_x = entry->min_x + rand() % (entry->max_x - entry->min_x);
                obj->world_z = entry->min_z + rand() % (entry->max_z - entry->min_z);
                (*(s32 *)obj->world_y_bytes) = entry->min_y + rand() % (entry->max_y - entry->min_y);
                child = battle_effect_init_position(
                    (EffectPosition *)(scene.effects + objectSlot * 0xC0), obj->body_resource_key,
                    obj->world_x, *(s32 *)obj->world_y_bytes, obj->world_z);
                obj->primary_children[0] = child;
                child->core.owner = obj;
                child->core.fade_level = 255;
                ((u8 *)obj)[0xAB] = 255;
                child->core.draw = func_001F70CC;
                child->core.state.selector.field_00 = obj->body_resource_key;
                child->core.draw_mode = 2;
                child->core.state.update.field4C = child;
                child->flags = 16;
                battle_scene_append_primary_node(child);
                func_002073CC(obj->body_resource_key, obj->secondary_class_id.word);
                func_001F0E64(&child->core.state.selector,
                              (u16)objectRow[2] + rand() % ((u16)objectRow[9] - (u16)objectRow[2] + 1));
            }
        } else {
            obj = scene.objects + objectSlot;
            obj->primary_class_id.word = 0x100;
            obj->body_resource_key = (u16)objectRow[0];
            obj->secondary_class_id.word = (u16)objectRow[1];
            obj->world_x = objectRow[4];
            (*(s32 *)obj->world_y_bytes) = objectRow[5];
            obj->world_z = objectRow[6];
            if ((*(s32 *)obj->world_y_bytes) == (int)0x80000000)
                (*(s32 *)obj->world_y_bytes) = func_001FF7EC(obj->world_x, obj->world_z);
            child = battle_effect_init_position(
                (EffectPosition *)(scene.effects + objectSlot * 0xC0), obj->body_resource_key,
                obj->world_x, *(s32 *)obj->world_y_bytes, obj->world_z);
            obj->primary_children[0] = child;
            child->core.owner = obj;
            child->core.fade_level = 255;
            ((u8 *)obj)[0xAB] = 255;
            child->core.draw = func_001F70CC;
            child->core.state.selector.field_00 = obj->body_resource_key;
            child->core.state.update.field4C = child;
            if (objectRow[3] & 1) {
                child->core.draw_mode = 3;
                child->core.position[0] = objectRow[7];
                child->core.position[1] = objectRow[8];
                child->core.position[2] = 0;
            } else {
                child->core.draw_mode = 2;
            }
            child->flags = (u16)objectRow[3];
            battle_scene_append_primary_node(child);
            func_002073CC(obj->body_resource_key, obj->secondary_class_id.word);
            func_001F0E64(&child->core.state.selector, (u16)objectRow[2]);
            objectSlot++;
        }
    }
    func_001FFAD0();
}

static inline void Mtx1F8_Push(u32 w0) {
    CombatDrawCommand *g = g_display_list_cursor;
    g_display_list_cursor = g + 1;
    g->first = w0;
    g->second = (u32)D_801969B0++;
}

void func_001FC3BC(u8 *data) {
    Light1F8 *transform = (Light1F8 *)(data + 4);
    CombatDrawCommand *g;
    g = g_display_list_cursor;
    g_display_list_cursor = g + 1;
    g->first = 0xE7000000;
    g->second = 0;
    func_000225d0(D_801969B0, -160.0f, 160.0f, -120.0f, 120.0f, 1.0f, 2000.0f, 1.0f);
    guTranslate(D_801969B0 + 1, transform->pos[0], transform->pos[1], transform->pos[2]);
    guScale(D_801969B0 + 2, transform->scale[0], transform->scale[1], transform->scale[2]);
    func_00023018(D_801969B0 + 3, transform->dir[0], transform->dir[1], transform->dir[2]);
    Mtx1F8_Push(0xDA380007);
    Mtx1F8_Push(0xDA380003);
    Mtx1F8_Push(0xDA380001);
    Mtx1F8_Push(0xDA380001);
}

static void func_001FC538(u8 *image)
{
    SignedImagePart *part = (SignedImagePart *)(image + 8);
    int i;
    for (i = 0; i < image[3]; part = part->next, i++) {
        SignedImagePart *current = part;
        u8 *pixels;
        int stride, rows, alpha_stride;
        CombatDrawVertex *start;
        int remaining, row, strip_height;
        int left, width, right;
        stride = func_00201E38(2, current->width);
        alpha_stride = func_00201E38(1, current->width);
        remaining = current->height;
        start = D_80197178;
        pixels = (u8 *)(current + 1);
        rows = 0x1000 / (stride + alpha_stride);
        width = current->width;
        left = current->x;
        right = (s16)(current->x + current->width);
        row = 0;
        while (remaining > 0) {
            write_strip_vertex((Vtx1F8 *)D_80197178++, left, -(current->y + row), 0, row);
            write_strip_vertex((Vtx1F8 *)D_80197178++, right, -(current->y + row), width, row);
            if (rows >= remaining) {
                row += remaining;
                write_strip_vertex((Vtx1F8 *)D_80197178++, left, -(current->y + row), 0, row);
                write_strip_vertex((Vtx1F8 *)D_80197178++, right, -(current->y + row), width, row);
                break;
            }
            remaining -= rows;
            row += rows;
        }
        remaining = current->height;
        row = 0;
        while (start + 2 < D_80197178) {
            strip_height = rows;
            if (remaining < rows) strip_height = remaining;
            COMBAT_DRAW_PAIR(0xFD100000 | ((func_00201E9C(2, current->width) - 1) & 0xFFF), (u32)pixels);
            COMBAT_DRAW_PAIR(0xF5100000 | LINE(current->width * 2), 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(current->width) | YBOUND(row + strip_height - 1));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5100000 | LINE(current->width * 2), 0);
            COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(current->width) | YBOUND(row + strip_height - 1));
            COMBAT_DRAW_PAIR(0xFD880000 | ((func_00201E9C(1, current->width) - 1) & 0xFFF), (u32)(pixels + stride * current->height));
            COMBAT_DRAW_PAIR(0xF5880000 | LINE(current->width) | ((rows * stride / 8) & 0x1FF), 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(current->width) | YBOUND(row + strip_height - 1));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5880000 | LINE(current->width) | ((rows * stride / 8) & 0x1FF), 0x01000000);
            COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), 0x01000000 | XBOUND(current->width) | YBOUND(row + strip_height - 1));
            COMBAT_DRAW_PAIR(0x01004008, (u32)start);
            COMBAT_DRAW_PAIR(0x06000406, 0x602);
            start += 2;
            row += strip_height;
            remaining -= strip_height;
        }
    }
}

#define PAIR COMBAT_DRAW_PAIR
#define LOAD_FLAGS \
    (COMBAT_DRAW_FIELD(7, 24, 3) | COMBAT_DRAW_FIELD(cmt, 18, 2) | \
     COMBAT_DRAW_FIELD(maskt, 14, 4) | COMBAT_DRAW_FIELD(shiftt, 10, 4) | \
     COMBAT_DRAW_FIELD(cms, 8, 2) | COMBAT_DRAW_FIELD(masks, 4, 4) | \
     COMBAT_DRAW_FIELD(shifts, 0, 4))
#define RENDER_FLAGS \
    (COMBAT_DRAW_FIELD(palette, 20, 4) | COMBAT_DRAW_FIELD(cmt, 18, 2) | \
     COMBAT_DRAW_FIELD(maskt, 14, 4) | COMBAT_DRAW_FIELD(shiftt, 10, 4) | \
     COMBAT_DRAW_FIELD(cms, 8, 2) | COMBAT_DRAW_FIELD(masks, 4, 4) | \
     COMBAT_DRAW_FIELD(shifts, 0, 4))
#define COORD(x, y, shift, prefix) \
    ((prefix) | COMBAT_DRAW_FIELD((u32)(x) << (shift), 12, 12) | COMBAT_DRAW_FIELD((u32)(y) << 2, 0, 12))
#define TEXTURE(imageWord, loadWord, renderWord, imageWidth, line, xshift) { \
    PAIR((imageWord) | (((imageWidth) - 1) & 0xFFF), (u32)image); \
    PAIR((loadWord) | (((line) & 0x1FF) << 9), LOAD_FLAGS); \
    PAIR(0xE6000000, 0); \
    PAIR(COORD(x0, y0, xshift, 0xF4000000), COORD(x1, y1, xshift, 0x07000000)); \
    PAIR(0xE7000000, 0); \
    PAIR((renderWord) | (((line) & 0x1FF) << 9), RENDER_FLAGS); \
    PAIR(COORD(x0, y0, 2, 0xF2000000), COORD(x1, y1, 2, 0)); \
}

/* The height argument is an unused ABI slot. End coordinates are inclusive.
 * Signed shifts in the line calculations retain the original negative-input
 * rounding; coordinate packing uses unsigned shifts before masking.
 * Plain compound command macros and prefix-first field packing preserve the
 * compiler's command scheduling; do/while wrappers retain extra loop notes.
 */
void func_001FCB28(void *image, int type, int format, int width, int height,
                   int x0, int y0, int x1, int y1, u32 palette,
                   u32 cms, u32 cmt, u32 masks, u32 maskt,
                   u32 shifts, u32 shiftt)
{
    switch (type) {
    case 0:
        switch (format) {
        case 2:
            TEXTURE(0xFD100000, 0xF5100000, 0xF5100000, width,
                    (int)(((u32)x1 - (u32)x0) * 2 + 9) >> 3, 2);
            return;
        case 3:
            TEXTURE(0xFD180000, 0xF5180000, 0xF5180000, width,
                    (int)(((u32)x1 - (u32)x0) * 2 + 9) >> 3, 2);
            return;
        }
        return;
    case 3:
        switch (format) {
        case 0:
            TEXTURE(0xFD680000, 0xF5680000, 0xF5600000, width >> 1,
                    (((int)((u32)x1 - (u32)x0 + 1) >> 1) + 7) >> 3, 1);
            return;
        case 1:
            TEXTURE(0xFD680000, 0xF5680000, 0xF5680000, width,
                    (int)((u32)x1 - (u32)x0 + 8) >> 3, 2);
            return;
        case 2:
            TEXTURE(0xFD700000, 0xF5700000, 0xF5700000, width,
                    (int)(((u32)x1 - (u32)x0) * 2 + 9) >> 3, 2);
            return;
        }
        return;
    case 4:
        switch (format) {
        case 0:
            TEXTURE(0xFD880000, 0xF5880000, 0xF5800000, width >> 1,
                    (((int)((u32)x1 - (u32)x0 + 1) >> 1) + 7) >> 3, 1);
            return;
        case 1:
            TEXTURE(0xFD880000, 0xF5880000, 0xF5880000, width,
                    (int)((u32)x1 - (u32)x0 + 8) >> 3, 2);
            return;
        }
        return;
    }
}

#undef RENDER_FLAGS
#define RENDER_FLAGS \
    (COMBAT_DRAW_FIELD(tile, 24, 3) | COMBAT_DRAW_FIELD(palette, 20, 4) | \
     COMBAT_DRAW_FIELD(cmt, 18, 2) | COMBAT_DRAW_FIELD(maskt, 14, 4) | \
     COMBAT_DRAW_FIELD(shiftt, 10, 4) | COMBAT_DRAW_FIELD(cms, 8, 2) | \
     COMBAT_DRAW_FIELD(masks, 4, 4) | COMBAT_DRAW_FIELD(shifts, 0, 4))
#undef TEXTURE
#define TEXTURE(imageWord, loadWord, renderWord, imageWidth, line, xshift) { \
    PAIR((imageWord) | (((imageWidth) - 1) & 0xFFF), (u32)image); \
    PAIR((loadWord) | (((line) & 0x1FF) << 9) | COMBAT_DRAW_FIELD(textureMemory, 0, 9), LOAD_FLAGS); \
    PAIR(0xE6000000, 0); \
    PAIR(COORD(x0, y0, xshift, 0xF4000000), COORD(x1, y1, xshift, 0x07000000)); \
    PAIR(0xE7000000, 0); \
    PAIR((renderWord) | (((line) & 0x1FF) << 9) | COMBAT_DRAW_FIELD(textureMemory, 0, 9), RENDER_FLAGS); \
    PAIR(COORD(x0, y0, 2, 0xF2000000), COORD(x1, y1, 2, COMBAT_DRAW_FIELD(tile, 24, 3))); \
}

/* The height argument is an unused ABI slot. End coordinates are inclusive.
 * Signed shifts in the line calculations retain the original negative-input
 * rounding; coordinate packing uses unsigned shifts before masking.
 * Plain compound command macros and prefix-first field packing preserve the
 * compiler's command scheduling; do/while wrappers retain extra loop notes.
 */
void func_001FD56C(void *image, u32 textureMemory, u32 tile,
                   int type, int format, int width, int height,
                   int x0, int y0, int x1, int y1, u32 palette,
                   u32 cms, u32 cmt, u32 masks, u32 maskt,
                   u32 shifts, u32 shiftt)
{
    switch (type) {
    case 0:
        switch (format) {
        case 2:
            TEXTURE(0xFD100000, 0xF5100000, 0xF5100000, width,
                    (int)(((u32)x1 - (u32)x0) * 2 + 9) >> 3, 2);
            return;
        case 3:
            TEXTURE(0xFD180000, 0xF5180000, 0xF5180000, width,
                    (int)(((u32)x1 - (u32)x0) * 2 + 9) >> 3, 2);
            return;
        }
        return;
    case 3:
        switch (format) {
        case 0:
            TEXTURE(0xFD680000, 0xF5680000, 0xF5600000, width >> 1,
                    (((int)((u32)x1 - (u32)x0 + 1) >> 1) + 7) >> 3, 1);
            return;
        case 1:
            TEXTURE(0xFD680000, 0xF5680000, 0xF5680000, width,
                    (int)((u32)x1 - (u32)x0 + 8) >> 3, 2);
            return;
        case 2:
            TEXTURE(0xFD700000, 0xF5700000, 0xF5700000, width,
                    (int)(((u32)x1 - (u32)x0) * 2 + 9) >> 3, 2);
            return;
        }
        return;
    case 4:
        switch (format) {
        case 0:
            TEXTURE(0xFD880000, 0xF5880000, 0xF5800000, width >> 1,
                    (((int)((u32)x1 - (u32)x0 + 1) >> 1) + 7) >> 3, 1);
            return;
        case 1:
            TEXTURE(0xFD880000, 0xF5880000, 0xF5880000, width,
                    (int)((u32)x1 - (u32)x0 + 8) >> 3, 2);
            return;
        }
        return;
    case 2:
        switch (format) {
        case 0:
            TEXTURE(0xFD480000, 0xF5480000, 0xF5400000, width >> 1,
                    (((int)((u32)x1 - (u32)x0 + 1) >> 1) + 7) >> 3, 1);
            return;
        case 1:
            TEXTURE(0xFD480000, 0xF5480000, 0xF5480000, width,
                    (int)((u32)x1 - (u32)x0 + 8) >> 3, 2);
            return;
        }
        return;
    }
}

#define VERTEX_CURSOR D_80197178

void func_001FDEC8(u8 *unit, u8 *tint)
{
    CombatPoseIndexedRecord decoded;
    int index;
    Func001F0E64Record *pose;
    int poseId;
    int red, green, blue, alpha;
    CombatDrawCommand *state;
    int stride, top, flags, capacity, accumulated;
    u8 *image;
    DrawImage *header, *companion;
    int left, right, leftU, rightU;
    int strip, row;
    int remaining;
    int nextAccumulated, nextNormalRow, nextRow, nextRemaining;

    pose = &((BattleSceneUnit *)unit)->pose;
    poseId = (short)pose->field_0A;
    state = 0;
    red = D_80220E70;
    green = D_80220E72;
    blue = D_80220E74;
    alpha = 255;
    if (tint) {
        red = red * tint[0] / 255;
        green = green * tint[1] / 255;
        blue = blue * tint[2] / 255;
        alpha = alpha * tint[3] / 255;
    }
    {
        CombatDrawCommand *cmd;
        BattleSceneUnit *record = (BattleSceneUnit *)unit;
        int x, y;
        float translateX, translateY;
        cmd = g_display_list_cursor;
        cmd->first = 0xE7000000;
        cmd->second = 0;
        g_display_list_cursor = cmd + 1;
        x = record->position[0];
        y = record->position[1];
        translateX = x + (short)record->pose.field_0C;
        translateY = y + (short)record->pose.field_0E;
        guTranslate(D_801969B0, translateX, translateY,
                    record->position[2] + (short)record->pose.field_10);
    }
    PAIR(0xDA380000, (u32)D_801969B0++);
    for (index = 0; ; index++) {
        if (!func_00205608(pose->field_00, poseId, index, &decoded.record)) {
            break;
        }
        companion = 0;
        image = func_00206888(pose->field_00, &decoded, ((BattleSceneUnit *)unit)->variant, 0);
        if (!image) {
            /* Retail spins when the pose has no image. */
            for (;;) {}
        }
        if (image[2] == 4) {
            if (D_801CEAB0 == 47 || D_801CEAB0 == 48) {
                red = green = blue = 0;
            }
            if (func_00205794() & 1) {
                red = 255;
                green = 200;
                blue = 130;
                if (tint) {
                    red = tint[0] * red / 255;
                    green = tint[1] * green / 255;
                    blue = tint[2] * blue / 255;
                    alpha = alpha * tint[3] / 255;
                }
            }
        }
        header = (DrawImage *)image;
        stride = func_00201E38(header->type.bytes.format, header->width);
        if (header->type.value == 2) {
            companion = (DrawImage *)((image + 8) + stride * header->height);
            capacity = 4096 / (int)(stride + func_00201E38(companion->type.bytes.format, companion->width));
            if (state != D_801CEB10) {
                state = D_801CEB10;
                PAIR(0xDE000000, (u32)state);
            }
        } else {
            capacity = 4096 / stride;
            if (state != D_801CEB20) {
                state = D_801CEB20;
                PAIR(0xDE000000, (u32)state);
            }
        }
        alpha = alpha * pose->field_12[index] / 255;
        PAIR(0xFA000000, COMBAT_DRAW_FIELD(red, 24, 8) | COMBAT_DRAW_FIELD(green, 16, 8) |
                         COMBAT_DRAW_FIELD(blue, 8, 8) | (alpha & 255));
        remaining = header->height;
        left = decoded.record.field_04;
        top = -decoded.record.field_08;
        right = decoded.record.field_0C + left;
        flags = decoded.record.field_14;
        if (flags & 1) {
            leftU = decoded.record.field_0C - 1;
            rightU = 0;
        } else {
            leftU = 0;
            rightU = decoded.record.field_0C - 1;
        }
        accumulated = 0;
        guScale(D_801969B0, decoded.record.field_18, decoded.record.field_1C, 1.0f);
        PAIR(0xDA380000, (u32)D_801969B0++);
        strip = capacity;
        if (remaining < strip) strip = remaining;
        if (!(flags & 2)) row = 0;
        else row = remaining - strip;
        do {
            if (!(flags & 2)) {
                int y = top - accumulated;
                int bottomY, nextY;
                func_002103EC(VERTEX_CURSOR, (short)left, (short)y, (short)leftU, (short)row);
                func_002103EC(VERTEX_CURSOR + 1, (short)(right - 1), (short)y, (short)rightU, (short)row);
                nextY = y + 1;
                bottomY = (short)(nextY - strip);

                func_002103EC(VERTEX_CURSOR + 2, (short)left, bottomY, (short)leftU, (short)(row + strip - 1));
                func_002103EC(VERTEX_CURSOR + 3, (short)(right - 1), bottomY, (short)rightU, (short)(row + strip - 1));
            } else {
                int y = top - accumulated;
                int bottomY, nextY;

                func_002103EC(VERTEX_CURSOR, (short)left, (short)y, (short)leftU, (short)(row + strip - 1));
                func_002103EC(VERTEX_CURSOR + 1, (short)(right - 1), (short)y, (short)rightU, (short)(row + strip - 1));
                nextY = y + 1;
                bottomY = (short)(nextY - strip);

                func_002103EC(VERTEX_CURSOR + 2, (short)left, bottomY, (short)leftU, (short)row);
                func_002103EC(VERTEX_CURSOR + 3, (short)(right - 1), bottomY, (short)rightU, (short)row);
            }

            PAIR(0x01004008, (u32)VERTEX_CURSOR);
            VERTEX_CURSOR += 4;

            if (!companion) {
                func_001FCB28(image + 8, header->type.bytes.kind, header->type.bytes.format,
                              func_00201E9C(header->type.bytes.format, header->width), strip, 0, row,
                              header->width - 1, row + strip - 1, 0, 0, 0, 0, 0, 0, 0);
            } else {
                PAIR(0xFD100000 | COMBAT_DRAW_FIELD(func_00201E9C(header->type.bytes.format, header->width) - 1, 0, 12),
                     (u32)(image + 8));
                PAIR(0xF5100000 | COMBAT_DRAW_FIELD((header->width * 2 + 7) >> 3, 9, 9), 0x07000000);
                PAIR(0xE6000000, 0);
                PAIR(0xF4000000 | COMBAT_DRAW_FIELD((u32)row << 2, 0, 12),
                     0x07000000 | COMBAT_DRAW_FIELD((u32)(header->width - 1) << 2, 12, 12) |
                         COMBAT_DRAW_FIELD((u32)(row + strip - 1) << 2, 0, 12));
                PAIR(0xE7000000, 0);
                PAIR(0xF5100000 | COMBAT_DRAW_FIELD((header->width * 2 + 7) >> 3, 9, 9), 0);
                PAIR(0xF2000000 | COMBAT_DRAW_FIELD((u32)row << 2, 0, 12),
                     COMBAT_DRAW_FIELD((u32)(header->width - 1) << 2, 12, 12) |
                         COMBAT_DRAW_FIELD((u32)(row + strip - 1) << 2, 0, 12));

                func_001FD56C(companion + 1, (capacity * stride) / 8, 1, companion->type.bytes.kind,
                              companion->type.bytes.format, func_00201E9C(companion->type.bytes.format, companion->width),
                              companion->height, 0, row, companion->width - 1, row + strip - 1,
                              0, 0, 0, 0, 0, 0, 0);
            }
            PAIR(0x06000602, 0x00000406);
            /* Consecutive strips share one texture row. */
            nextAccumulated = accumulated - 1;
            accumulated = nextAccumulated + strip;
            if (!(flags & 2)) {
                nextNormalRow = row - 1;
                row = nextNormalRow + strip;
            } else {
                nextRow = row + 1;
                nextRow -= strip;
                row = nextRow < 0 ? 0 : nextRow;
            }
            nextRemaining = remaining + 1;
            remaining = nextRemaining - strip;
            if (remaining < 2) {
                break;
            }
            if (strip >= remaining) {
                strip = remaining;
            }
        } while (1);
        PAIR(0xD8380002, 0x40);
    }
    PAIR(0xD8380002, 0x40);
}

void func_001FEA1C(ImgRef1F8 *pp) {
    CombatDrawCommand *g;
    u8 r;
    u8 gr;
    u8 b;
    u8 a;
    u32 i;
    f32 z;
    f32 d0;
    f32 d1;
    if (pp->img != ((void *)0)) {
        r = D_80220E71;
        gr = D_80220E73;
        b = D_80220E75;
        g = g_display_list_cursor;
        g->first = 0xDE000000;
        g->second = (u32)D_801CEBA0;
        g_display_list_cursor = g + 1;
        a = 0xFF;
        if (D_801D0828[4] & 1) {
            r = r * D_801D0828[0] / 255;
            gr = gr * D_801D0828[1] / 255;
            b = b * D_801D0828[2] / 255;
            a = a * D_801D0828[3] / 255;
        }
        g[1].first = 0xFA000000;
        g[1].second = (r << 24) | ((gr & 0xFF) << 16) | ((b & 0xFF) << 8) | (a & 0xFF);
        g_display_list_cursor = g + 2;
        func_001FAD18(pp);
    }
    {
        CombatDrawCommand *g2 = g_display_list_cursor;
        g2->first = 0xDE000000;
        g2->second = (u32)D_801CEB30;
        g2++;
        g_display_list_cursor = g2;
    }
    for (i = 0; i < D_801D0770.unitCount; i++) {
        z = D_801D0770.units[i].position[2];
        d0 = D_801D0770.firstZ - z;
        if (!(d0 > 0.0f)) {
            d0 = -d0;
        }
        d1 = D_801D0770.secondZ - z;
        if (!(d1 > 0.0f)) {
            d1 = -d1;
        }
        if (d1 < d0) {
            continue;
        }
        func_001FDEC8((u8 *)&D_801D0770.units[i],
                                 (D_801D0828[4] & 2) ? D_801D0828 : ((void *)0));
    }
}

void func_001FED0C(ImgRef1F8 *pp) {
    CombatDrawCommand *g;
    u8 r;
    u8 gr;
    u8 b;
    u8 a;
    u32 i;
    f32 z;
    f32 d0;
    f32 d1;
    {
        CombatDrawCommand *g2 = g_display_list_cursor;
        g2->first = 0xDE000000;
        g2->second = (u32)D_801CEB30;
        g2++;
        g_display_list_cursor = g2;
    }
    for (i = 0; i < D_801D0770.unitCount; i++) {
        z = D_801D0770.units[i].position[2];
        d0 = D_801D0770.firstZ - z;
        if (!(d0 > 0.0f)) {
            d0 = -d0;
        }
        d1 = D_801D0770.secondZ - z;
        if (!(d1 > 0.0f)) {
            d1 = -d1;
        }
        if (d0 <= d1) {
            continue;
        }
        if (z <= D_801D0770.secondZ) {
            continue;
        }
        func_001FDEC8((u8 *)&D_801D0770.units[i],
                                 (D_801D0828[4] & 4) ? D_801D0828 : ((void *)0));
    }
    if (pp->img != ((void *)0)) {
        r = D_80220E71;
        gr = D_80220E73;
        b = D_80220E75;
        g = g_display_list_cursor;
        g->first = 0xDE000000;
        g->second = (u32)D_801CEC18;
        g_display_list_cursor = g + 1;
        a = 0xFF;
        if (D_801D0828[4] & 8) {
            r = r * D_801D0828[0] / 255;
            gr = gr * D_801D0828[1] / 255;
            b = b * D_801D0828[2] / 255;
            a = a * D_801D0828[3] / 255;
        }
        g[1].first = 0xFA000000;
        g[1].second = (r << 24) | ((gr & 0xFF) << 16) | ((b & 0xFF) << 8) | (a & 0xFF);
        g_display_list_cursor = g + 2;
        func_001FC538(pp->img);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3000A01, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    {
        CombatDrawCommand *g2 = g_display_list_cursor;
        g2->first = 0xDE000000;
        g2->second = (u32)D_801CEB30;
        g2++;
        g_display_list_cursor = g2;
    }
    for (i = 0; i < D_801D0770.unitCount; i++) {
        z = D_801D0770.units[i].position[2];
        d0 = D_801D0770.firstZ - z;
        if (!(d0 > 0.0f)) {
            d0 = -d0;
        }
        d1 = D_801D0770.secondZ - z;
        if (!(d1 > 0.0f)) {
            d1 = -d1;
        }
        if (d0 <= d1) {
            continue;
        }
        if (D_801D0770.secondZ < z) {
            continue;
        }
        func_001FDEC8((u8 *)&D_801D0770.units[i],
                                 (D_801D0828[4] & 0x10) ? D_801D0828 : ((void *)0));
    }
}

void func_001FF108(void) {
    u32 i;
    func_00200684();
    func_001FB14C(D_801D0770.sprite);
    func_001FB14C(D_801D0770.secondSprite);
    resource_free(D_801D0770.points);
    resource_free(D_801D0770.triangles);
    resource_free(D_801D0770.planes);
    for (i = 0; i < D_801D0770.objectCount; i++) {
        func_001F0F90(D_801D0770.objects[i].primary_children[0]);
    }
    resource_free(D_801D0770.objects);
    resource_free(D_801D0770.effects);
    for (i = 0; i < D_801D0770.unitCount; i++) {
        func_00205988(D_801D0770.units[i].pose.field_00, D_801D0770.units[i].variant);
    }
    resource_free(D_801D0770.units);
    bzero(&D_801D0770, sizeof(D_801D0770));
}

static int func_001FF2F0(short x, short z, int vertex_address, int triangle_address, int count)
{
    float dx[4], dz[4];
    float best = 999999.0f;
    unsigned int match = count;
    unsigned int i, j;
    for (i = 0; i < (unsigned int)count; i++) {
        Triangle *triangle = &((Triangle *)triangle_address)[i];
        Point *vertices = (Point *)vertex_address;
        Point *a = &vertices[triangle->corner[0]];
        Point *b = &vertices[triangle->corner[1]];
        Point *c = &vertices[triangle->corner[2]];
        short min_x, max_x, min_z, max_z;
        float distance;
        min_x = a->x;
        if (b->x < min_x) min_x = b->x;
        if (c->x < min_x) min_x = c->x;
        max_x = a->x;
        if (b->x > max_x) max_x = b->x;
        if (c->x > max_x) max_x = c->x;
        min_z = a->z;
        if (b->z < min_z) min_z = b->z;
        if (c->z < min_z) min_z = c->z;
        max_z = a->z;
        if (b->z > max_z) max_z = b->z;
        if (c->z > max_z) max_z = c->z;
        if ((x < min_x) | (x > max_x)) continue;
        if ((z < min_z) | (z > max_z)) continue;
        dx[0] = a->x - x;
        dz[0] = a->z - z;
        dx[1] = b->x - x;
        dz[1] = b->z - z;
        dx[2] = c->x - x;
        dz[2] = c->z - z;
        distance = 0.0f;
        for (j = 0; j < 3; j++) {
            distance += __builtin_sqrtf(dx[j] * dx[j] + dz[j] * dz[j]);
        }
        if (distance < best) {
            best = distance;
            match = i;
        }
    }
    return match;
}

static float func_001FF5EC(short x, short z, int first, int second, int limit)
{
    int index;
    float result = 0.0f;
    double value, length, dx, dy, dz;
    Plane *plane;
    z = -z;
    index = func_001FF2F0(x, z, first, second, limit);
    if (index == limit) {
        if (x > 170) x = 170;
        if (x < -170) x = -170;
        if (z > 57) z = 57;
        if (z < -57) z = -57;
        index = func_001FF2F0(x, z, first, second, limit);
    }
    if (index != limit) {
        double zero = 0.0;
        plane = &D_801D07F0[index];
        length = plane->x * plane->x + plane->y * plane->y + plane->z * plane->z;
        value = plane->x * x + plane->z * z + plane->offset;
        if (value > zero) {
            dy = value * -plane->y / length;
            dx = value * -plane->x / length;
            dz = value * -plane->z / length;
        } else {
            dy = -value * plane->y / length;
            dx = -value * plane->x / length;
            dz = -value * plane->z / length;
        }
        /* KMC barrier: preserves dy vs dx floating-point register allocation. */
        do {
            if (dy != zero)
                result = (dx * dx + dz * dz) / dy + dy;
        } while (0);
    }
    return result;
}

float func_001FF7EC(s16 a, s16 b) {
    return func_001FF5EC(a, b, (s32)D_801D07E8, (s32)D_801D07EC, D_801D07E4);
}

void func_001FF830(signed short value0, signed short value1, signed short value2, signed short value3) {
    D_801D07F4 = value0;
    D_801D07F6 = value1;
    D_801D07F8 = value2;
    D_801D07FA = value3;
    D_801D080C = 0;
    D_801D080D = 1;
}

void func_001FF868(signed short target0, signed short target1, signed short target2, signed short target3, unsigned char duration) {
    D_801D0804 = target0;
    D_801D0806 = target1;
    D_801D0808 = target2;
    D_801D080A = target3;
    D_801D080D = 0;
    D_801D07FC = D_801D07F4;
    D_801D07FE = D_801D07F6;
    D_801D0800 = D_801D07F8;
    D_801D0802 = D_801D07FA;
    D_801D080C = duration;
}

static void func_001FF8E0(void) {
    u32 step;

    if (D_801D080C != 0) {
        step = D_801D080D & 0xFF;
        if ((u8)D_801D080C >= step) {
            D_801D080D += 1;
            D_801D07F4 = D_801D07FC + ((s32)((D_801D0804 - D_801D07FC) * step) / (s32)D_801D080C);
            D_801D07F6 = D_801D07FE + ((s32)((D_801D0806 - D_801D07FE) * step) / (s32)D_801D080C);
            D_801D07F8 = D_801D0800 + ((s32)((D_801D0808 - D_801D0800) * step) / (s32)D_801D080C);
            D_801D07FA = D_801D0802 + ((s32)((D_801D080A - D_801D0802) * step) / (s32)D_801D080C);
        }
    }
}

void func_001FFA8C(void)
{
    bzero(&D_801D0770, 0xA0);
    bzero(D_801D0748, 0x1C);
    bzero(D_801D0828, 5);
}

void func_001FFAD0(void) {
    D_801D0774[0].rgba[0] = D_801D0774[0].rgba[1] = D_801D0774[0].rgba[2] = D_801D0774[0].rgba[3] = 0xFF;
    D_801D0774[0].on = 1;
    D_801D0774[1].rgba[0] = D_801D0774[1].rgba[1] = D_801D0774[1].rgba[2] = D_801D0774[1].rgba[3] = 0xFF;
    D_801D0774[1].on = 1;
    D_801D0774[0].pos[0] = D_801D0774[0].pos[1] = 0.0f;
    D_801D0774[0].dir[0] = D_801D0774[0].dir[1] = D_801D0774[0].dir[2] = 0.0f;
    D_801D0774[1].pos[0] = D_801D0774[1].pos[1] = 0.0f;
    D_801D0774[1].dir[0] = D_801D0774[1].dir[1] = D_801D0774[1].dir[2] = 0.0f;
    D_801D0774[0].pos[2] = -5.0f;
    D_801D0774[0].scale[0] = D_801D0774[0].scale[1] = D_801D0774[0].scale[2] = 1.0f;
    D_801D0774[1].pos[2] = -905.0f;
    D_801D0774[1].scale[0] = D_801D0774[1].scale[1] = D_801D0774[1].scale[2] = 1.0f;
    bzero(&D_801D07F4, 0x1A);
}

u8 func_001FFBFC(void)
{
    int channel;

    if ((D_801976DA ^ 0x18) == 0) return 255;
    if (D_801CEAB0 == 0x3B && D_801936A7 == 0x20) return 255;
    if (D_801CEAB0 == 0x2E) return 255;
    if (uses_fixed_color(D_801CEAB0)) return 255;
    channel = (D_8018F557 * 128) / 255;
    return scaled_channel(channel);
}

u8 func_001FFCC8(void)
{
    int channel;

    if ((D_801976DA ^ 0x18) == 0) return 255;
    if (D_801CEAB0 == 0x3B && D_801936A7 == 0x20) return 128;
    if (D_801CEAB0 == 0x2E) return 210;
    if (uses_fixed_color(D_801CEAB0)) return 255;
    channel = (D_8018F558 * 128) / 255;
    return scaled_channel(channel);
}

u8 func_001FFDA4(void)
{
    int channel;

    if ((D_801976DA ^ 0x18) == 0) return 255;
    if (D_801CEAB0 == 0x3B && D_801936A7 == 0x20) return 128;
    if (D_801CEAB0 == 0x2E) return 0;
    if (uses_fixed_color(D_801CEAB0)) return 255;
    channel = (D_8018F559 * 128) / 255;
    return scaled_channel(channel);
}

void func_001FFE80(void)
{
    /* The primary correction and secondary position use disjoint live ranges.
     * Sharing their real short keeps the required KMC allocation order. */
    s16 original_short;
    s16 field0c_val;
    s16 upper_x_val;
    s16 field0c_upper;
    s16 lower_y_val;
    s16 field0e_val;
    s16 upper_y_val;
    s16 field0e_upper;
    s16 saved_field0e;
    s32 core_position;
    s16 core_field0e;
    s16 current_frame;
    s32 total_position;
    s32 primary_offset;
    s32 secondary_offset;
    u16 prev_frame;
    u16 saved_field0c;
    u16 saved_field10;
    u16 reset_base;
    u32 index;
    u8 timer_a;
    u8 timer_b;
    SecondaryRecord *pre_record;
    SecondaryCore *core;
    u32 entry_addr;
    SecondaryEntry *entry_ptr;
    PrimaryRecord *primary_rec;
    SecondaryRecord *post_record;
    SecondaryEntry *sec_entry;
    BattleCommandStream *cmd_stream;
    /* Retain the existing unaccessed automatic reserve from the production
     * source. Removing it changes KMC frame 152 to 128; its original type and
     * purpose are unknown. No new reserve is introduced by this retry. */
    s32 frame_padding[6];

    index = 0;
    if (D_801D07D4 != 0) {
        primary_offset = 0;
        do {
            primary_rec = (PrimaryRecord *)(D_801D07D0 + primary_offset);
            battle_pose_advance_script(&primary_rec->state, 0x100, 0, 0, 0);
            if (primary_rec->flags & 1) {
                original_short = primary_rec->lower_x;
                field0c_val = primary_rec->state.field0C;
                if (original_short > primary_rec->origin_x + field0c_val) {
                    primary_rec->state.field0C =
                        (s16)(primary_rec->upper_x + field0c_val - original_short);
                }
                upper_x_val = (s16)primary_rec->upper_x;
                field0c_upper = primary_rec->state.field0C;
                if (upper_x_val < primary_rec->origin_x + field0c_upper) {
                    primary_rec->state.field0C =
                        (s16)((u16)primary_rec->lower_x +
                              field0c_upper - upper_x_val);
                }
                lower_y_val = primary_rec->lower_y;
                field0e_val = primary_rec->state.field0E;
                if (lower_y_val > primary_rec->origin_y + field0e_val) {
                    primary_rec->state.field0E =
                        (s16)(primary_rec->upper_y + field0e_val - lower_y_val);
                }
                upper_y_val = (s16)primary_rec->upper_y;
                field0e_upper = primary_rec->state.field0E;
                if (upper_y_val < primary_rec->origin_y + field0e_upper) {
                    primary_rec->state.field0E =
                        (s16)((u16)primary_rec->lower_y +
                              field0e_upper - upper_y_val);
                }
            }
            index++;
            primary_offset += 0x64;
        } while (index < D_801D07D4);
    }

    index = 0;
    if (D_801D07E0 != 0) {
        secondary_offset = 0;
        do {
            sec_entry = (SecondaryEntry *)(secondary_offset + D_801D07D8);
            pre_record = sec_entry->record;
            prev_frame = pre_record->core.state.selector.field_04;
            /* This call also reads the pointer at enclosing offset 0x90. */
            battle_pose_advance_script(&pre_record->core.state.update,
                          sec_entry->extent,
                          0,
                          0,
                          0);
            entry_addr = secondary_offset + D_801D07D8;
            post_record = ((SecondaryEntry *)entry_addr)->record;
            core = &post_record->core;
            /* KMC joins these identical flag tests after alias analysis.
             * This preserves the measured record/core copy at the join. */
            if (prev_frame == 0) {
                if (!(post_record->flags & 0x10)) {
                    goto next_entry;
                }
            } else {
                if (!(post_record->flags & 0x10)) {
                    goto next_entry;
                }
            }
            core_position = core->position[1];
            core_field0e = (s16)core->state.selector.field_0E;
            entry_ptr = (SecondaryEntry *)entry_addr;
            original_short = (s16)core_position;
            saved_field0e = core_field0e;
            total_position = core_position + core_field0e;
            /* Keep the existing late-joined sign checks: collapsing them
             * early coalesces the original-position copy in KMC. */
            if (post_record == 0) {
                if (0 <= total_position) {
                    goto next_entry;
                }
            } else {
                if (0 <= total_position) {
                    goto next_entry;
                }
            }
            current_frame = (s16)core->state.selector.field_04;
            if (current_frame != prev_frame) {
                reset_base = entry_ptr->max_y;
                core->state.selector.field_0C = 0;
                core->state.selector.field_10 = 0;
                core->state.selector.field_0E = (s16)(reset_base - original_short);
                goto next_entry;
            }
            if (current_frame < ((SecondaryEntry *)entry_addr)->frame_limit) {
                saved_field0c = post_record->core.state.selector.field_0C;
                saved_field10 = post_record->core.state.selector.field_10;
                func_001F0E64(&post_record->core.state.selector,
                             current_frame +
                                 ((SecondaryEntry *)entry_addr)->frame_step);
                post_record->core.state.selector.field_0C = saved_field0c;
                post_record->core.state.selector.field_0E = saved_field0e;
                post_record->core.state.selector.field_10 = saved_field10;
            }
next_entry:
            index++;
            secondary_offset += 0xF8;
        } while (index < D_801D07E0);
    }

    func_001FF8E0();

    cmd_stream = g_battle_command_stream;
    timer_a = cmd_stream->field_82C;
    if (timer_a != 0) {
        timer_a--;
        cmd_stream->field_82C = timer_a;
        if (!(timer_a & 0xFF)) {
            D_801CEAA9 = 0;
        }
        cmd_stream = g_battle_command_stream;
    }

    timer_b = cmd_stream->field_82D;
    if (timer_b != 0) {
        timer_b--;
        cmd_stream->field_82D = timer_b;
        if (!(timer_b & 0xFF)) {
            D_801D0804 = 0;
            D_801D0806 = 0;
            D_801D0808 = 0;
            D_801D080A = 0;
            D_801D080C = 2;
            D_801D080D = 0;
            D_801D07FC = D_801D07F4;
            D_801D07FE = D_801D07F6;
            D_801D0800 = D_801D07F8;
            D_801D0802 = D_801D07FA;
        }
    }

    func_002013D0();
    return;
}

void func_0020019C(void) {
    u8 *s = (D_801D0770.sprite);
    SprPart1F8 *p = (SprPart1F8 *)(s + 8);
    s32 ox;
    s32 oy;
    u8 fb[2];
    u16 *dst;
    s32 n;
    u8 *out;
    if (*(u16 *)s != 0x4235) {
        return;
    }
    ox = D_801D0774[0].pos[0];
    oy = D_801D0774[0].pos[1];
    func_00019e10();
    fb[0] = 0;
    fb[1] = 1;
    if (D_800E7A0C == 1) {
        if (D_800C4BB8 == D_800A8204[0]) {
            fb[0] = 1;
            fb[1] = 2;
        } else if (D_800C4BB8 == D_800A8204[1]) {
            fb[0] = 0;
            fb[1] = 2;
        } else if (D_800C4BB8 == D_800A8204[2]) {
            fb[0] = 0;
            fb[1] = 1;
        }
    }
    dst = D_800A8204[fb[0]];
    for (n = 0; n < s[3]; n++) {
        SprPart1F8 *q = p;
        u16 *pix = (u16 *)(p + 1);
        s32 x0 = ox + p->x + 160;
        s32 y0 = -oy + p->y + 120;
        s32 stride = func_00201E9C(2, p->w);
        s32 j;
        for (j = 0; j < q->h; j++) {
            s32 i;
            for (i = 0; i < q->w; i++) {
                s32 xx = x0 + i;
                s32 yy = y0 + j;
                if (xx >= 0 && xx < 320 && yy >= 0 && yy < 240) {
                    dst[yy * 320 + xx] = pix[j * stride + i];
                }
            }
        }
        p = p->next;
    }
    func_001FB14C((D_801D0770.sprite));
    out = resource_alloc(0x25808);
    out[0] = '6';
    out[1] = '4';
    out[3] = 2;
    ((Descriptor10ResourceHeader *)out)->width = 320;
    out[2] = 0;
    ((Descriptor10ResourceHeader *)out)->height = 240;
    memcpy_aligned(out + 8, dst, 0x25800);
    (D_801D0770.sprite) = out;
}

int func_00200474(void)
{
    return (int)D_801D0770.sprite;
}

void func_00200480(void) {
    ResourceArchiveInput arc;
    ResourceArchiveRequest req;
    s32 *directory;
    s32 id;
    resource_free(D_801D0748[0]);
    D_801D0748[0] = ((void *)0);
    resource_free(D_801D074C);
    D_801D074C = ((void *)0);
    resource_free(D_801D0750);
    D_801D0750 = ((void *)0);
    resource_free(D_801D0754);
    D_801D0754 = ((void *)0);
    D_801D0748[0] = resource_load_decompressed(0x31D484);
    D_801D074C = resource_load_decompressed(0x31EE10);
    D_801D0750 = resource_load_decompressed(0x32007E);
    arc = D_801D02B0.input;
    req = D_801D02B0.request;
    directory = resource_alloc_tree_scan(resource_read_header_size(0x0218E9B4));
    resource_dma_read(directory, 0x0218E9B4);
    id = directory[2];
    resource_free(directory);
    arc.size = resource_read_header_size(id);
    arc.buffer = resource_alloc_tree_scan(arc.size);
    resource_dma_read(arc.buffer, id);
    req.record_index = D_801CEC80[D_801976DA == 0x18 ? 12 : (u8)(D_801976DA % 24)];
    boot_resource_archive_load_many(&arc, &req, 1);
    resource_free(arc.buffer);
    D_801D0758 = 0xAA;
    D_801D075A = 0x10;
    D_801D075C = 0x16;
    D_801D075E = 0x98;
    D_801D0760 = 1;
    D_801D0754 = req.buffer;
    func_00209170();
}

void func_00200684(void) {
    resource_free(D_801D0748[0]);
    resource_free(D_801D074C);
    resource_free(D_801D0750);
    resource_free(D_801D0754);
    bzero(D_801D0748, 0x1C);
    func_002091F4();
}

#define COUNTDOWN ((u32 *)g_battle_scene_context->field_01B4)

static inline u8 *image_palette(Size1F *image)
{
    return (u8 *)(image + 1) + func_00201E08(image->unk0[3], image->w, image->h);
}

#define LOAD_PAL(address, count) { \
    PAIR(0xFD100000, (u32)(address)); \
    PAIR(0xE8000000, 0); PAIR(0xF5000100, 0x07000000); \
    PAIR(0xE6000000, 0); PAIR(0xF0000000, count); PAIR(0xE7000000, 0); \
}

void func_002006E8(s32 left, s32 top, s32 panel_x, s32 panel_y)
{
    Size1F *image;
    s32 length;
    u32 ticks, alpha;

    PAIR(0xDE000000, (u32)D_801CEC98);
    PAIR(0xE3001001, 0x8000);
    image = D_801D0748[0];
    LOAD_PAL(image_palette(image), 0x073FC000);
    func_001F913C(D_801D0748[0], panel_x, panel_y);
    image = D_801D0748[1];
    LOAD_PAL(image_palette(image), 0x073FC000);
    func_001F913C(D_801D0748[1], left, top);
    image = D_801D0748[2];
    LOAD_PAL(image_palette(image), 0x073FC000);

    PAIR(0xFD480000 | ((func_00201E9C(image->unk0[3], image->w) - 1) & 0xFFF), (u32)(image + 1));
    PAIR(0xF5480800, 0x07000000);
    PAIR(0xE6000000, 0);
    PAIR(0xF4000000, 0x0706400C);
    PAIR(0xE7000000, 0);
    PAIR(0xF5480800, 0);
    PAIR(0xF2000000, 0x0006400C);

    length = (u32)g_battle_scene_context->field_01B0 < 3 ? (s32)(g_battle_scene_context->field_01AC * D_801D02C0) : 52;
    PAIR(0xE7000000, 0);
    PAIR(0xE4000000 | COMBAT_DRAW_FIELD((panel_x + 8) * 4 + length * 2, 12, 12) |
                       COMBAT_DRAW_FIELD((panel_y + 25) * 4, 0, 12),
         COMBAT_DRAW_FIELD((panel_x + 8) * 4, 12, 12) | COMBAT_DRAW_FIELD((panel_y + 21) * 4, 0, 12));
    PAIR(0xE1000000, 0);
    PAIR(0xF1000000, 0x04000400);
    PAIR(0xE7000000, 0);

    if (battle_get_clash_flag_40()) {
        if ((u32)g_battle_scene_context->field_01B0 != 0) {
            if (COUNTDOWN[0] & 2)
                func_001F8DDC(image, 39, 5, 13, 13, panel_x + 1, panel_y + 8);
            else
                func_001F8DDC(image, 39, 20, 13, 13, panel_x + 1, panel_y + 8);
        } else {
            func_001F8DDC(image, 39, 35, 13, 13, panel_x + 1, panel_y + 8);
        }
    } else if ((u32)g_battle_scene_context->field_01B0 != 0) {
        if (COUNTDOWN[0] & 2)
            func_001F8DDC(image, 0, 5, 13, 13, panel_x + 1, panel_y + 8);
        else
            func_001F8DDC(image, 0, 20, 13, 13, panel_x + 1, panel_y + 8);
    }
    if ((u32)g_battle_scene_context->field_01B0 >= 2) {
        if (COUNTDOWN[1] & 2)
            func_001F8DDC(image, 13, 5, 13, 13, panel_x + 14, panel_y + 8);
        else
            func_001F8DDC(image, 13, 20, 13, 13, panel_x + 14, panel_y + 8);
    }
    if ((u32)g_battle_scene_context->field_01B0 >= 3) {
        if (COUNTDOWN[2] & 2)
            func_001F8DDC(image, 26, 5, 13, 13, panel_x + 27, panel_y + 8);
        else
            func_001F8DDC(image, 26, 20, 13, 13, panel_x + 27, panel_y + 8);
    }

    image = D_801D0748[3];
    LOAD_PAL(image_palette(image), 0x073FC000);
    func_001F8DDC(image, 0, 0, 15, 15, panel_x + 108, panel_y + 5);
    func_00209F74(panel_x + 38, panel_y + 20, left, top + 16, D_801D0760);
    image = battle_scene_get_cached_resource(0x3A3936);
    ticks = (u32)g_battle_scene_context->field_6080;
    if (ticks % 24 < 8) alpha = (ticks % 8) * 255 / 8;
    else if (ticks % 24 < 16) alpha = 255;
    else alpha = (8 - ticks % 8) * 255 / 8;

    PAIR(0xE7000000, 0);
    PAIR(0xFC119623, 0xFF2FFFFF);
    PAIR(0xE200001C, 0x00504240);
    LOAD_PAL(image_palette(image), 0x0703C000);
    if (g_battle_scene_context->field_608C) {
        PAIR(0xFA000000, 0xFFFFFFFF);
        if (g_battle_scene_context->field_608B == 0)
            func_001F8DDC(image, 0, 8, image->w, 8, (320 - image->w) / 2, 220 - left);
        else if (g_battle_scene_context->field_608B == 1)
            func_001F8DDC(image, 0, 16, image->w, 8, (320 - image->w) / 2, 220 - left);
    }
    if (g_battle_clash_descriptor.flags & 0x20) {
        PAIR(0xFA000000, 0xFFFFFF00 | alpha);
        func_001F8DDC(image, 0, 0, image->w, 8, (320 - image->w) / 2, 230 - left);
    }
}

void func_00201108(void)
{
    BattleRosterRecord *actor;
    s32 first_limit;
    WorkingRecord *entry;
    volatile WorkingRecord *record;
    WorkingRecord *first_record_end;
    WorkingRecord *second_record_end;
    s32 actor_index;

    *(SquadRecord *)(&g_battle_command_stream->field_82F) =
        g_squad_records[g_battle_side0_source.squad_index];
    *(SquadRecord *)(g_battle_command_stream->field_848) =
        g_squad_records[g_battle_side1_source.squad_index];

    record = (volatile WorkingRecord *)(&g_battle_command_stream->field_82F);
    first_record_end = (WorkingRecord *)(&g_battle_command_stream->field_830[4]);
    first_limit = 8;
    do {
        actor_index = 0;
        if (record->id != 0) {
            entry = (WorkingRecord *)record;
            do {
                actor = battle_roster_lookup_actor(actor_index);
                if (actor != 0 && battle_actor_is_side_zero(actor) != 0 &&
                    actor->member_index == entry->id) {
                    if (battle_actor_is_absent_or_has_flag_0(actor) != 0) {
                        entry->id = 0;
                    } else {
                        entry->value =
                            (s8)((u32)((first_limit - actor->formation_row) * 3) -
                                 ((u32)actor->formation_column - 2));
                        break;
                    }
                }
                actor_index++;
            } while (actor_index < 20);
            if (actor_index >= 20) {
                record->id = 0;
            }
        }
        record = (volatile WorkingRecord *)((s8 *)record + 1);
    } while ((u32)record < (u32)first_record_end);

    record = (volatile WorkingRecord *)(g_battle_command_stream->field_848);
    second_record_end = (WorkingRecord *)(&g_battle_command_stream->field_84D);
    do {
        actor_index = 0;
        if (record->id != 0) {
            entry = (WorkingRecord *)record;
            do {
                actor = battle_roster_lookup_actor(actor_index);
                if (actor != 0 && battle_actor_is_side_one(actor) != 0 &&
                    actor->member_index == entry->id) {
                    if (battle_actor_is_absent_or_has_flag_0(actor) != 0) {
                        entry->id = 0;
                    } else {
                        entry->value =
                            (s8)(actor->formation_row * 3 +
                                 actor->formation_column);
                        break;
                    }
                }
                actor_index++;
            } while (actor_index < 20);
            if (actor_index >= 20) {
                record->id = 0;
            }
        }
        record = (volatile WorkingRecord *)((s8 *)record + 1);
    } while ((u32)record < (u32)second_record_end);
}

static void func_002013D0(void)
{
    func_00201108();
    func_00209774(0, &g_battle_command_stream->field_82F, g_battle_side0_source.squad_index);
    func_00209774(1, g_battle_command_stream->field_848, g_battle_side1_source.squad_index);
}

/* Late initialization keeps KMC loading the named double. */
static const double D_801D0188 = 0.01;
