#include "game/descriptor_15_scene_record.h"
#include "game/descriptor_15_draw_entry.h"
#include "game/descriptor_15_image_resources.h"
#include "game/descriptor_15_panel.h"
#include "game/boot_archive_record.h"
#include "common/bcopy.h"

extern u8 D_801BA604, D_801BA70D;
extern ResourceArchiveTemplate D_801BA460;
void *resource_alloc(u32 size);
void *resource_free(void *allocation);
u32 resource_read_header_size(u32 key);
void *resource_dma_read(void *destination, u32 key);
u32 func_8007A7E0(const u8 *input);
u32 boot_lzss_decompress(u8 *output, const u8 *input);
void *func_001E9E78(void *input);
void func_001E361C(s32 key, s32 selector);
void func_001E3848(u32 archive, s32 selector);
s16 func_001EA158(s32 sequence, s32 index, s32 *, s32 *, s32 *, s32 *, s32 *);
s32 func_001EA1FC(s32 sequence, s32 index, s32 *, s32 *, s32 *, s32 *, s32 *, s32 *, s32 *, s32 *);
s32 func_001E9D48(Descriptor15DrawEntry *entry);

static inline void configure_pose(Descriptor15Panel *pose, s32 sequence)
{
    pose->sequence = sequence;
    pose->command = -1;
    pose->delay = 0;
    pose->x = 0;
    pose->y = 0;
    pose->z = 0;
    pose->depth = 0;
    pose->repeats = 0;
    func_0002CD70(pose->channels, 255, sizeof(pose->channels));
    bzero(pose->deltas, sizeof(pose->deltas));
}

static inline Descriptor15DrawEntry *reserve_entry(Descriptor15DrawQueue *queue)
{
    u32 index;
    Descriptor15DrawEntry *entry;
    for (index = 0; index < 80; index++) {
        if (!*(s32 *)(((u8 *)queue + index * sizeof(*entry)) + 0x14CC)) {
            break;
        }
    }
    while (index >= 80) {
    }
    entry = (Descriptor15DrawEntry *)((u8 *)queue + (index * sizeof(*entry) + 0x141C));
    bzero(entry, sizeof(*entry));
    return entry;
}

void func_001E4C74(Descriptor15DrawQueue *queue)
{
    u32 key = 0;
    union {
        u32 *directory;
        u32 size;
    } archive;
    u32 *keys;
    u32 index;
    ResourceArchiveTemplate input, request;
    s32 object_sequence, record_sequence, flags, screen_x, screen_y;

    if (D_801BA604) {
        keys = resource_dma_read(0, 0x2938C8);
        key = keys[D_801BA70D];
    } else {
        archive.size = 0;
        if (D_801BA70D != 4) {
            goto read_image;
        }
        archive.directory = resource_dma_read(0, 0x016B3D18);
        keys = resource_dma_read(0, archive.directory[4]);
        key = keys[1];
        resource_free(archive.directory);
    }
    resource_free(keys);
    archive.size = resource_read_header_size(key);
read_image:
    if (archive.size) {
        u8 *source = resource_alloc(archive.size);
        resource_dma_read(source, key);
        if (source[2] == '-' && source[3] == 'l' && source[4] == 'h') {
            input = D_801BA460;
            request = D_801BA460;
            input.input.buffer = source;
            input.input.size = archive.size;
            boot_resource_archive_load_many(&input.input, &request.request, 1);
            D_801BA608.layers[1].image = (Descriptor10ResourceHeader *)request.request.buffer;
            resource_free(source);
        } else {
            D_801BA608.layers[1].image = resource_alloc(func_8007A7E0(source));
            boot_lzss_decompress((u8 *)D_801BA608.layers[1].image, source);
            resource_free(source);
        }
        D_801BA608.layers[1].image = func_001E9E78(D_801BA608.layers[1].image);
    }
    if (D_801BA604) {
        D_801BA608.count = 0;
        index = 0;
        while (func_001EA158(D_801BA70D, index++, 0, 0, 0, 0, 0) != -1) {
            D_801BA608.count++;
        }
        D_801BA608.objects = resource_alloc(D_801BA608.count * sizeof(*D_801BA608.objects));
        bzero(D_801BA608.objects, D_801BA608.count * sizeof(*D_801BA608.objects));
        for (index = 0; index < D_801BA608.count; index++) {
            D_801BA608.objects[index].id = func_001EA158(
                D_801BA70D, index, &D_801BA608.objects[index].selector, &object_sequence,
                &D_801BA608.objects[index].x, &D_801BA608.objects[index].y, &D_801BA608.objects[index].z);
            func_001E361C(D_801BA608.objects[index].id, D_801BA608.objects[index].selector);
            configure_pose((Descriptor15Panel *)&D_801BA608.objects[index].id, object_sequence);
        }
    } else if (D_801BA70D == 4) {
        D_801BA608.count = 1;
        D_801BA608.objects = resource_alloc(sizeof(*D_801BA608.objects));
        bzero(D_801BA608.objects, D_801BA608.count * sizeof(*D_801BA608.objects));
        D_801BA608.objects->id = 0x803A;
        D_801BA608.objects->selector = 0;
        D_801BA608.objects->x = -78;
        D_801BA608.objects->y = -8;
        D_801BA608.objects->z = -6;
        func_001E3848(0x0109F95E, 0x3A);
        configure_pose((Descriptor15Panel *)&D_801BA608.objects->id, 1);
    }
    if (D_801BA604) {
        D_801BA608.record_count = 0;
        index = 0;
        while ((s16)func_001EA1FC(D_801BA70D, index++, 0, 0, 0, 0, 0, 0, 0, 0) != -1) {
            D_801BA608.record_count++;
        }
        D_801BA670 = resource_alloc(D_801BA608.record_count * sizeof(BattleRosterRecord));
        bzero(D_801BA670, D_801BA608.record_count * sizeof(BattleRosterRecord));
        for (index = 0; index < D_801BA608.record_count; index++) {
            BattleRosterRecord *record = &D_801BA670[index];
            Descriptor15DrawEntry *entry;
            s32 x, y, z, id;
            record->primary_class_id.word = 256;
            record->body_resource_key = (s16)func_001EA1FC(
                D_801BA70D, index, &record->secondary_class_id.word, &record_sequence,
                (s32 *)&record->world_x, (s32 *)record->world_y_bytes, (s32 *)&record->world_z,
                &flags, &screen_x, &screen_y);
            id = record->body_resource_key;
            x = (s32)record->world_x;
            y = *(s32 *)record->world_y_bytes;
            z = (s32)record->world_z;
            entry = reserve_entry(queue);
            entry->position[0] = entry->initial_position[0] = x;
            entry->position[2] = entry->initial_position[2] = z;
            entry->position[1] = entry->initial_position[1] = y;
            entry->x = x * 30;
            entry->z = z * 30;
            entry->id = id;
            entry->y = y * 30;
            record->primary_children[0] = entry;
            entry->record = record;
            entry->alpha = 255;
            record->unknown98[0x13] = 255;
            entry->draw = func_001E9D48;
            entry->resource_key = record->body_resource_key;
            {
                s32 entry_flags = flags;
                entry->owner = entry;
                if (entry_flags & 1) {
                    entry->type = 3;
                    entry->position[2] = 0;
                    entry->position[0] = screen_x;
                    entry->position[1] = screen_y;
                } else {
                    entry->type = 2;
                }
            }
            entry->flags = flags;
            queue->entries[queue->count++] = entry;
            func_001E361C(record->body_resource_key, record->secondary_class_id.word);
            configure_pose((Descriptor15Panel *)&entry->resource_key, record_sequence);
        }
    }
}
