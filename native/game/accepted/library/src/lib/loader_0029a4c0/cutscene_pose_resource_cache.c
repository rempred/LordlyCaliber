/*
 * Cache pose keys, programs, palettes and decoded images by ID and kind.
 * Resolve missing entries from the resource directory and release
 * images that reach the age limit.
 */
#include "common/bcopy.h"
#include "game/boot_memory_copy.h"
#include "game/cutscene_scene.h"
#include "game/descriptor_10_resource_header.h"
#include "game/ovl00_image_layout.h"
#include "game/resource_arena.h"

typedef struct {
    s32 id;
    s32 chunk;
    s32 *resources;
    s32 kind;
    u32 count;
    void *storage;
    u8 unk18[4];
    void **list;
    u32 *age;
    u8 *palette_indices;
    u8 *program_table;
    u8 *field_2C;
    u8 *field_30;
    u8 *palette_offsets;
    void *palettes;
} PoseEntry;

typedef struct {
    u8 reserved_00[0xE4];
    s32 slot, id;
    u8 reserved_EC[0x146 - 0xEC];
    u8 kind;
} PoseActor;

typedef struct {
    u8 reserved_00[0x30];
    s32 id;
    u8 reserved_34[0x4C - 0x34];
    u8 kind;
} PoseEdge;

typedef struct {
    u8 reserved_00[4];
    s16 side;
} PoseGrid;

enum { POSE_ENTRY_COUNT = 40 };
static PoseEntry *g_cutscene_pose_dir;

void *resource_alloc(u32 size);
void *resource_free(void *p);
u32 resource_read_header_size(u32 id);
void *resource_dma_read(void *dst, u32 id);
void *resource_load_decompressed(u32 id);
u32 func_0000ABE0(const u8 *p);
u32 boot_lzss_decompress(u8 *dst, const u8 *src);
unsigned char func_00205794(void);
void *func_00204A70(void *input, u32 argument1, u16 *table, u8 *valueOut, u32 options);
u32 func_00201E38(s32 format, u32 width);
void func_00019e10(void);

static PoseEntry *func_002A2458(s32 id, s32 kind);

void func_002A21E0(void) {
    PoseEntry *directory = resource_alloc(POSE_ENTRY_COUNT * sizeof(PoseEntry));
    g_cutscene_pose_dir = directory;
    bzero(directory, POSE_ENTRY_COUNT * sizeof(PoseEntry));
}

void func_002A2210(s32 keep) {
    u32 i;
    u32 index;
    if (g_cutscene_pose_dir == 0) {
        return;
    }
    for (i = 0; i < POSE_ENTRY_COUNT; i++) {
        for (index = 0; index < g_cutscene_pose_dir[i].count; index++) {
            if (g_cutscene_pose_dir[i].list[index] != 0) {
                resource_free(g_cutscene_pose_dir[i].list[index]);
            }
        }
        resource_free(g_cutscene_pose_dir[i].age);
        resource_free(g_cutscene_pose_dir[i].resources);
        resource_free(g_cutscene_pose_dir[i].field_2C);
        resource_free(g_cutscene_pose_dir[i].program_table);
        resource_free(g_cutscene_pose_dir[i].palettes);
        resource_free(g_cutscene_pose_dir[i].storage);
    }
    if (!keep) {
        resource_free(g_cutscene_pose_dir);
        g_cutscene_pose_dir = 0;
    }
}

static inline void free_pose_entry(s32 id, s32 kind) {
    PoseEntry *entry;
    u32 i;
    u32 index;
    if (g_cutscene_pose_dir == 0) {
        return;
    }
    entry = g_cutscene_pose_dir;
    for (i = 0; i < POSE_ENTRY_COUNT; entry++, i++) {
        if (entry->id == id && entry->kind == kind) {
            for (index = 0; index < entry->count; index++) {
                if (entry->list[index] != 0) {
                    resource_free(entry->list[index]);
                    entry->list[index] = 0;
                }
            }
            resource_free(entry->age);
            resource_free(entry->resources);
            resource_free(entry->field_2C);
            resource_free(entry->program_table);
            resource_free(entry->palettes);
            resource_free(entry->storage);
            bzero(entry, sizeof(*entry));
            return;
        }
    }
}

void func_002A2350(s32 id, s32 kind) {
    free_pose_entry(id, kind);
}

static PoseEntry *func_002A2458(s32 id, s32 kind) {
    PoseEntry *entry = g_cutscene_pose_dir;
    s32 i = POSE_ENTRY_COUNT - 1;
    s32 *chunks;
    u32 *header;
    u32 table_bytes;
    u32 byte_count;
    u8 *storage;

    while (1) {
        if (entry->id == 0) {
            break;
        }
        entry++;
        if (i-- == 0) {
            break;
        }
    }
    entry->id = id;
    chunks = resource_alloc(resource_read_header_size(0x109F95E));
    resource_dma_read(chunks, 0x109F95E);
    entry->chunk = chunks[entry->id - 1];
    entry->resources = resource_alloc(resource_read_header_size(entry->chunk));
    resource_dma_read(entry->resources, entry->chunk);
    resource_free(chunks);
    entry->field_2C = resource_load_decompressed(entry->resources[0]);
    entry->program_table = resource_load_decompressed(entry->resources[1]);
    header = resource_load_decompressed(entry->resources[2]);
    entry->palettes = resource_load_decompressed(entry->resources[3]);
    entry->kind = kind;
    entry->count = header[0];
    byte_count = (entry->count + 7) & ~7;
    table_bytes = (entry->count * sizeof(*entry->list) + 7) & ~7;
    storage = resource_alloc(byte_count * 3 + table_bytes);
    entry->storage = storage;
    entry->list = (void **)storage;
    entry->field_30 = storage + table_bytes;
    entry->palette_indices = storage + table_bytes + byte_count;
    entry->palette_offsets = storage + table_bytes + byte_count + byte_count;
    entry->age = resource_alloc(table_bytes);
    bzero(entry->age, table_bytes);
    bzero(entry->list, table_bytes);
    bzero(entry->palette_indices, byte_count);
    bcopy(header + 8, entry->field_30, entry->count);
    bcopy((u8 *)header + header[7], entry->palette_offsets, entry->count);
    resource_free(header);
    return entry;
}

u8 *func_002A2610(s32 id, s32 kind)
{
    PoseEntry *entry = g_cutscene_pose_dir;
    s32 i;
    for (i = POSE_ENTRY_COUNT; i-- != 0; entry++) {
        if (entry->id == id && entry->kind == kind) {
            return entry->field_2C;
        }
    }
    entry = func_002A2458(id, kind);
    return entry->field_2C;
}

u8 *cutscene_resolve_pose_program_table(s32 id, s32 kind)
{
    PoseEntry *entry = g_cutscene_pose_dir;
    s32 i;
    for (i = POSE_ENTRY_COUNT; i-- != 0; entry++) {
        if (entry->id == id && entry->kind == kind) {
            return entry->program_table;
        }
    }
    entry = func_002A2458(id, kind);
    return entry->program_table;
}

u8 func_002A26D8(s32 id, s32 index) {
    PoseEntry *entry = g_cutscene_pose_dir;
    s32 i;
    for (i = POSE_ENTRY_COUNT; i-- != 0; entry++) {
        if (entry->id == id) {
            return entry->field_30[index];
        }
    }
    return 0;
}

void *func_002A2718(s32 id, u32 *image_index, u8 *out_palette, s32 side, u8 kind) {
    u32 index = *image_index;
    u32 i;
    PoseEntry *entry;
    u8 *raw;
    u8 *image;
    u8 *palette;
    void *result;
    s32 flag;
    u32 size;
    for (i = 0; i < POSE_ENTRY_COUNT; i++) {
        entry = &g_cutscene_pose_dir[i];
        if (entry->id != id || entry->kind != kind) {
            continue;
        }
        if (entry->list[index] == 0) {
            raw = resource_alloc_tree_scan(resource_read_header_size(entry->resources[index + 4]));
            resource_dma_read(raw, entry->resources[index + 4]);
            image = resource_alloc_tree_scan(func_0000ABE0(raw));
            boot_lzss_decompress(image, raw);
            resource_free(raw);
            if (((SingleImageHeader *)image)->magic == 0x5554) {
                flag = 0;
                palette = (u8 *)entry->palettes + (entry->palette_offsets[index] << 9);
                if (g_cutscene_scene_manager->grid != 0 &&
                    ((PoseGrid *)g_cutscene_scene_manager->grid)->side != side) {
                    flag = func_00205794() & 1;
                }
                if (g_cutscene_scene_manager->field_1CA4 != 0) {
                    flag &= -(*(u8 *)(g_cutscene_scene_manager->field_1CA4) != 3);
                }
                result = func_00204A70(image, kind < image[2] ? kind : 0, (u16 *)palette,
                                        entry->palette_indices + index, flag);
                resource_free(image);
            } else if (((SingleImageHeader *)(result = image))->magic == 0x3634) {
                SingleImageHeader *header = result;
                size = func_00201E38(header->size_code, header->width) * header->height + sizeof(*header);
                result = resource_alloc(size);
                memcpy_aligned(result, image, size);
            } else {
                goto done;
            }
            entry->list[index] = result;
        }
done:
        if (out_palette != 0) {
            *out_palette = entry->palette_indices[index];
        }
        entry->age[index] = 0;
        return entry->list[index];
    }
    return 0;
}

void func_002A2964(s32 id, s32 slot, s32 kind) {
    u32 i;
    PoseActor *actor;
    func_00019e10();
    for (i = 0; i < 28; i++) {
        actor = g_cutscene_scene_manager->actors[i];
        if (actor != 0 && actor->id == id && kind == actor->kind && slot != actor->slot) {
            break;
        }
    }
    if (i == 28) {
        free_pose_entry(id, kind);
    }
}

void func_002A2AD0(void) {
    PoseEntry *entry;
    u32 i;
    u32 index;
    if (g_cutscene_pose_dir == 0) {
        return;
    }
    for (i = 0; i < POSE_ENTRY_COUNT; i++) {
        entry = &g_cutscene_pose_dir[i];
        for (index = 0; index < g_cutscene_pose_dir[i].count; index++) {
            if (entry->list[index] != 0) {
                entry->age[index]++;
                if (entry->age[index] >= 3) {
                    resource_free(entry->list[index]);
                    entry->list[index] = 0;
                }
            }
        }
    }
}

void func_002A2BC8(void) {
    PoseEntry *entry;
    u32 i;
    u32 index;
    if (g_cutscene_pose_dir == 0) {
        return;
    }
    for (i = 0; i < POSE_ENTRY_COUNT; i++) {
        entry = &g_cutscene_pose_dir[i];
        for (index = 0; index < g_cutscene_pose_dir[i].count; index++) {
            if (entry->list[index] != 0) {
                func_00203030(entry->list[index]);
            }
        }
    }
}

void func_002A2C78(void) {
    s16 side = ((PoseGrid *)g_cutscene_scene_manager->grid)->side;
    PoseActor *actor;
    if (side == -1) {
        return;
    }
    actor = g_cutscene_scene_manager->actors[side];
    if (actor == 0) {
        return;
    }
    free_pose_entry(actor->id, actor->kind);
}

void func_002A2DB0(void) {
    u8 i;
    PoseActor *actor;
    PoseEdge *edge;
    func_00019e10();
    for (i = 0; i < 28; i++) {
        actor = g_cutscene_scene_manager->actors[i];
        if (actor != 0) {
            free_pose_entry(actor->id, actor->kind);
        }
    }
    for (i = 0; i < 30; i++) {
        edge = g_cutscene_scene_manager->edge_records[i];
        if (edge != 0) {
            free_pose_entry(edge->id, edge->kind);
        }
    }
}
