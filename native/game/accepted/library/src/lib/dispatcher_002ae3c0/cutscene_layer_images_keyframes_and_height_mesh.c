/*
 * Load and draw cutscene image layers and animate their transforms.
 * SceneKeyframe holds offsets, positions, angles and scales for 20 layers.
 * A separate mesh supplies heights for actor placement and motion.
 */
#include "common/types.h"
#include "game/battle_scene.h"
#include "game/boot_archive_record.h"
#include "game/boot_memory_copy.h"
#include "game/camera_f63_view.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_scene.h"
#include "game/descriptor_10_resource_header.h"
#include "game/dispatch_view.h"
#include "game/loader_scene.h"
#include "game/resource_arena.h"
#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"

typedef struct {
    float slope;
    float intercept;
    u8 modes[2];
    u8 pad[2];
} LineParameters;


typedef struct DispatchLink {
    u8 prefix[12];
    struct DispatchLink *next;
} DispatchLink;

typedef float Matrix[4][4];

typedef struct {
    DispatchMatrix matrix;
    float x, y, rotation_x, rotation_y, z, scale;
} LayerTransform;

typedef struct { s32 fields[4]; s16 kind, index; } DrawEntry;

typedef struct DrawObject { void (*draw)(struct DrawObject *object); } DrawObject;

typedef struct ImageRecord {
    Descriptor10ResourceHeader header;
    u32 field08;
    struct ImageRecord *next;
} ImageRecord;

typedef struct {
    s32 offset_x[20], offset_y[20], x[20], y[20], angle[20], scale[20];
} SceneKeyframe;

typedef struct {
    SceneKeyframe *frames;
    void *allocation;
    s32 durations[19];
    union {
        struct {
            s32 frame_ids[20];
            float offset_step[20][2];
        } values;
        s32 words[60];
    } sequence;
    float position_step[20][2], angle_step[20], scale_step[20];
    s32 remaining, index, last;
} SceneAnimation;

typedef struct {
    s32 matrix[4][4];
    float x, y, offset_x, offset_y, angle, scale;
} SceneTransform;

typedef struct { short x, y, z; } Vertex;

typedef struct { unsigned short corner[3]; } Triangle;

typedef struct {
    unsigned short count;
    Triangle *triangles;
    Vertex *vertices;
    float (*planes)[4];
} Mesh;

typedef double f64;

extern float D_8022A798;
extern float D_8022A79C;
extern float D_8022A7A0;
extern float D_8022A78C;
extern float D_8022A790;
extern float D_8022A794;
extern DispatchView D_8022A778;
extern float D_801D0710;
extern float D_801D0720;
extern float D_801D072C;
extern float D_801D0704;
extern float D_801D0730;
extern float D_801D083C;
extern float D_801D0700;
extern u8 D_8018FC19;
extern const double D_80243C60;
extern const double D_80243C68;
extern const double D_80243C70;
extern u8 D_8022A997;
extern float D_801D06FC;
extern s32 D_8022AA90[][2];
extern s32 D_8022AAE0[][2];
extern s32 D_8022A9F0[][2];
extern u16 D_80220E70[];
extern ResourceArchiveTemplate D_80243C78;
extern void *D_8018FC14;
extern u8 D_80197178[];

void *resource_alloc(u32 bytes);
void *resource_free(void *ptr);
void bzero(void *memory, s32 bytes);
void guMtxIdent(u8 *e);
float __builtin_sqrtf(float value);
double tan(double radians);
void func_00022e90(Matrix, float, float, float);
void guTranslateF(Matrix, float, float, float);
void guScaleF(Matrix, float, float, float);
void guMtxCatF(Matrix, Matrix, Matrix);
void guMtxF2L(Matrix, void *);
void guTranslate(void *matrix, float x, float y, float z);
void guScale(void *matrix, float x, float y, float z);
void func_0029B87C(u8 *actor);
void func_00028740(void *left, void *right, void *result);
void func_0029A930(s16 layer, u8 front);
void func_002B616C(s32 layer);
s32 func_002B2868(u8 *image);
u32 func_00201E38(int format, u32 width);
u32 resource_read_header_size(u32 handle);
void *resource_dma_read(void *dst, u32 handle);
u32 func_0000ABE0(const u8 *buffer);
unsigned int boot_lzss_decompress(unsigned char *, const unsigned char *);
void *resource_load_decompressed(u32 key);
void func_001FAC5C(void *a, void *b, u8 *img, u8 c, s32 d, s32 e);
double __builtin_fsqrt(double value);

static s32 func_002B118C(void);
static void func_002B15E4(u8 *o, s32 b, s32 c);
static void func_002B16E4(u8 *o);

void func_002AF470(s16 x1, s16 y1, s16 x2, s16 y2, s32 mode0, s32 mode1)
{
    LineParameters *line;
    float dx, dy;
    u16 first_mode = mode0;
    u16 second_mode = mode1;

    if (g_cutscene_scene_manager->field_19B4 == 0) {
        g_cutscene_scene_manager->field_19B4 = resource_alloc(sizeof(LineParameters));
    }
    line = (LineParameters *)g_cutscene_scene_manager->field_19B4;
    line->modes[0] = first_mode;
    line->modes[1] = second_mode;
    dy = y2 - y1;
    dx = x2 - x1;
    if (dy == 0.0f) {
        line->slope = y1;
        line->intercept = 0.0f;
    } else if (dx == 0.0f) {
        line->slope = 0.0f;
        line->intercept = x1;
    } else {
        float slope = dy / dx;
        line->slope = slope;
        line->intercept = -(slope * x1) + y1;
    }
}

void func_002AF5C4(void)
{
    resource_free(g_cutscene_scene_manager->field_19B4);
    g_cutscene_scene_manager->field_19B4 = 0;
}

void func_002AF5F4(void)
{
    f32 *c = (f32 *)g_cutscene_scene_manager->field_19B4;
    s32 i;
    if (c != 0) {
        for (i = 0; i < 28; i++) {
            if (g_cutscene_scene_manager->actors[i] != 0) {
                struct BodyActor *u = g_cutscene_scene_manager->actors[i];
                f32 a;
                f32 b;
                if (c[1] == 0.0f) {
                    a = c[0];
                    b = u->x;
                } else if (c[0] == 0.0f) {
                    a = c[1];
                    b = u->z;
                } else {
                    a = c[0] * u->x + c[1];
                    b = u->z;
                }
                if (a < b) {
                    ((u8 *)u)[0x13E] = ((u8 *)c)[8];
                } else {
                    ((u8 *)u)[0x13E] = ((u8 *)c)[9];
                }
            }
        }
    }
}

void func_002AF6C0(void *source)
{
    s32 *input = source;
    float scaled[7];
    s32 index;

    for (index = 0; index < 7; index++) {
        scaled[index] = input[index] / 1000.0f;
    }
    D_8022A798 = scaled[0];
    D_8022A79C = scaled[1];
    D_8022A7A0 = scaled[2];
    D_8022A78C = scaled[3];
    D_8022A790 = scaled[4];
    D_8022A794 = scaled[5];
    D_8022A778.fovy = scaled[6];
    D_801D0710 = scaled[6];
    D_801D0720 = scaled[3];
    D_801D072C = scaled[4];
    D_801D0704 = scaled[5];
    D_801D0730 = scaled[0];
    D_801D083C = scaled[1];
    D_801D0700 = scaled[2];
}

void func_002AF78C(void)
{
    u8 *b;
    s16 i;
    if (D_8018FC19 == 0) {
        f32 one = 1.0f;
        u8 *buf;
        b = resource_alloc(0x6E0);
        g_cutscene_scene_manager->field_1C54 = b;
        buf = b;
        bzero(buf, 0x6E0);
        for (i = 0; i < 20; i++) {
            CutsceneSceneManager *s = g_cutscene_scene_manager;
            u8 *e;
            (&s->field_1C54)[i] = e = buf + i * 0x58;
            ((LayerTransform *)e)->scale = one;
            guMtxIdent((u8 *)(&g_cutscene_scene_manager->field_1C54)[i]);
        }
    }
}

void func_002AF854(void)
{
    if (D_8018FC19 == 0) {
        resource_free(g_cutscene_scene_manager->field_1C54);
    }
}

void func_002AF884(u8 *o)
{
    void *list[64];
    DispatchLink *p = (DispatchLink *)(o + 8);
    s32 n;
    s32 i;
    if (o != 0) {
        if (o[0] == 'B' && o[1] == '5') {
            n = 0;
            while (p->next != 0) {
                list[n++] = p->next;
                p = p->next;
            }
            for (i = 0; i < n; i++) {
                resource_free(list[i]);
            }
        }
        resource_free(o);
    }
}

static __inline__ void release_record(u8 *record)
{
    DispatchLink *pending[64];
    DispatchLink *node = (DispatchLink *)(record + 8);
    s32 count, index;
    if (record != 0) {
        if (record[0] == 'B' && record[1] == '5') {
            count = 0;

            while (node->next != 0) {
                pending[count++] = node->next;
                node = node->next;
            }
            for (index = 0; index < count; index++) {
                resource_free(pending[index]);
            }
        }
        resource_free(record);
    }
}

void func_002AF93C(void)
{
    u32 slot;
    for (slot = 0; slot < 20; slot++) {
        u8 *record = (u8 *)g_cutscene_scene_manager->field_1C04[slot];
        if (record) {
            if (record[0] != '7' || record[1] != '4') {
                release_record((u8 *)g_cutscene_scene_manager->field_1C04[slot]);
            }
        }
    }
}

void func_002AFA68(void)
{
    Matrix transform, adjustment;
    float tangent, dx, dy, dz;
    s32 index;
    tangent = D_8022A720.fovy;
    tangent *= D_80243C60;
    tangent /= D_80243C68;
    tangent = tan(tangent);
    dx = D_8022A720.eye[0] - D_8022A720.at[0];
    dy = D_8022A720.eye[1] - D_8022A720.at[1];
    dz = D_8022A720.eye[2] - D_8022A720.at[2];
    if ((dx != 0.0f) | (dy != 0.0f)) {
        dz = dz * dz + dy * dy + dx * dx;
        dz = __builtin_sqrtf(dz);
    }
    tangent *= dz;
    dy = tangent / D_80243C70;
    for (index = 0; index < D_8022A997 + 1; index++) {
        u8 *record = (u8 *)(&g_cutscene_scene_manager->field_1C54)[index];
        func_00022e90(transform, *(float *)(record + 0x48), *(float *)(record + 0x4C), 0.0f);
        guTranslateF(adjustment, *(float *)(record + 0x40), *(float *)(record + 0x44), *(float *)(record + 0x50));
        guMtxCatF(transform, adjustment, transform);
        guScaleF(adjustment, dy, dy, dy);
        guMtxCatF(transform, adjustment, transform);
        guMtxF2L(transform, record);
    }
}

#define ACTOR(i) ((DispatchActor *)g_cutscene_scene_manager->actors[i])
#define ENTRY(i) (((DrawEntry *)&g_cutscene_scene_manager->field_0248[0x38])[i])
#define FINISH_DRAW() { COMBAT_DRAW_PAIR(0xE7000000, 0); COMBAT_DRAW_PAIR(0xD8380002, 64); }

void func_002AFC68(u8 layer, s32 count)
{
    s32 index;
    u8 previous = 255;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022AA90);
    for (index = 0; index < count; index++) {
        DrawEntry *entry = &ENTRY(index);
        if (entry->kind == 1) {
            DispatchActor *actor = ACTOR(entry->index);
            if (actor->flags < 2 && ((u8 *)actor)[0x13E] == layer) {
                memcpy_aligned(D_801969B0, &actor->transforms[0], sizeof(DispatchMatrix));
                COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
                actor->draw(actor, 255, 1);
                FINISH_DRAW();
            }
        }
    }
    for (index = 0; index < count; index++) {
        DrawEntry *entry = &ENTRY(index);
        if (entry->kind == 0) {
            DrawObject *object = ((DrawObject **)g_battle_scene_context->field_52C0)[entry->index];
            if ((u8)g_cutscene_scene_manager->layer_1CB0 == layer) {
                if (previous != 0) {
                    LayerTransform *record = (LayerTransform *)g_cutscene_scene_manager->field_1CA0;
                    float scale;
                    previous = 1;
                    dispatch_emit_view(&D_8022A778);
                    scale = D_801D06FC * record->scale;
                    guScale(D_801969B0, scale, scale, scale);
                    COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
                    guTranslate(D_801969B0, record->x, 0.0f, record->y);
                    COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801969B0++);
                }
                object->draw(object);
                FINISH_DRAW();
            }
        } else {
            DispatchActor *actor = ACTOR(entry->index);
            u8 *bytes = (u8 *)actor;
            if (!(actor->flags & 1) && bytes[0x13E] == layer) {
                if (previous != 2) {
                    previous = 2;
                    dispatch_emit_view(&D_8022A720);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xE3000F00, 0);
                }
                COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022AAE0);
                COMBAT_DRAW_PAIR(0xFB000000, 1);
                memcpy_aligned(D_801969B0, &actor->transforms[2], sizeof(DispatchMatrix));
                COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
                COMBAT_DRAW_PAIR(0xFA000000, ((u32)bytes[0x142] << 24) | (bytes[0x143] << 16) | (bytes[0x144] << 8) | 255);
                func_0029BBD8(bytes);
                func_0029B87C(bytes);
                actor->draw(actor, 255, 0);
                FINISH_DRAW();
            }
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    dispatch_emit_view(&D_8022A720);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000F00, 0);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
}

#define LAYERS ((LayerTransform **)&g_cutscene_scene_manager->field_1C54)
#define IMAGES ((u8 **)g_cutscene_scene_manager->field_1C04)
#define COLORS ((u8 **)g_cutscene_scene_manager->field_1BB4)
#define PRIMITIVE(r,g,b) (((u32)(r) << 24) | ((g) << 16) | ((b) << 8) | 255)

void func_002B04FC(s32 layer, s32 count)
{
    DispatchMatrix scale;
    LayerTransform *transform = LAYERS[layer];
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A9F0);
    guScale(&scale, transform->scale, transform->scale, transform->scale);
    func_00028740(transform, &scale, D_801969B0);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
    if (LAYERS[layer]->rotation_x != 0.0f || LAYERS[layer]->rotation_y != 0.0f) {
        COMBAT_DRAW_PAIR(0xD9FFFBFF, 0);
    }
    if (IMAGES[layer] != 0) {
        if (COLORS[layer] == 0) {
            COMBAT_DRAW_PAIR(0xFA000000, PRIMITIVE((u8)D_80220E70[0], (u8)D_80220E70[1], (u8)D_80220E70[2]));
        } else {
            COMBAT_DRAW_PAIR(0xFA000000, PRIMITIVE(COLORS[layer][4], COLORS[layer][5], COLORS[layer][6]));
        }
        if (layer == 0) {
            func_002B16E4(IMAGES[0]);
        } else if (IMAGES[layer][0] == '7' && IMAGES[layer][1] == '4') {
            func_002B2868(IMAGES[layer]);
        } else {
            func_002B15E4(IMAGES[layer], 0, 0);
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (LAYERS[layer]->rotation_x != 0.0f || LAYERS[layer]->rotation_y != 0.0f) {
        COMBAT_DRAW_PAIR(0xD9FFFFFF, 0x400);
    }
    func_0029A930(layer, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
    func_002AFC68(layer, count);
    func_00028740(transform, &scale, D_801969B0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
    func_002B616C(layer);
}

/* Keep the width loads in each format branch for the retail call schedule. */
static __inline__ s32 measure_record(u8 type, ImageRecord *item)
{
    s32 payload;
    if (type & 1) {
        payload = (int)func_00201E38(2, item->header.width) * item->header.height;
    } else if ((type & 3) == 3) {
        payload = (int)func_00201E38(3, item->header.width) * item->header.height;
    } else {
        payload = (int)(func_00201E38(2, item->header.width) +
                      func_00201E38(1, item->header.width)) * item->header.height;
    }
    return payload;
}

static void *func_002B0884(void *input)
{
    Descriptor10ResourceHeader *header = input;
    ImageRecord *record, **link;
    int payload = 0, bytes;
    unsigned int index;
    void *copy;

    if (*(u16 *)header == 0x4235) {
        record = (ImageRecord *)(header + 1);
        if (header->field_02 & 4) {
            ResourceArchiveInput archive = D_80243C78.input;
            ResourceArchiveRequest request = D_80243C78.request;
            archive.buffer = (u8 *)(record + 1);
            archive.size = record->field08;
            boot_resource_archive_load_many(&archive, &request, 1);
            copy = request.buffer;
        } else {
            payload = measure_record(header->field_02, record);
            bytes = payload + 24;
            copy = resource_alloc(bytes);
            memcpy_aligned(copy, header, bytes);
        }
        link = &((ImageRecord *)((u8 *)copy + 8))->next;
        *link = 0;
        for (index = 1; index < header->flags; index++) {
            if (header->field_02 & 4) {
                ResourceArchiveInput archive = D_80243C78.input;
                ResourceArchiveRequest request = D_80243C78.request;
                record = (ImageRecord *)((u8 *)record + (record->field08 + 16));
                archive.buffer = (u8 *)(record + 1);
                archive.size = record->field08;
                boot_resource_archive_load_many(&archive, &request, 1);
                *link = (ImageRecord *)request.buffer;
            } else {
                record = (ImageRecord *)((u8 *)record + (payload + 16));
                payload = measure_record(header->field_02, record);
                bytes = payload + 16;
                *link = resource_alloc(bytes);
                memcpy_aligned(*link, record, bytes);
            }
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

void *func_002B0BDC(s32 id)
{
    s32 size = resource_read_header_size(id);
    u8 *raw;
    void *out;
    u8 *p;
    if (size != 0) {
        raw = resource_alloc_tree_scan(size);
        resource_dma_read(raw, id);
        p = raw;
        if (raw[2] == '-' && raw[3] == 'l' && raw[4] == 'h') {
            ResourceArchiveInput arc = D_80243C78.input;
            ResourceArchiveRequest req = D_80243C78.request;
            arc.buffer = raw;
            arc.size = size;
            boot_resource_archive_load_many(&arc, &req, 1);
            out = req.buffer;
        } else {
            if (*(u16 *)p == 0x4235) {
                u8 f = p[2];
                out = p;
                if (f & 4) {
                    goto done;
                }
                if (!(f & 2)) {
                    goto done;
                }
            }
            out = resource_alloc_tree_scan(func_0000ABE0(raw));
            boot_lzss_decompress(out, raw);
        }
        resource_free(raw);
    done:
        out = func_002B0884(out);
    } else {
        out = 0;
    }
    return out;
}

s16 func_002B0D30(s32 selector, s32 count_override)
{
    s32 *group_table;
    s32 packed_size;
    s32 *group;
    s16 member_index;

    group_table = resource_alloc_tree_scan(resource_read_header_size(0x016B3D18));
    resource_dma_read(group_table, 0x016B3D18);

    selector *= 4;
    selector += (s32)group_table;
    packed_size = (s32)resource_read_header_size(*(s32 *)selector);
    group = resource_alloc_tree_scan(packed_size);
    packed_size /= 4;
    resource_dma_read(group, *(s32 *)selector);
    resource_free(group_table);

    if (count_override != 0) {
        packed_size = count_override;
    }

    member_index = 0;
    if (packed_size > 0) {
        do {
            void *preloaded;
            CutsceneSceneManager *slot_scene;

            preloaded = D_8018FC14;
            if ((preloaded != 0) & (member_index == 0)) {
                slot_scene = (CutsceneSceneManager *)((member_index * 4) +
                                                      (s32)g_cutscene_scene_manager);
                D_8018FC14 = 0;
                slot_scene->field_1C04[0] = preloaded;
            } else {
                g_cutscene_scene_manager->field_1C04[member_index] =
                    func_002B0BDC(group[member_index]);
            }
            member_index++;
            D_8022A997++;
        } while (member_index < packed_size);
    }

    resource_free(group);
    return (s16)packed_size;
}

void func_002B0E8C(s32 slot, s32 index, s32 group)
{
    u8 *record = (u8 *)g_cutscene_scene_manager->field_1C04[slot];
    DispatchLink *node = (DispatchLink *)(record + 8);
    u32 *keys = 0;

    if (record) {
        if (record[0] == 'B' && record[1] == '5') {
            DispatchLink *pending[64];
            s32 count = 0;
            s32 index;

            while (node->next != 0) {
                pending[count++] = node->next;
                node = node->next;
            }
            for (index = 0; index < count; index++) {
                resource_free(pending[index]);
            }
        }
        resource_free(record);
    }
    if (index == -1) {
        g_cutscene_scene_manager->field_1C04[slot] = 0;
        resource_free(keys);
    } else {
        u32 *directory = resource_dma_read(0, 0x016B3D18);
        u32 key;
        keys = resource_dma_read(0, directory[group]);
        resource_free(directory);
        key = keys[index];
        resource_free(keys);
        g_cutscene_scene_manager->field_1C04[slot] = func_002B0BDC(key);
    }
}

int func_002B1014(void)
{
    return g_cutscene_scene_manager->field_1B38[30] == 0;
}

static __inline__ s32 *read_animation(s32 resource)
{
    u32 *directory;
    s32 *data;
    directory = resource_dma_read(0, 0x019A63EC);
    if (resource_read_header_size(directory[resource]) == 0) {
        return 0;
    } else {
        data = resource_load_decompressed(directory[resource]);
        resource_free(directory);
    }
    return data;
}

s32 func_002B1028(s32 resource, s32 sequence, s32 duration)
{
    SceneAnimation *animation;
    s32 *data;
    s32 index;

    if (g_cutscene_scene_manager->field_1B38[30]) {
        resource_free(((SceneAnimation *)g_cutscene_scene_manager->field_1B38[30])->allocation);
        resource_free(g_cutscene_scene_manager->field_1B38[30]);
    }
    animation = g_cutscene_scene_manager->field_1B38[30] = resource_alloc(sizeof(*animation));
    data = read_animation(resource);
    animation->allocation = data;
    {
        s32 frame_count = *data;
        data += 2;
        animation->frames = (SceneKeyframe *)data;
        data += frame_count * (sizeof(SceneKeyframe) / sizeof(*data));
    }
    index = 0;
    while (1) {
        if (index == sequence) break;
        index += *data++ == -1;
    }
    for (index = 0; index < 20; index++) {
        animation->sequence.values.frame_ids[index] = *data++;
        if (*data == -1) break;
        ((s32 *)((u8 *)animation + 8))[index] = duration;
        data++;
    }
    animation->last = index;
    animation->index = 0;
    func_002B118C();
    return 0;
}

static s32 func_002B118C(void)
{
    SceneAnimation *animation = (SceneAnimation *)g_cutscene_scene_manager->field_1B38[30];
    s32 index = animation->index, last = animation->last;
    SceneKeyframe *current = &animation->frames[animation->sequence.values.frame_ids[index]];
    /* Retail reads one word ahead even at the last keyframe. At index 19
       that word overlaps the first delta. Only a continuing sequence uses
       the computed address as a frame pointer. */
    u32 next_address = (u32)animation->frames +
                       animation->sequence.words[index + 1] * sizeof(SceneKeyframe);
    SceneKeyframe *next;
    s32 i, duration;

    for (i = 0; i < 20; i++) {
        SceneTransform *transform = (SceneTransform *)(&g_cutscene_scene_manager->field_1C54)[i];
        transform->offset_x = current->offset_x[i] / 1000.0f;
        transform->offset_y = current->offset_y[i] / 1000.0f;
        transform->x = current->x[i] / 1000.0f;
        transform->y = current->y[i] / 1000.0f;
        transform->angle = current->angle[i] / 1000.0f;
        transform->scale = current->scale[i] / 1000.0f;
    }
    if (last == index) {
        resource_free(animation->allocation);
        resource_free(animation);
        g_cutscene_scene_manager->field_1B38[30] = 0;
        return -1;
    }

    next = (SceneKeyframe *)next_address;
    animation->remaining = animation->durations[index];
    duration = animation->remaining;
    for (i = 0; i < 20; i++) {
        animation->sequence.values.offset_step[i][0] = (next->offset_x[i] - current->offset_x[i]) / duration;
        animation->sequence.values.offset_step[i][1] = (next->offset_y[i] - current->offset_y[i]) / duration;
        animation->position_step[i][0] = (next->x[i] - current->x[i]) / duration;
        animation->position_step[i][1] = (next->y[i] - current->y[i]) / duration;
        animation->angle_step[i] = (next->angle[i] - current->angle[i]) / duration;
        animation->scale_step[i] = (next->scale[i] - current->scale[i]) / duration;
    }
    for (i = 0; i < 20; i++) {
        animation->sequence.values.offset_step[i][0] /= 1000.0f;
        animation->sequence.values.offset_step[i][1] /= 1000.0f;
        animation->position_step[i][0] /= 1000.0f;
        animation->position_step[i][1] /= 1000.0f;
        animation->angle_step[i] /= 1000.0f;
        animation->scale_step[i] /= 1000.0f;
    }
    animation->index++;
    return 0;
}

void func_002B151C(void)
{
    CutsceneSceneManager *scene = g_cutscene_scene_manager;
    SceneAnimation *animation = scene->field_1B38[30];
    s32 i;
    if (animation != 0) {
        for (i = 0; i < 20; i++) {
            SceneTransform *transform = (&scene->field_1C54)[i];
            transform->offset_x += animation->sequence.values.offset_step[i][0];
            transform->offset_y += animation->sequence.values.offset_step[i][1];
            transform->x += animation->position_step[i][0];
            transform->y += animation->position_step[i][1];
            transform->angle += animation->angle_step[i];
            transform->scale += animation->scale_step[i];
        }
        if (--animation->remaining == 0) {
            func_002B118C();
        }
    }
}

static void func_002B15E4(u8 *o, s32 b, s32 c)
{
    CombatDrawCommand *g;
    g = g_display_list_cursor++;
    g->first = 0xE7000000;
    g->second = 0;
    if ((o[2] & 3) != 3) {
        g = g_display_list_cursor++;
        g->first = 0xE7000000;
        g->second = 0;
        g = g_display_list_cursor++;
        g->first = 0xE3000A01;
        g->second = 0x100000;
        g = g_display_list_cursor++;
        g->first = 0xE7000000;
        g->second = 0;
        g = g_display_list_cursor++;
        g->first = 0xE200001C;
        g->second = 0x0C184240;
        g = g_display_list_cursor++;
        g->first = 0xFC21FFFF;
        g->second = 0xFFFFF238;
    }
    func_001FAC5C(D_80197178, &g_display_list_cursor, o, 1, b, c);
}

static void func_002B16E4(u8 *o)
{
    CombatDrawCommand *g;
    g = g_display_list_cursor++;
    g->first = 0xE7000000;
    g->second = 0;
    g = g_display_list_cursor++;
    g->first = 0xD7000002;
    g->second = 0x80008000;
    g = g_display_list_cursor++;
    g->first = 0xE7000000;
    g->second = 0;
    g = g_display_list_cursor++;
    g->first = 0xE7000000;
    g->second = 0;
    g = g_display_list_cursor++;
    g->first = 0xE3000A01;
    g->second = 0;
    g = g_display_list_cursor++;
    g->first = 0xE7000000;
    g->second = 0;
    g = g_display_list_cursor++;
    g->first = 0xE200001C;
    g->second = 0x0F0A4000;
    g = g_display_list_cursor++;
    g->first = 0xFC11FE23;
    g->second = 0xFFFFF3F9;
    func_001FAC5C(D_80197178, &g_display_list_cursor, o, 0, 0, 0);
}

void func_002B17FC(u16 *a, u16 *b, u16 *c, float *plane)
{
    float nx = a[1] * (b[2] - c[2]) + b[1] * (c[2] - a[2]) + c[1] * (a[2] - b[2]);
    float ny = a[2] * (b[0] - c[0]) + b[2] * (c[0] - a[0]) + c[2] * (a[0] - b[0]);
    float nz = a[0] * (b[1] - c[1]) + b[0] * (c[1] - a[1]) + c[0] * (a[1] - b[1]);
    float length = __builtin_fsqrt(nx * nx + ny * ny + nz * nz);
    float distance;

    if (length != 0.0f) {
        nx /= length;
        ny /= length;
        nz /= length;
    }
    distance = nx * a[0] + ny * a[1] + nz * a[2];
    if (distance != 0.0f) distance = -distance;
    plane[0] = nx;
    plane[1] = ny;
    plane[2] = nz;
    plane[3] = distance;
}

void func_002B19D8(s32 slot)
{
    s32 *coordinates = resource_alloc_tree_scan(resource_read_header_size(0x01890AFE));
    u8 *packed;
    u32 *header;
    Mesh *mesh;
    u32 index = 0;

    resource_dma_read(coordinates, 0x01890AFE);
    packed = resource_alloc_tree_scan(resource_read_header_size(coordinates[slot]));
    resource_dma_read(packed, coordinates[slot]);
    resource_free(coordinates);
    header = resource_alloc_tree_scan(func_0000ABE0(packed));
    boot_lzss_decompress((u8 *)header, packed);
    resource_free(packed);
    g_cutscene_scene_manager->field_0010 = (u32)resource_alloc(sizeof(*mesh));
    mesh = (Mesh *)g_cutscene_scene_manager->field_0010;
    mesh->count = header[3];
    mesh->vertices = resource_alloc(header[2] * 6);
    coordinates = (s32 *)(header + 4);

    for (; index < header[2]; index++) {
        mesh->vertices[index].z = *coordinates++;
        mesh->vertices[index].y = *coordinates++;
        mesh->vertices[index].x = *coordinates++;
    }
    mesh->triangles = resource_alloc(header[3] * 6);
    packed = (u8 *)header + (header[2] * 12 + 16);
    for (index = 0; index < header[3]; index++) {
        mesh->triangles[index].corner[0] = *packed++ - 1;
        mesh->triangles[index].corner[1] = *packed++ - 1;
        mesh->triangles[index].corner[2] = *packed++ - 1;
    }
    mesh->planes = resource_alloc(header[3] * 16);
    for (index = 0; index < header[3]; index++) {
        s16 *triplet = (s16 *)(index * 6 + (u32)mesh->vertices);
        func_002B17FC(mesh->triangles[triplet[0]].corner, mesh->triangles[triplet[1]].corner,
                      mesh->triangles[triplet[2]].corner, mesh->planes[index]);
    }
    resource_free(header);
}

static int func_002B1C64(short x, short z)
{
    float dx[4], dz[4];
    float best = 999999.0f;
    Mesh *mesh = (Mesh *)g_cutscene_scene_manager->field_0010;
    unsigned int match = mesh->count;
    unsigned int i, j;
    for (i = 0; i < mesh->count; i++) {
        Triangle *triangle = (Triangle *)(i * sizeof(Triangle) + (unsigned int)mesh->triangles);
        Vertex *vertices = mesh->vertices;
        Vertex *a = &vertices[triangle->corner[0]];
        Vertex *b = &vertices[triangle->corner[1]];
        Vertex *c = &vertices[triangle->corner[2]];
        short min_x, max_x, min_z, max_z;
        float distance;
        min_x = a->x;
        if (b->x < min_x) min_x = b->x;
        if (c->x < min_x) min_x = c->x;
        if (x < min_x) continue;
        max_x = a->x;
        if (b->x > max_x) max_x = b->x;
        if (c->x > max_x) max_x = c->x;
        if (x > max_x) continue;
        min_z = a->z;
        if (b->z < min_z) min_z = b->z;
        if (c->z < min_z) min_z = c->z;
        if (z < min_z) continue;
        max_z = a->z;
        if (b->z > max_z) max_z = b->z;
        if (c->z > max_z) max_z = c->z;
        if (z > max_z) continue;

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

f32 func_002B1F78(f32 x, f32 z)
{
    f32 r = 0.0f;
    Mesh *m = (Mesh *)g_cutscene_scene_manager->field_0010;
    if (m != 0) {
        s32 k = func_002B1C64((s16)x, (s16)z);
        if (k != m->count) {
            f32 *p = m->planes[k];
            f64 nn = p[0] * p[0] + p[1] * p[1] + p[2] * p[2];
            f64 d = p[0] * x + p[2] * z + p[3];
            if (d != 0.0) {
                f32 px = -d * p[0] / nn;
                f32 py = -d * p[1] / nn;
                f32 pz = -d * p[2] / nn;
                if (py != 0.0f) {
                    r = (px * px + pz * pz) / py + py;
                }
            }
        }
    }
    return r;
}

void func_002B20C4(s32 i, s32 v)
{
    s32 end = i + 1;
    if (i == -1) {
        i = 0;
        end = 28;
    }
    for (; i < end; i++) {
        u8 *u = (u8 *)g_cutscene_scene_manager->actors[i];
        if (u != 0) {
            u[0x145] = (u[0x145] & 0xFE) + v;
        }
    }
}

void func_002B2118(void)
{
    void **group = (void **)g_cutscene_scene_manager->field_0010;

    if (group != 0) {
        resource_free(group[1]);
        resource_free(group[2]);
        resource_free(group[3]);
        resource_free(group);
    }
}
