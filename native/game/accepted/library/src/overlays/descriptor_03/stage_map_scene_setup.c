/*
 * Initialize the map scene and install its update, draw and exit callbacks.
 * Resolve camera and group curves, decompress images and attach the
 * terrain grids selected by the map flags.
 */
#include "common/types.h"
#include "game/stage_map_options.h"
#include "game/stage_map_resources.h"
#include "game/boot_command_stream.h"
#include "game/boot_state_slot_callbacks.h"
#include "game/ovl03_map_callbacks.h"
#include "game/ovl04_window_records.h"

typedef struct { float parameters[20]; s32 width, height; } ViewBlock;
typedef struct {
    u32 slot;
    ViewBlock views[2];
    u8 *vertices, *images;
    void *parts[3];
    u8 *gridA, *rowsA;
    u32 unknownD0;
    u8 *gridB, *rowsB;
    u32 unknownDC, partCount, groupCount;
    s32 *groups;
    float (*initial)[10];
    s32 *cameraKeys;
    void *cameraData;
    u8 cameraEnabled, curvesEnabled, padFA[2];
    float (*values)[10];
    s32 unknown100, frame, doubleFrame;
    float phase;
    u32 size110;
    u8 pad114[8];
    void *sky, *texture;
    u8 pad124[0x15], paused, pad13A[0xA];
    u8 colors[13], pad151[9], alpha;
} MapScene;
typedef struct {
    u32 parts[3], imageIds, decodedSize, size110, partCount, groupCount;
    u32 groups, initial, cameraKeys, cameraData, vertexOffset;
} SceneResource;

extern void *D_801ABA58;
#define D_801ABA58 ((MapScene *)D_801ABA58)
extern ViewBlock D_801AB960;
extern Scene D_800E7A30;
extern u8 D_800E91D0[];
extern u32 D_8018F530, D_8018F534;
extern void bzero(void *dst, s32 len);
extern void *resource_alloc(u32 size);
extern void *resource_free(void *ptr);
extern void *resource_dma_read(void *buffer, u32 key);
extern u32 boot_lzss_decompress(u8 *dst, const u8 *src);
extern void func_000F0B90(s32 *table, s32 count, s32 base);
extern int func_000077D4(void), func_0000785C(void);

#define CURRENT_KIND (D_8018F810[D_800E7A30.unk88])
#define RESOURCE_AT(offset) ((void *)((offset) + (u32)resource))

static inline void fill_options(u8 *flags, u8 value)
{
    int option = (s32)MAP_OPTION_BYTES - 1;
    for (; option >= 0; option--) {
        flags[option] = value;
    }
}

static inline void decode_scene_images(SceneResource *resource, u16 *ids, u8 *buffer, u32 *keys)
{
    u32 position;
    u8 *compressed;
    u32 imageIndex = 0;
    for (position = 0; position < resource->decodedSize; imageIndex++) {
        compressed = resource_dma_read(0, keys[ids[imageIndex]]);
        position += boot_lzss_decompress(buffer + position, compressed);
        resource_free(compressed);
    }
}

void func_000ED530(int slot)
{
    SceneResource *resource;
    u16 *ids;
    u8 *buffer;
    u32 *keys;
    u32 group;
    s32 component, resourceBase;
    D_800E7A30.owner = func_000ED530;
    D_800E7A30.update = func_000ee094;
    D_800E7A30.draw = func_000ee8d8;
    D_800E7A30.exit = func_000f039c;
    D_800E7A30.size = 0x160;
    D_800E7A30.data = 0;
    D_800E7A30.flags2 |= 8;
    D_800E7A30.flags3 |= 1;
    D_800E7A30.flags |= 0x200;
    bzero(D_800E91D0, 0x160);
    D_801ABA58->slot = (u16)slot;
    D_801ABA58->views[0] = D_801AB960;
    D_801ABA58->views[1] = D_801AB960;
    {
        MapScene *scene = D_801ABA58;
        D_8018F560 = 0;
        D_8018F568 = 0;
        scene->paused = 255;
        scene->frame = -1;
        scene->phase = 0.0f;
    }
    D_801ABA58->colors[0] = 255;
    D_801ABA58->colors[1] = 255;
    D_801ABA58->colors[2] = 255;
    D_801ABA58->colors[3] = 255;
    D_801ABA58->colors[4] = 255;
    D_801ABA58->colors[5] = 255;
    D_801ABA58->colors[6] = 255;
    D_801ABA58->colors[7] = 255;
    D_801ABA58->colors[8] = 255;
    D_801ABA58->colors[9] = 255;
    D_801ABA58->colors[10] = 255;
    D_801ABA58->colors[11] = 255;
    D_801ABA58->colors[12] = 255;
    D_801ABA58->alpha = 255;
    if (D_800E7A30.unk8B & 1) {
        D_800E7A30.flags2 |= 1;
        D_800E7A30.flags |= 0x200;
        D_800E7A30.flags2 |= 8;
        D_800E7A30.flags3 |= 1;
        fill_options(MAP_OPTIONS, 0);
        if (D_800E7A30.unk88 == 23 || D_800E7A30.unk88 == 24) *MAP_OPTIONS |= 2;
    } else {
        fill_options(MAP_OPTIONS, 255);
        if (D_800E7A30.unk88 == 23 || D_800E7A30.unk88 == 24) *MAP_OPTIONS &= ~4;
        else if (D_800E7A30.unk88 == 43 || D_800E7A30.unk88 == 44) {
            *MAP_OPTIONS &= 0xBF;
            D_8018F521 &= 0xFA;
        } else if ((D_800E7A30.unk88 == 42) | (D_800E7A30.unk88 == 3)) {
            *MAP_OPTIONS &= 0xBF;
            D_8018F521 &= 0xAA;
            D_8018F522 &= 0xFA;
        }
    }
    boot_command_stream_dispatch(0x01E39DCE, CURRENT_KIND.resource, -6);
    resource = boot_command_stream_dispatch(0x01E39DCE, CURRENT_KIND.resource, -4, 0);
    D_801ABA58->parts[0] = RESOURCE_AT(resource->parts[0]);
    D_801ABA58->parts[1] = RESOURCE_AT(resource->parts[1]);
    D_801ABA58->parts[2] = RESOURCE_AT(resource->parts[2]);
    D_801ABA58->vertices = (void *)((u32)resource + ((resource->vertexOffset + 15) & ~15U));
    D_801ABA58->size110 = resource->size110;
    D_801ABA58->partCount = resource->partCount;
    D_801ABA58->groupCount = resource->groupCount;
    resourceBase = (s32)resource;
    if (resource->groups) {
        D_801ABA58->groups = RESOURCE_AT(resource->groups);
        func_000F0B90(D_801ABA58->groups, D_801ABA58->groupCount, (s32)resource);
        D_801ABA58->curvesEnabled = 1;
    }
    if (resource->initial) {
        D_801ABA58->initial = RESOURCE_AT(resource->initial);
        buffer = (u8 *)resource_alloc(D_801ABA58->groupCount * sizeof(*D_801ABA58->values));
        D_801ABA58->values = (void *)buffer;
        D_800E7A30.slotsA[func_000077D4()] = D_801ABA58->values;
        for (group = 0; group < D_801ABA58->groupCount; group++) {
            for (component = 0; component < 10; component++) {
                D_801ABA58->values[group][component] = D_801ABA58->initial[group][component];
            }
        }
    }
    if (resource->cameraKeys) {
        D_801ABA58->cameraKeys = (void *)(resource->cameraKeys + resourceBase);
        func_000F0B90(D_801ABA58->cameraKeys, 1, resourceBase);
        D_801ABA58->cameraEnabled = 1;
    }
    if (resource->cameraData) D_801ABA58->cameraData = (void *)(resource->cameraData + resourceBase);
    ids = (void *)(resource->imageIds + resourceBase);
    {
        u8 *allocation;
        D_800E7A30.slotsA[func_000077D4()] = allocation = resource_alloc(resource->decodedSize + 15);
        D_801ABA58->images = buffer = (u8 *)(((u32)allocation + 15) & ~15U);
        D_800E7A30.slotsA[func_000077D4()] = keys = resource_dma_read(0, 0x0203C53E);
        decode_scene_images(resource, ids, buffer, keys);
    }
    if (CURRENT_KIND.flags & 8) {
        D_800E7A30.unk8C = func_0000785C();
        D_801ABA58->gridA = D_800E7A30.slotsB[D_800E7A30.unk8C] = boot_command_stream_dispatch(0x01E39DCE, CURRENT_KIND.resource, -4, 1);
        D_801ABA58->rowsA = D_801ABA58->gridA + 0x1C;
    }
    if (CURRENT_KIND.flags & 16) {
        D_800E7A30.unk8D = func_0000785C();
        D_801ABA58->gridB = D_800E7A30.slotsB[D_800E7A30.unk8D] = boot_command_stream_dispatch(0x01E39DCE, CURRENT_KIND.resource, -4, 2);
        D_801ABA58->rowsB = D_801ABA58->gridB + 0x1C;
    } else {
        D_800E7A30.unk8D = D_800E7A30.unk8C;
        D_801ABA58->gridB = D_800E7A30.slotsB[D_800E7A30.unk8D] = D_801ABA58->gridA;
        D_801ABA58->rowsB = D_801ABA58->gridB + 0x1C;
    }
    if (D_800E7A30.unk8B & 1) {
        D_800E7A30.unk95 = func_0000785C();
        D_800E7A30.slotsB[D_800E7A30.unk95] = 0;
        {
            int mapIndex;
            for (mapIndex = 0; mapIndex < 69; mapIndex++) {
                if ((s8)g_map_resources[mapIndex].code == D_800E7A30.unk88) {
                    D_800E7A30.slotsB[D_800E7A30.unk95] = boot_command_stream_dispatch(0x02092506, -4, g_map_resources[mapIndex].overlay);
                    break;
                }
            }
        }
    }
    D_800E7A30.unk89 = func_000077D4();
    D_800E7A30.slotsA[D_800E7A30.unk89] = resource_alloc(sizeof(ViewBlock));
    *(float *)D_800E7A30.slotsA[D_800E7A30.unk89] = -1.0f;
    if ((CURRENT_KIND.flags & 0x40000) && !(D_800E7A30.unk8B & 1)) boot_command_stream_dispatch(0x02093576, 4, -3, 3);
    if ((CURRENT_KIND.flags & 0x4000) || (CURRENT_KIND.flags & 0x2000)) {
        D_801ABA58->sky = boot_command_stream_dispatch(0x02093576, 4, -3, 1);
        if ((CURRENT_KIND.flags & 0x8000) && !(D_800E7A30.unk8B & 1))
            D_801ABA58->texture = boot_command_stream_dispatch(0x02093576, 4, -3, 2);
    }
    if ((CURRENT_KIND.flags & 0x20000) || (CURRENT_KIND.flags & 0x10000)) boot_command_stream_dispatch(0x02093576, 4, -3, 0);
    if ((CURRENT_KIND.flags & 0x80000) && !(D_800E7A30.unk8B & 1)) boot_command_stream_dispatch(0x02093576, 4, -3, 4);
    boot_command_stream_resource_node_dispatch(0x02093576, 4, -18);
    if (CURRENT_KIND.flags & 0x80) *MAP_OPTIONS &= ~2;
    D_8018F530 = 0x10000;
    D_8018F534 = 0x10000;
}
