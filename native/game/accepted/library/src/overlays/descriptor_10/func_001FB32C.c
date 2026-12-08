#include "game/battle_scene_units.h"
#include "game/boot_archive_record.h"
#include "game/battle_scene_steps.h"
#include "game/battle_roster_types.h"
#include "game/resource_arena.h"

typedef struct { s16 x, y, z; } Point;
typedef struct { u16 a, b, c; } Triangle;
typedef struct { double a, b, c, d; } Plane;
typedef struct { u32 unused[2], pointCount, triangleCount; s32 coordinates[0]; } Mesh;
typedef struct {
    u8 *sprite;
    u8 pad04[0x2C];
    u8 *secondSprite;
    u8 pad34[0x2C];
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
/* Interior symbols for the point and triangle pointers in D_801D0770. */
extern Point *D_801D07E8;
extern Triangle *D_801D07EC;
extern Scene D_801D0770;
#define scene D_801D0770
extern u8 *D_80197774;
extern int D_801CEAB0;
extern ResourceArchiveTemplate D_801D0178;
extern const double D_801D0188;
extern void *resource_alloc(u32);
extern void *resource_free(void *);
extern u32 resource_read_header_size(u32);
extern void *resource_dma_read(void *, u32);
extern u32 func_8007A7E0(const u8 *);
extern u32 boot_lzss_decompress(u8 *, const u8 *);
extern void *func_001FAF0C(void *);
extern void func_001FB1E4(int *);
extern void func_00205988(int, int);
extern void func_002073CC(int, int);
extern void memset_00023780(void *, int);
extern s16 func_00201908(int, int, s16 *);
extern s16 func_002019F4(int, int, s16 *);
extern void func_001F0F6C(void *);
extern void func_001FFAD0(void);
extern float func_001FF7EC(s16, s16);
extern int func_001F70CC(u8 *);
extern int rand(void);
extern double __builtin_fsqrt(double);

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

#define HALF(p, off) (*(s16 *)((u8 *)(p) + (off)))
#define WORD(p, off) (*(int *)((u8 *)(p) + (off)))
#define PTR(p, off) (*(void **)((p) + (off)))
#define SELECTOR(p, off) ((Func001F0E64Record *)((p) + (off)))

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
    u8 *packed, *index, *child;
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
        WORD(scene.objects[entryIndex].primary_children[0], 0x18) = 0;
    }
    resource_free(scene.objects);
    for (entryIndex = 0; entryIndex < scene.unitCount; entryIndex++) {
        func_00205988(scene.units[entryIndex].pose.field_00, scene.units[entryIndex].variant);
    }
    resource_free(scene.units);
    memset_00023780(&scene, sizeof(scene));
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
                scene.sprite = resource_alloc(func_8007A7E0(packed));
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
            scene.secondSprite = resource_alloc(func_8007A7E0(packed));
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
        mesh = resource_alloc_tree_scan(func_8007A7E0(packed));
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
                scene.triangles[i].a = *index++ - 1;
                scene.triangles[i].b = *index++ - 1;
                scene.triangles[i].c = *index++ - 1;
            }
            /* Compute the normalized plane for each indexed triangle. */
            scene.planes = resource_alloc(mesh->triangleCount * sizeof(Plane));
            for (i = 0; i < mesh->triangleCount; i++) {
                double a, b, c, d, length;
                Triangle *t = (Triangle *)(i * sizeof(Triangle) + (u32)D_801D07EC);
                Plane *plane = (Plane *)(i * sizeof(Plane) + (u32)scene.planes);
                Point *pa = &D_801D07E8[t->a];
                Point *pb = &D_801D07E8[t->b];
                Point *pc = &D_801D07E8[t->c];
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
                plane->a = a;
                plane->b = b;
                plane->c = c;
                plane->d = d;
            }
        }
        resource_free(mesh);
    }

    scene.unitCount = 0;
    slot = 0;
    while (func_00201908(D_801CEAB0, slot++, unitRow) != -1)
        scene.unitCount += (u16)unitRow[7];
    source = 0;
    slot = 0;
    scene.units = resource_alloc(scene.unitCount * sizeof(*scene.units));
    memset_00023780(scene.units, scene.unitCount * sizeof(*scene.units));
    for (; (kind = func_00201908(D_801CEAB0, source, unitRow)) != -1; source++) {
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
    while (func_002019F4(D_801CEAB0, objectSlot++, objectRow) != -1)
        scene.objectCount += (u16)objectRow[11];
    scene.effects = resource_alloc(scene.objectCount * 0xC0);
    memset_00023780(scene.effects, scene.objectCount * 0xC0);
    scene.objects = resource_alloc(scene.objectCount * sizeof(*scene.objects));
    memset_00023780(scene.objects, scene.objectCount * sizeof(*scene.objects));
    objectSlot = 0;
    for (objectIndex = 0; (kind = func_002019F4(D_801CEAB0, objectIndex, objectRow)) != -1; objectIndex++) {
        if (kind == -2) {
            for (objectRepeat = 0; objectRepeat < (u16)objectRow[11]; objectRepeat++, objectSlot++) {
                obj = scene.objects;
                obj += objectSlot;
                obj->primary_class_id.word = 0x100;
                obj->body_resource_key = (u16)objectRow[0];
                obj->secondary_class_id.word = (u16)objectRow[1];
                HALF(obj, 0x24) = objectRow[12];
                HALF(obj, 0x26) = objectRow[13];
                HALF(obj, 0x28) = objectRow[14];
                HALF(obj, 0x2A) = objectRow[15];
                HALF(obj, 0x2C) = objectRow[16];
                HALF(obj, 0x2E) = objectRow[17];
                HALF(obj, 0x36) = objectRow[2];
                HALF(obj, 0x38) = objectRow[9] + 1;
                HALF(obj, 0x3A) = objectRow[10];
                obj->world_x = HALF(obj, 0x24) + rand() % (HALF(obj, 0x2A) - HALF(obj, 0x24));
                obj->world_z = HALF(obj, 0x26) + rand() % (HALF(obj, 0x28) - HALF(obj, 0x26));
                (*(s32 *)obj->world_y_bytes) = HALF(obj, 0x2E) + rand() % (HALF(obj, 0x2C) - HALF(obj, 0x2E));
                child = func_0020F1FC((EffectPosition *)(scene.effects + objectSlot * 0xC0), obj->body_resource_key,
                                      obj->world_x, (*(s32 *)obj->world_y_bytes), obj->world_z);
                obj->primary_children[0] = child;
                PTR(child, 0x40) = obj;
                HALF(child, 0x34) = 255;
                ((u8 *)obj)[0xAB] = 255;
                *(int (**)(u8 *))child = func_001F70CC;
                WORD(child, 0x44) = obj->body_resource_key;
                child[0x14] = 2;
                PTR(child, 0x90) = child;
                WORD(child, 0x94) = 16;
                func_001F0F6C(child);
                func_002073CC(obj->body_resource_key, obj->secondary_class_id.word);
                func_001F0E64(SELECTOR(child, 0x44),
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
            child = func_0020F1FC((EffectPosition *)(scene.effects + objectSlot * 0xC0), obj->body_resource_key,
                                  obj->world_x, (*(s32 *)obj->world_y_bytes), obj->world_z);
            obj->primary_children[0] = child;
            PTR(child, 0x40) = obj;
            HALF(child, 0x34) = 255;
            ((u8 *)obj)[0xAB] = 255;
            *(int (**)(u8 *))child = func_001F70CC;
            WORD(child, 0x44) = obj->body_resource_key;
            PTR(child, 0x90) = child;
            if (objectRow[3] & 1) {
                child[0x14] = 3;
                HALF(child, 0x1C) = objectRow[7];
                HALF(child, 0x1E) = objectRow[8];
                HALF(child, 0x20) = 0;
            } else {
                child[0x14] = 2;
            }
            WORD(child, 0x94) = (u16)objectRow[3];
            func_001F0F6C(child);
            func_002073CC(obj->body_resource_key, obj->secondary_class_id.word);
            func_001F0E64(SELECTOR(child, 0x44), (u16)objectRow[2]);
            objectSlot++;
        }
    }
    func_001FFAD0();
}
