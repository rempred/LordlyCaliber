/*
 * Load the environment image selected by the cutscene launch record.
 * func_00067fa8 chooses a grouped image or battle background before
 * preparing the text and panel resources.
 */
#include "game/battle_clash.h"
#include "game/boot_archive_record.h"
#include "game/boot_memory_copy.h"
#include "game/boot_archive_record.h"
#include "game/launch_config.h"
#include "game/ovl00_image.h"
#include "game/ovl00_image_layout.h"
#include "game/stage_site.h"

typedef union {
    Func0004ED60Launch record;
    /* The byte view preserves the unaligned eight-byte copy of the defaults. */
    struct { u8 bytes[8]; } raw;
} Func00067FA8Launch;

typedef struct {
    u16 bits;
} LaunchRequest;

extern u8 D_801936A7;
extern u8 D_8018F481;
extern const u8 D_8019A328[];
extern const u8 D_8019A2C0[][4];
static const ResourceArchiveTemplate D_8019A63C = { { 0, 0, 0, 0 } };

static const Func00067FA8Launch D_8019A64C = { { -2, -2, -2, -2 } };

static const u32 s_padA654[3] = { 0 };
extern u16 D_80197B60;
extern u8 D_801976D9;
extern u8 D_801976DA;
extern s8 D_80196AED;
extern void *D_80197774;
extern void *D_8018FC14;
extern u16 D_8018F1A0;

s32 rand(void);
void *resource_alloc_mode1_wrapper(u32 size);
void *resource_free(void *allocation);
u32 resource_read_header_size(u32 resource);
void *resource_dma_read(void *destination, u32 resource);
void *resource_alloc(u32 size);
u32 func_0000ABE0(const u8 *source);
u32 boot_lzss_decompress(u8 *destination, const u8 *source);
void cutscene_prepare_text_and_panels(void);

s32 func_00067570(u32 format, u8 *data)
{
    s32 size;

    if (format & 1) {
        size = (((((ImagePart *)data)->width + 3U) >> 2) << 3) * ((ImagePart *)data)->height;
    } else if ((format & 3) == 3) {
        size = (((((ImagePart *)data)->width + 3U) >> 2) << 4) * ((ImagePart *)data)->height;
    } else {
        u32 width = ((ImagePart *)data)->width;
        u32 groups_of_four = (width + 3) >> 2;
        u32 groups_of_eight = (width + 7) >> 3;
        size = ((groups_of_eight + groups_of_four) << 3) * ((ImagePart *)data)->height;
    }
    return size;
}

s32 func_00067600(u32 selector)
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
            result = D_8019A328[area];
        }
    }
    if (result != -1) return result;
    if (selector == 0x64) return 0x18;
    if (!(selector & 0x80)) {
        if ((selector != 0xF) & (selector != 0x13)) {
            u32 row = (selector - 1) % 26;
            return D_8019A2C0[row][rand() % 4];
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

void *func_00067844(void *source)
{
    ImageHeader *header = source;
    u32 payload_size = 0;

    if (header->magic == 0x4235) {
        ImagePart *part = (ImagePart *)(header + 1);
        u8 *copy;
        ImagePart **next;
        u32 index;
        u32 size;

        if (header->format & 4) {
            ResourceArchiveInput input = D_8019A63C.input;
            ResourceArchiveRequest request = D_8019A63C.request;
            input.buffer = (u8 *)(part + 1);
            input.size = part->size;
            boot_resource_archive_load_many(&input, &request, 1);
            copy = resource_alloc_mode1_wrapper(request.size);
            memcpy_aligned(copy, request.buffer, request.size);
            resource_free(request.buffer);
        } else {
            payload_size = func_00067570(header->format, (u8 *)part);
            size = payload_size + sizeof(ImageHeader) + sizeof(ImagePart);
            copy = resource_alloc_mode1_wrapper(size);
            memcpy_aligned(copy, source, size);
        }
        next = &((ImagePart *)(copy + sizeof(ImageHeader)))->next;
        *next = 0;
        for (index = 1; index < header->count; index++) {
            if (header->format & 4) {
                ResourceArchiveInput input = D_8019A63C.input;
                ResourceArchiveRequest request = D_8019A63C.request;
                part = (ImagePart *)((u8 *)part + (part->size + sizeof(ImagePart)));
                input.buffer = (u8 *)(part + 1);
                input.size = part->size;
                boot_resource_archive_load_many(&input, &request, 1);
                *next = resource_alloc_mode1_wrapper(request.size);
                memcpy_aligned(*next, request.buffer, request.size);
                resource_free(request.buffer);
            } else {
                part = (ImagePart *)((u8 *)part + (payload_size + sizeof(ImagePart)));
                payload_size = func_00067570(header->format, (u8 *)part);
                size = payload_size + sizeof(ImagePart);
                *next = resource_alloc_mode1_wrapper(size);
                memcpy_aligned(*next, part, size);
            }
            next = &(*next)->next;
            *next = 0;
        }
        resource_free(header);
        return copy;
    } else {
        SingleImageHeader *image = source;
        u32 width = image->width;
        u32 stride;

        if (image->size_code == 3) stride = ((width + 3) >> 2) << 4;
        else if (image->size_code == 2) stride = ((width + 3) >> 2) << 3;
        else if (image->size_code == 1) stride = ((width + 7) >> 3) << 3;
        else stride = ((width + 15) >> 4) << 3;
        payload_size = stride * image->height + sizeof(SingleImageHeader);
        image = resource_alloc_mode1_wrapper(payload_size);
        memcpy_aligned(image, source, payload_size);
        resource_free(source);
        return image;
    }
}

void func_00067b48(void)
{
    u32 *table;
    u32 resource;
    u32 size;
    u8 *raw;
    ImageHeader *image;

    if (g_battle_clash_descriptor.flags & 8) {
        D_801976DA = 0x18;
        D_801976D9 = 1;
        D_80196AED = 0x31;
    }
    if (D_80197B60 != 0) {
        D_801976D9 = 1;
    }
    table = resource_alloc(resource_read_header_size(4));
    resource_dma_read(table, 4);
    resource = table[(u8)D_80196AED];
    resource_free(table);
    size = resource_read_header_size(resource);
    if (size != 0) {
        raw = resource_alloc(size);
        resource_dma_read(raw, resource);
        image = (ImageHeader *)raw;
        if (raw[0] == 'H' && raw[1] == 'U') {
            func_00069328(raw, 1, 0);
            D_80197774 = func_0006947c();
        } else if (image->magic == 0x4235 && ((image->format & 4) ? 1 : !(image->format & 2))) {
            D_80197774 = func_00067844(image);
        } else if (raw[0] == 'B' && raw[1] == '5') {
            func_00069328(raw, 1, 0);
            D_80197774 = func_0006947c();
        } else if (raw[2] == '-' && raw[3] == 'l' && raw[4] == 'h') {
            ResourceArchiveInput input = D_8019A63C.input;
            ResourceArchiveRequest request = D_8019A63C.request;
            input.buffer = raw;
            input.size = size;
            boot_resource_archive_load_many(&input, &request, 1);
            D_80197774 = request.buffer;
            resource_free(raw);
            D_80197774 = func_00067844(D_80197774);
        } else {
            D_80197774 = resource_alloc(func_0000ABE0(raw));
            boot_lzss_decompress(D_80197774, raw);
            resource_free(raw);
            D_80197774 = func_00067844(D_80197774);
        }
    }
}

void *func_00067da4(u32 resource)
{
    u32 size = resource_read_header_size(resource);
    u8 *raw;
    u8 *image;
    void *result;

    if (size != 0) {
        raw = resource_alloc(size);
        resource_dma_read(raw, resource);
        if (((ImageHeader *)raw)->magic == 0x4855) goto decode;
        if (((ImageHeader *)raw)->magic == 0x4235) {
            u8 flags = ((ImageHeader *)raw)->format;
            image = raw;
            if (flags & 4) {
                goto copy_raw;
            }
            if (!(flags & 2)) {
                goto copy_raw;
            }
        decode:
            func_00069328(raw, 1, 0);
            result = func_0006947c();
        } else {
            if (raw[2] == '-' && raw[3] == 'l' && raw[4] == 'h') {
                ResourceArchiveInput input = D_8019A63C.input;
                ResourceArchiveRequest request = D_8019A63C.request;
                input.buffer = raw;
                input.size = size;
                boot_resource_archive_load_many(&input, &request, 1);
                result = request.buffer;
            } else {
                result = resource_alloc(func_0000ABE0(raw));
                boot_lzss_decompress(result, raw);
            }
            resource_free(raw);
            image = result;
        copy_raw:
            result = func_00067844(image);
        }
    } else {
        result = 0;
    }
    return result;
}

void func_00067f1c(s32 index)
{
    u32 *table = resource_alloc(resource_read_header_size(0x16B3D18));
    u32 *group;
    resource_dma_read(table, 0x16B3D18);
    group = resource_dma_read(0, table[index]);
    resource_free(table);
    D_8018FC14 = func_00067da4(*group);
    resource_free(group);
}

s32 func_00067fa8(void)
{
    Func00067FA8Launch launch;
    LaunchRequest *request = (LaunchRequest *)&D_8018F1A0;
    u32 selector;
    u32 request_flags;
    s32 environment;
    s32 terminal_class;
    u32 *table;
    u32 *group;

    selector = request->bits;
    launch.raw = D_8019A64C.raw;
    request_flags = ((volatile LaunchRequest *)request)->bits;
    D_8018FC14 = 0;
    selector &= 0x3FFF;
    if ((request_flags & 0x8000) == 0) {
        cutscene_read_launch_config(selector, &launch.record);
        environment = launch.record.environment;
        terminal_class = launch.record.terminal_class;
        if (environment >= -1) {
            if ((u32)(terminal_class - 4) < 2) {
                table = resource_alloc(resource_read_header_size(0x016B3D18));
                resource_dma_read(table, 0x016B3D18);
                group = resource_dma_read(0, table[environment]);
                resource_free(table);
                D_8018FC14 = func_00067da4(*group);
                resource_free(group);
            } else if (environment >= 0) {
                D_80196AED = environment;
                func_00067b48();
            } else {
                D_80196AED = func_00067600(D_801976D9) - 1;
                func_00067b48();
            }
        }
    } else {
        D_80196AED = func_00067600(D_801976D9) - 1;
        func_00067b48();
    }
    cutscene_prepare_text_and_panels();
    return 0;
}

/* Both views of the battle loader template start with four zero words. */
ResourceArchiveTemplate g_battle_archive_template = { { 0, 0, 0, 0 } };
static u32 sArchivePadding = 0;
