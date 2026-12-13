#include "game/battle_clash.h"
#include "game/boot_archive_record.h"
#include "game/boot_memory_copy.h"
#include "game/ovl00_image.h"
#include "game/ovl00_image_layout.h"
#include "game/resource_arena.h"
#include "game/stage_site.h"

extern u8 D_801936A7;
extern u8 D_8018F481;
extern s8 D_8019A278[];
extern u8 D_8019A210[][4];
extern ResourceArchiveTemplate D_8019A4DC;
extern u8 D_801976D9;
extern u8 D_801976DA;
extern s8 D_80196AED;
extern void *D_80197774;

void *resource_alloc_mode1_wrapper(u32 size);
void *resource_free(void *allocation);
s32 rand(void);
u32 resource_read_header_size(u32 resource);
void *resource_dma_read(void *destination, u32 resource);
void *resource_alloc(u32 size);
u32 func_8007A7E0(const u8 *source);
u32 boot_lzss_decompress(u8 *destination, const u8 *source);

static inline u32 part_size(u8 format, ImagePart *part)
{
    if (format == 1) return ((((u32)part->width + 3) >> 2) << 3) * part->height;
    if (format == 3) return ((((u32)part->width + 3) >> 2) << 4) * part->height;
    {
        u32 words = (part->width + 3U) >> 2;
        u32 half_words = (part->width + 7U) >> 3;
        return ((half_words + words) << 3) * part->height;
    }
}

void *func_00066e10(void *source)
{
    ImageHeader *header = source;
    u32 payload_size;

    if (header->magic == 0x4235) {
        ImagePart *part = (ImagePart *)(header + 1);
        u8 *copy;
        ImagePart **next;
        u32 index;
        u32 size;

        payload_size = part_size(header->format, part);
        size = payload_size + sizeof(ImageHeader) + sizeof(ImagePart);
        copy = resource_alloc_mode1_wrapper(size);
        memcpy_aligned(copy, header, size);
        next = &((ImagePart *)(copy + sizeof(ImageHeader)))->next;
        *next = 0;
        for (index = 1; index < header->count; index++) {
            part = (ImagePart *)((u8 *)part + (payload_size + sizeof(ImagePart)));
            payload_size = part_size(header->format, part);
            size = payload_size + sizeof(ImagePart);
            *next = resource_alloc_mode1_wrapper(size);
            memcpy_aligned(*next, part, size);

            next = &(*next)->next;
            *next = 0;
        }
        resource_free(header);
        return copy;
    } else {
        SingleImageHeader *image = source;
        u32 width = image->width;
        u32 stride;

        if (image->size_code == 3) {
            stride = ((width + 3) >> 2) << 4;
        } else if (image->size_code == 2) {
            stride = ((width + 3) >> 2) << 3;
        } else if (image->size_code == 1) {
            stride = ((width + 7) >> 3) << 3;
        } else {
            stride = ((width + 15) >> 4) << 3;
        }
        payload_size = stride * image->height + sizeof(SingleImageHeader);
        image = resource_alloc_mode1_wrapper(payload_size);
        memcpy_aligned(image, source, payload_size);
        resource_free(source);
        return image;
    }
}

s32 func_000670dc(u32 selector)
{
    u8 area = D_801936A7;
    u8 mode = g_battle_side1_source.squad_index;
    s32 result = -1;
    u16 flags;

    switch (area) {
    case 2:
        if (mode == 0x23) result = 1;
        break;
    case 3:
    case 0xC:
        if (mode == 0x1F) result = 2;
        break;
    case 0x27:
        if (mode == 0x1F) result = 0x37;
        break;
    case 0x2D:
    case 0x2E:
        if (mode == 0x1F) result = 0x33;
        break;
    case 0x2F:
    case 0x3C:
        if (mode == 0x1F) result = 0x39;
        break;
    case 1:
    case 8:
    case 0x34:
        if (mode == 0x1F) result = 1;
        break;
    }
    if (mode == 0x1E) {
        if (area < 0x3E) {
            result = D_8019A278[area];
        }
    }
    if (result != -1) return result;
    if (selector == 0x64) return 0x18;
    if (!(selector & 0x80)) {
        if ((selector != 0xF) & (selector != 0x13)) {
            u32 row = (selector - 1) % 26;
            return D_8019A210[row][rand() % 4];
        }
        return 0x1E;
    }
    flags = g_stage_site_records[selector & 0x7F].flags;
    if (flags & 0x80) return 0x18;
    if (flags & 0x20) return 0x15;
    if (flags & 0x40) return 0x16;
    if (flags & 0x800) return 0x28;
    switch (D_8018F481) {
    case 0x27:
    case 0x2F:
    case 0x30:
    case 0x33:
    case 0x3C:
    case 0x3D:
        return 0x3B;
    }
    return rand() % 2 + 0x15;
}

static inline void load_image(u8 *raw)
{
    func_00069328(raw, 1, 0);
    D_80197774 = func_0006947c();
}

void func_00067320(s32 selection)
{
    u32 *table;
    u32 resource;
    u32 size;
    u8 *raw;

    if (selection < 0) {
        D_80196AED = func_000670dc(D_801976D9) - 1;
    } else {
        D_80196AED = selection;
    }
    if (g_battle_clash_descriptor.flags & 8) {
        D_801976DA = 0x18;
        D_801976D9 = 1;
        D_80196AED = 0x31;
    }
    table = resource_alloc_tree_scan(resource_read_header_size(4));
    resource_dma_read(table, 4);
    resource = table[(u8)D_80196AED];
    resource_free(table);
    size = resource_read_header_size(resource);
    if (size != 0) {
        raw = resource_alloc(size);
        resource_dma_read(raw, resource);
        if (raw[0] == 'H' && raw[1] == 'U') {
            load_image(raw);
        } else if (raw[0] == 'B' && raw[1] == '5') {
            load_image(raw);
        } else if (raw[2] == '-' && raw[3] == 'l' && raw[4] == 'h') {
            ResourceArchiveInput input = D_8019A4DC.input;
            ResourceArchiveRequest request = D_8019A4DC.request;
            input.buffer = raw;
            input.size = size;
            boot_resource_archive_load_many(&input, &request, 1);
            D_80197774 = request.buffer;
            resource_free(raw);
            D_80197774 = func_00066e10(D_80197774);
        } else {
            D_80197774 = resource_alloc(func_8007A7E0(raw));
            boot_lzss_decompress(D_80197774, raw);
            resource_free(raw);
            D_80197774 = func_00066e10(D_80197774);
        }
    }
}
