/*
 * Soldier sprites for the scenario rewards panel. SprRec holds the model resources
 * while two animation lists and their shared SprFrame images are built for each
 * SprSet. D_8021C9E8 owns the selector data used by both sides.
 *
 * To change the animation, check the command lengths in D_8021C800, the frame IDs
 * and the timing bytes together. Each list holds 16 slots and the set holds 16
 * distinct frames. Soldier awards and the displayed count are handled
 * outside this renderer.
 */

#include "common/bcopy.h"
#include "game/combat_draw_commands.h"
#include "game/scenario_1b_scene.h"
#include "game/scenario_1b_sprite.h"

typedef struct {
    u8 magic0, magic1, field_02, flags;
    u16 width, height;
} ImageHeader;

typedef struct {
    u16 sec0;
    u16 unk02;
    u16 sec1;
    u8 unk06[0x10];
    u16 size;
} TblHdr;

extern u8 D_80187C59[][72];
extern u8 *D_8021C9E0;
u8 *D_8021C9E4;
extern u8 D_8021C800[];
extern TblHdr *D_8021C9E8;

void *func_00001330(unsigned int size);
void *func_000016C4(void *ptr);
void *resource_alloc(u32);
void *resource_free(void *);
s32 equipment_get_element(s32);
void *resource_load_decompressed(u32);
u32 resource_read_header_size(u32);
void *resource_dma_read(void *, u32);
void bzero(void *p, s32 n);
u32 D_8009DAF4(u32 handle);
void *D_8009DBB8(void *dst, u32 handle);

/* === Texture pages and planes === */

/* Locate a page by skipping earlier records, returning null if no such page exists. */
u8 *func_001B7630(u8 *texture, u32 page)
{
    u32 width;
    s32 height;
    u32 pixel_bytes;
    u32 alpha_bytes;
    u32 offset;
    u32 page_index;
    u8 *record;
    u8 format;
    u8 flags;
    if (texture == 0) {
        return 0;
    }
    format = ((ImageHeader *)texture)->flags;
    width = ((ImageHeader *)texture)->width;
    height = ((ImageHeader *)texture)->height;
    /* Format masks 2 and 4 select word and indexed color. Otherwise use halfwords. */
    if (format & 2) {
        pixel_bytes = ((width + 3) >> 2 << 4) * height;
        alpha_bytes = 0;
    } else if (format & 4) {
        pixel_bytes = ((width + 7) >> 3 << 3) * height;
        if (format & 1) {
            alpha_bytes = ((width + 15) >> 4 << 3) * height;
        } else {
            alpha_bytes = pixel_bytes;
        }
    } else {
        pixel_bytes = ((width + 3) >> 2 << 3) * height;
        if (format & 1) {
            alpha_bytes = ((width + 15) >> 4 << 3) * height;
        } else {
            alpha_bytes = ((width + 7) >> 3 << 3) * height;
        }
    }
    /*
     * The texture header stores page count at byte 2. Each page has its
     * own eight byte header.
     */
    offset = 8;
    record = texture + 8;
    for (page_index = 0; page_index < ((ImageHeader *)texture)->field_02; page_index++) {
        if (page_index == page) {
            return record;
        }
        flags = ((ImageHeader *)record)->flags;
        offset += 8;
        /*
         * Page masks 1, 2 and 4 include color, alpha and a 512 byte
         * palette in that order.
         */
        if (flags & 1) {
            offset += pixel_bytes;
        }
        if (flags & 2) {
            offset += alpha_bytes;
        }
        if (flags & 4) {
            offset += 0x200;
        }
        record = texture + offset;
    }
    return 0;
}

/* Return the alpha plane after any color data, or null if absent. */
u8 *scenario_end_get_sprite_alpha_plane(u8 *texture, u32 page)
{
    u8 *record = func_001B7630(texture, page);
    u16 width;
    s32 height;
    s32 stride;
    if (record == 0) {
        return 0;
    }
    width = ((ImageHeader *)texture)->width;
    height = ((ImageHeader *)texture)->height;
    if (((ImageHeader *)record)->flags & 2) {
        if (!(((ImageHeader *)record)->flags & 1)) {
            return record + 8;
        }
        if (((ImageHeader *)texture)->flags & 2) {
            stride = ((u32)(width + 3) >> 2) << 4;
        } else if (((ImageHeader *)texture)->flags & 4) {
            stride = ((u32)(width + 7) >> 3) << 3;
        } else {
            stride = ((u32)(width + 3) >> 2) << 3;
        }
        return record + (stride * height + 8);
    }
    return 0;
}

/* Skip the stored color and alpha planes to find the optional palette. */
static u8 *func_001B7800(u8 *desc, u32 index)
{
    u32 width = ((ImageHeader *)desc)->width;
    u32 height = ((ImageHeader *)desc)->height;
    u8 *tex = func_001B7630(desc, index);
    u32 off;
    if (tex == 0) {
        return 0;
    }
    off = 8;
    if (((ImageHeader *)tex)->flags & 1) {
        if (((ImageHeader *)desc)->flags & 2) {
            off = height * (((width + 3) >> 2) << 4) + 8;
        } else if (((ImageHeader *)desc)->flags & 4) {
            off = height * (((width + 7) >> 3) << 3) + 8;
        } else {
            off = height * (((width + 3) >> 2) << 3) + 8;
        }
    }
    if (((ImageHeader *)tex)->flags & 2) {
        if (((ImageHeader *)desc)->flags & 1) {
            off += height * (((width + 15) >> 4) << 3);
        } else {
            off += height * (((width + 7) >> 3) << 3);
        }
    }
    if (((ImageHeader *)tex)->flags & 4) {
        return tex + off;
    }
    return 0;
}

/* Return the color bytes immediately after the page header, or null if absent. */
static inline u8 *primary_data(u8 *texture, u32 page)
{
    ImageHeader *record = (ImageHeader *)func_001B7630(texture, page);

    if (record == 0)
        return 0;
    if (record->flags & 1)
        return (u8 *)(record + 1);
    return 0;
}

/* === Page reconstruction === */

/* Decode one page into a new single page texture, following byte 2 to its base. */
u8 *scenario_end_decode_sprite_page(u8 *texture, u32 index)
{
    u8 format = ((ImageHeader *)texture)->flags;
    u32 width = ((ImageHeader *)texture)->width;
    u32 height = ((ImageHeader *)texture)->height;
    s32 pitch;
    s32 alpha_pitch;
    s32 pixel_bytes;
    s32 alpha_bytes;
    s32 size;
    u8 *record;
    s32 delta_size;
    u8 *out;
    u8 *base;
    u8 *header;
    u8 record_flags;
    u32 x;
    u32 y;
    u16 half;
    if (format & 2) {
        pitch = ((u32)(width + 3) >> 2) * 16;
        alpha_pitch = 0;
    } else if (format & 4) {
        pitch = ((u32)(width + 7) >> 3) * 8;
        if (format & 1) {
            alpha_pitch = ((u32)(width + 15) >> 4) * 8;
        } else {
            alpha_pitch = pitch;
        }
    } else {
        pitch = ((u32)(width + 3) >> 2) * 8;
        if (format & 1) {
            alpha_pitch = ((u32)(width + 15) >> 4) * 8;
        } else {
            alpha_pitch = ((u32)(width + 7) >> 3) * 8;
        }
    }
    pixel_bytes = pitch * height;
    record = func_001B7630(texture, index);
    alpha_bytes = alpha_pitch * height;
    /* A page that names itself is the base case. Renumber its copy as page zero. */
    if (index == ((ImageHeader *)record)->field_02) {
        record_flags = ((ImageHeader *)record)->flags;
        size = 0x10;
        if (record_flags & 1) {
            size = pixel_bytes + 0x10;
        }
        if (record_flags & 2) {
            size += alpha_bytes;
        }
        if (record_flags & 4) {
            size += 0x200;
        }
        out = func_00001330(size);
        bcopy(texture, out, 8);
        out[2] = 1;
        bcopy(record, out + 8, size - 8);
        out[10] = 0;
        return out;
    }
    /* Every reference chain must reach a valid page that names itself. */
    base = scenario_end_decode_sprite_page(texture, ((ImageHeader *)record)->field_02);
    record_flags = ((ImageHeader *)record)->flags;
    delta_size = 0x10;
    if (record_flags & 1) {
        delta_size = pixel_bytes + 0x10;
    }
    if (record_flags & 2) {
        delta_size += alpha_bytes;
    }
    if (record_flags & 4) {
        delta_size += 0x200;
    }
    out = func_00001330(delta_size);
    bcopy(texture, out, 8);
    header = out + 8;
    out[2] = 1;
    bcopy(record, header, 8);
    out[10] = 0;
    format = ((ImageHeader *)texture)->flags;
    if (format & 2) {
        u8 *src;
        u8 *prev;
        u8 *dst;
        src = primary_data(texture, index);
        prev = primary_data(base, 0);
        dst = primary_data(out, 0);
        for (y = 0; y < height; y++) {
            for (x = 0; x < width; x++) {
                /* Word deltas use XOR. */
                ((u32 *)dst)[x] = ((u32 *)prev)[x] ^ ((u32 *)src)[x];
            }
            dst += pitch;
            prev += pitch;
            src += pitch;
        }
    } else if (format & 4) {
        u8 *src;
        u8 *ssrc;
        u8 *prev;
        u8 *sprev;
        u8 *dst;
        u8 *sdst;
        src = primary_data(texture, index);
        ssrc = scenario_end_get_sprite_alpha_plane(texture, index);
        prev = primary_data(base, 0);
        sprev = scenario_end_get_sprite_alpha_plane(base, 0);
        dst = primary_data(out, 0);
        sdst = scenario_end_get_sprite_alpha_plane(out, 0);
        record_flags = header[3];
        if (record_flags & 1) {
            /*
             * For indexed and halfword color, bit 3 selects a copy over
             * subtraction from the base.
             */
            if (record_flags & 8) {
                for (y = 0; y < height; y++) {
                    for (x = 0; x < width; x++) {
                        dst[x] = src[x];
                    }
                    dst += pitch;
                    src += pitch;
                }
            } else {
                for (y = 0; y < height; y++) {
                    for (x = 0; x < width; x++) {
                        dst[x] = prev[x] - src[x];
                    }
                    dst += pitch;
                    prev += pitch;
                    src += pitch;
                }
            }
        }
        if (header[3] & 2) {
            if (((ImageHeader *)texture)->flags & 1) {
                /*
                 * Subtract alpha nibbles independently, rounding the byte
                 * count up for odd widths.
                 */
                half = (width + 1) >> 1;
                for (y = 0; y < height; y++) {
                    for (x = 0; x < half; x++) {
                        u8 hi = ((sprev[x] & 0xF0) - (ssrc[x] & 0xF0)) & ~0xF;
                        u8 lo = ((sprev[x] & 0xF) - (ssrc[x] & 0xF)) & 0xF;
                        sdst[x] = lo | hi;
                    }
                    sdst += alpha_pitch;
                    sprev += alpha_pitch;
                    ssrc += alpha_pitch;
                }
            } else {
                for (y = 0; y < height; y++) {
                    for (x = 0; x < width; x++) {
                        sdst[x] = sprev[x] - ssrc[x];
                    }
                    sdst += alpha_pitch;
                    sprev += alpha_pitch;
                    ssrc += alpha_pitch;
                }
            }
        }
        /* Indexed pages carry their own palette when mask 4 is present. */
        if (header[3] & 4) {
            bcopy(func_001B7800(texture, index), func_001B7800(out, 0), 0x200);
        }
    } else if (!(format & 6)) {
        u8 *src;
        u8 *ssrc;
        u8 *prev;
        u8 *sprev;
        u8 *dst;
        u8 *sdst;
        src = primary_data(texture, index);
        ssrc = scenario_end_get_sprite_alpha_plane(texture, index);
        prev = primary_data(base, 0);
        sprev = scenario_end_get_sprite_alpha_plane(base, 0);
        dst = primary_data(out, 0);
        sdst = scenario_end_get_sprite_alpha_plane(out, 0);
        record_flags = header[3];
        if (record_flags & 1) {
            if (record_flags & 8) {
                for (y = 0; y < height; y++) {
                    for (x = 0; x < width; x++) {
                        ((u16 *)dst)[x] = ((u16 *)src)[x];
                    }
                    dst += pitch;
                    src += pitch;
                }
            } else {
                for (y = 0; y < height; y++) {
                    for (x = 0; x < width; x++) {
                        ((u16 *)dst)[x] = ((u16 *)prev)[x] - ((u16 *)src)[x];
                    }
                    dst += pitch;
                    src += pitch;
                    prev += pitch;
                }
            }
        }
        if (header[3] & 2) {
            if (((ImageHeader *)texture)->flags & 1) {
                half = (width + 1) >> 1;
                for (y = 0; y < height; y++) {
                    for (x = 0; x < half; x++) {
                        u8 hi = ((sprev[x] & 0xF0) - (ssrc[x] & 0xF0)) & ~0xF;
                        u8 lo = ((sprev[x] & 0xF) - (ssrc[x] & 0xF)) & 0xF;
                        sdst[x] = lo | hi;
                    }
                    sdst += alpha_pitch;
                    sprev += alpha_pitch;
                    ssrc += alpha_pitch;
                }
            } else {
                for (y = 0; y < height; y++) {
                    for (x = 0; x < width; x++) {
                        sdst[x] = sprev[x] - ssrc[x];
                    }
                    sdst += alpha_pitch;
                    sprev += alpha_pitch;
                    ssrc += alpha_pitch;
                }
            }
        }
    }
    func_000016C4(base);
    return out;
}

/* Place each five bit component high in its byte and expand bit 0 to full alpha. */
static inline u32 expand_pixel(u32 pixel)
{
    u32 result = ((u32)(pixel & 0xF800) << 16) | ((u32)(pixel & 0x07C0) << 13);
    result |= (pixel & 0x003E) << 10;
    if (pixel & 1)
        result |= 0xFF;
    return result;
}

/* Use the separate alpha value with the same five bit color components. */
static inline u32 expand_alpha(u32 pixel, u32 alpha)
{
    u32 result =
        ((u32)(pixel & 0xF800) << 16) | ((u32)(pixel & 0x07C0) << 13) | ((u32)(pixel & 0x003E) << 10);
    result |= alpha;
    return result;
}

/* Expand indexed or halfword color and alpha into a newly allocated RGBA image. */
u8 *scenario_end_expand_sprite_page_rgba(u8 *input, u32 page, u16 *table, u8 *attribute)
{
    ImageHeader *source = (ImageHeader *)scenario_end_decode_sprite_page(input, page);
    s32 color_pitch;
    u32 width, height;
    s32 output_pitch, alpha_pitch;
    ImageHeader *result;
    s32 output_bytes;
    u32 *destination;
    u32 x, y;

    if (source == 0)
        return 0;
    if (attribute != 0)
        *attribute = ((u8 *)source)[12];
    width = source->width;
    height = source->height;
    /* Round each output row to four pixels per 16 byte group. */
    output_pitch = ((width + 3) >> 2) * 16;
    output_bytes = output_pitch * (s32)height;
    if (source->flags & 2) {
        color_pitch = output_pitch;
        alpha_pitch = 0;
    } else if (source->flags & 4) {
        color_pitch = ((width + 7) >> 3) * 8;
        if (source->flags & 1)
            alpha_pitch = ((width + 15) >> 4) * 8;
        else
            alpha_pitch = color_pitch;
    } else {
        color_pitch = ((width + 3) >> 2) * 8;
        if (source->flags & 1)
            alpha_pitch = ((width + 15) >> 4) * 8;
        else
            alpha_pitch = ((width + 7) >> 3) * 8;
    }
    result = resource_alloc(output_bytes + 8);
    result->magic0 = 0x36;
    result->magic1 = 0x34;
    result->field_02 = 0;
    result->flags = 3;
    result->width = width;
    result->height = height;
    destination = (u32 *)(result + 1);
    /* Source format mask 2 skips the pixel fill even though storage was allocated. */
    if (!(source->flags & 2)) {
        if (source->flags & 4) {
            u8 *primary;
            u8 *alpha;
            primary = primary_data((u8 *)source, 0);
            alpha = scenario_end_get_sprite_alpha_plane((u8 *)source, 0);
            if (source->flags & 1) {
                for (y = 0; y < height; y++) {
                    /*
                     * Repeat each alpha nibble in both halves of its
                     * byte, high nibble first.
                     */
                    for (x = 0; x < width; x += 2) {
                        u32 pixel = expand_pixel(table[primary[x]]);
                        u32 high_alpha;
                        u32 low_alpha;
                        u32 second_pixel;
                        pixel &= 0xFFFFFF00;
                        high_alpha = alpha[x >> 1] & 0xF0;
                        pixel |= high_alpha;
                        pixel |= high_alpha >> 4;
                        destination[x] = pixel;
                        second_pixel = expand_pixel(table[primary[x + 1]]);
                        second_pixel &= 0xFFFFFF00;
                        low_alpha = alpha[x >> 1] & 0x0F;
                        destination[x + 1] = second_pixel | (low_alpha << 4) | low_alpha;
                    }
                    destination = (u32 *)((u8 *)destination + output_pitch);
                    primary += color_pitch;
                    alpha += alpha_pitch;
                }
            } else {
                for (y = 0; y < height; y++) {
                    for (x = 0; x < width; x++) {
                        u32 pixel = expand_pixel(table[primary[x]]);
                        destination[x] = (pixel & 0xFFFFFF00) | alpha[x];
                    }
                    destination = (u32 *)((u8 *)destination + output_pitch);
                    primary += color_pitch;
                    alpha += alpha_pitch;
                }
            }
        } else {
            u16 *primary;
            u8 *alpha;
            primary = (u16 *)primary_data((u8 *)source, 0);
            alpha = scenario_end_get_sprite_alpha_plane((u8 *)source, 0);
            if (source->flags & 1) {
                for (y = 0; y < height; y++) {
                    for (x = 0; x < width; x += 2) {
                        u32 pixel = expand_pixel(primary[x]);
                        u32 high_alpha;
                        u32 low_alpha;
                        u32 second_pixel;
                        pixel &= 0xFFFFFF00;
                        high_alpha = alpha[x >> 1] & 0xF0;
                        pixel |= high_alpha;
                        pixel |= high_alpha >> 4;
                        destination[x] = pixel;
                        second_pixel = expand_pixel(primary[x + 1]);
                        second_pixel &= 0xFFFFFF00;
                        low_alpha = alpha[x >> 1] & 0x0F;
                        destination[x + 1] = second_pixel | (low_alpha << 4) | low_alpha;
                    }
                    destination = (u32 *)((u8 *)destination + output_pitch);
                    primary = (u16 *)((u8 *)primary + color_pitch);
                    alpha += alpha_pitch;
                }
            } else {
                for (y = 0; y < height; y++) {
                    u16 *color_pixel = (u16 *)primary;
                    u8 *alpha_pixel = alpha;
                    for (x = 0; x < width; x += 2) {
                        destination[x] = expand_alpha(*color_pixel++, *alpha_pixel++);
                        destination[x + 1] = expand_alpha(*color_pixel++, *alpha_pixel++);
                    }
                    destination = (u32 *)((u8 *)destination + output_pitch);
                    primary = (u16 *)((u8 *)primary + color_pitch);
                    alpha += alpha_pitch;
                }
            }
        }
    }
    resource_free(source);
    return (u8 *)result;
}

/* === Model selectors and frames === */

/* Use the top four selector bits as the page for cells with mode zero. */
static inline u32 model_kind(s32 primary, s32 secondary, s32 variant, s32 side)
{
    if (D_80187C59[primary][0] == secondary)
        return ((u16 *)D_8021C9E0)[primary * 4 + variant * 2 + side] >> 12;
    return ((u16 *)D_8021C9E0)[secondary * 4 + variant * 2 + side] >> 12;
}

/* Convert a part scale with ten fractional bits to float. */
static inline float part_scale(u16 value) { return (value >> 10) + (value & 0x3FF) / 1024.0f; }

/* Load one frame and its images into entry, returning null for an invalid index. */
SprFrame *scenario_end_load_sprite_frame(SprFrame *entry, SprRec *model, s32 primary, s32 secondary, s32 variant,
                        s32 side, s32 palette, u32 index)
{
    u32 *offsets = model->res44;
    u16 *record;
    u32 i;
    u32 page = 0;

    /* The first byte offset also gives the size of the offset array. */
    if (index >= offsets[0] / 4)
        return 0;
    entry->idx = index;
    record = (u16 *)((u8 *)offsets + offsets[index]);
    /*
     * The frame starts with its part count. SprFrame declares space for one part and
     * one image pointer.
     */
    entry->n = *record++;
    for (i = 0; i < entry->n; i++) {
        u32 id = record[0];
        u8 *descriptor;
        u8 *frame;
        u16 *colors;

        /*
         * Each part uses eight halfwords. Only its X and Y
         * offsets are read as signed.
         */
        entry->part[i].cell = id;
        entry->part[i].x = (s16)record[1];
        entry->part[i].y = (s16)record[2];
        entry->part[i].w = record[3];
        entry->part[i].h = record[4];
        entry->part[i].z = record[5];
        entry->part[i].u = part_scale(record[6]);
        entry->part[i].v = part_scale(record[7]);
        record += 8;
        /* Modes 0, 1 and 2 select by model, palette lookup or equipment element. */
        switch (model->bytes48[id]) {
        case 0:
            page = model_kind(primary, secondary, variant, side);
            break;
        case 1:
            page = ((u8 *)D_8021C9E4)[palette];
            break;
        case 2:
            page = (u8)equipment_get_element((u16)palette);
            break;
        }
        /*
         * Four shared chunks precede the cell images. Each
         * color bank has 256 entries.
         */
        descriptor = resource_load_decompressed(model->chunks[id + 4]);
        colors = (u16 *)model->res50 + model->bytes4C[id] * 256;
        if (page >= descriptor[2])
            page = 0;
        frame = scenario_end_expand_sprite_page_rgba(descriptor, page, colors, 0);
        entry->img[i] = frame;
        resource_free(descriptor);
    }
    return entry;
}

/* Read one of four selectors per class using variant and side. */
static inline u16 model_selector(s32 primary, s32 secondary, s32 variant, s32 side)
{
    if (D_80187C59[primary][0] == secondary)
        return ((u16 *)D_8021C9E0)[primary * 4 + variant * 2 + side];
    return ((u16 *)D_8021C9E0)[secondary * 4 + variant * 2 + side];
}

/* Extract the model kind from the top four selector bits. */
static inline u8 model_kind_byte(s32 primary, s32 secondary, s32 variant, s32 side)
{
    if (D_80187C59[primary][0] == secondary)
        return ((u16 *)D_8021C9E0)[primary * 4 + variant * 2 + side] >> 12;
    return ((u16 *)D_8021C9E0)[secondary * 4 + variant * 2 + side] >> 12;
}

/* Load the selected model, returning null on ID zero or a null chunk array. */
SprRec *scenario_end_load_sprite_model(SprRec *model, s32 primary, s32 secondary, s32 variant, s32 side, s32 palette)
{
    u32 *handles;
    u32 *layout;
    u32 pointer_bytes, index_bytes, size;
    u8 *next;

    /* Low 12 bits give a one based handle index. Zero has no model. */
    model->id = model_selector(primary, secondary, variant, side) & 0xFFF;
    if (!model->id)
        return 0;
    handles = resource_alloc(resource_read_header_size(0x3B6CD0));
    resource_dma_read(handles, 0x3B6CD0);
    model->chunk = handles[model->id - 1];
    model->chunks = resource_alloc(resource_read_header_size(model->chunk));
    if (!model->chunks) {
        resource_free(handles);
        return 0;
    }
    resource_dma_read(model->chunks, model->chunk);
    resource_free(handles);
    model->res44 = resource_load_decompressed(model->chunks[0]);
    model->res40 = resource_load_decompressed(model->chunks[1]);
    layout = resource_load_decompressed(model->chunks[2]);
    model->res50 = resource_load_decompressed(model->chunks[3]);
    model->kind = model_kind_byte(primary, secondary, variant, side);
    model->byte10 = ((u8 *)D_8021C9E4)[palette];
    model->byte14 = (u8)equipment_get_element((u16)palette);
    model->count = layout[0];
    model->hdr1C = layout[1];
    model->hdr20 = layout[2];
    model->hdr24 = layout[3];
    /* Align the pointer array and four byte arrays individually to eight bytes. */
    index_bytes = (model->count + 7) & ~7U;
    pointer_bytes = (model->count * sizeof(void *) + 7) & ~7U;
    size = pointer_bytes + index_bytes + index_bytes + index_bytes + index_bytes;
    model->buf = resource_alloc(size);
    model->bufEnd = model->buf + size;
    next = model->buf;
    model->words = next;
    next += pointer_bytes;
    model->bytes48 = next;
    next += index_bytes;
    model->bytes3C = next;
    next += index_bytes;
    model->bytes4C = next;
    next += index_bytes;
    model->bytes38 = next;
    bzero(model->words, pointer_bytes);
    bzero(model->bytes3C, index_bytes);
    bzero(model->bytes38, index_bytes);
    bcopy(layout + 8, model->bytes48, model->count);
    bcopy((u8 *)layout + layout[7], model->bytes4C, model->count);
    resource_free(layout);
    return model;
}

/* === Animation lists and set lifetime === */

/* Build two lists for one side and decode each referenced frame only once. */
static void *func_001B8CDC(s32 primary, s32 secondary, s32 variant, s32 side, s32 palette)
{
    SprRec storage;
    SprRec *model;
    SprSet *set;
    u8 *base;
    u8 *command;
    u8 count;
    u32 i;
    model = scenario_end_load_sprite_model(&storage, primary, secondary, variant, side, palette);
    if (model == 0) {
        return 0;
    }
    set = func_00001330(sizeof(SprSet));
    bzero(set, sizeof(SprSet));
    base = model->res40;
    {
        u32 j;
        /* List 0 starts at the offset stored at +0x14. List 1 uses the offset at +0. */
        command = base + *(u32 *)(base + 0x14);
        count = *command++;
        for (i = 0; i < count; i++) {
            /*
             * Only command 1 adds a slot. Byte 1 is the frame ID. Shift byte 2 right
             * once for the delay.
             */
            if (*command == 1) {
                set->l[0].id[set->l[0].n] = command[1];
                set->l[0].v[set->l[0].n] = command[2] >> 1;
                for (j = 0; j < set->nFrames; j++) {
                    if (set->frames[j].idx == command[1]) {
                        break;
                    }
                }
                if (j >= set->nFrames) {
                    scenario_end_load_sprite_frame(&set->frames[set->nFrames], model, primary, secondary, variant, side, palette, command[1]);
                    set->nFrames++;
                }
                set->l[0].n++;
            }
            /* Advance by the command length even when no slot was added. */
            command += D_8021C800[*command];
        }
    }
    {
        u32 j;
        command = base + *(u32 *)base;
        count = *command++;
        for (i = 0; i < count; i++) {
            if (*command == 1) {
                set->l[1].id[set->l[1].n] = command[1];
                set->l[1].v[set->l[1].n] = command[2] >> 1;
                for (j = 0; j < set->nFrames; j++) {
                    if (set->frames[j].idx == command[1]) {
                        break;
                    }
                }
                if (j >= set->nFrames) {
                    scenario_end_load_sprite_frame(&set->frames[set->nFrames], model, primary, secondary, variant, side, palette, command[1]);
                    set->nFrames++;
                }
                set->l[1].n++;
            }
            command += D_8021C800[*command];
        }
    }
    {
        u32 k;
        for (k = 0; k < model->count; k++) {
            func_000016C4(((void **)model->words)[k]);
        }
    }
    func_000016C4(model->chunks);
    func_000016C4(model->res44);
    func_000016C4(model->res40);
    func_000016C4(model->res50);
    func_000016C4(model->buf);
    return set;
}

/* Split the selector table and return class 1 sets for side 1 followed by side 0. */
void **scenario_end_load_soldier_sprite_sets(void)
{
    TblHdr *source = func_00001330(D_8009DAF4(0x315736));
    void **sets;
    s32 one = 1;
    u32 offset;
    D_8009DBB8(source, 0x315736);
    D_8021C9E8 = func_00001330(source->size);
    bcopy(source, D_8021C9E8, source->size);
    offset = D_8021C9E8->sec0;
    D_8021C9E0 = (u8 *)D_8021C9E8 + offset;
    offset = D_8021C9E8->sec1;
    D_8021C9E4 = (u8 *)D_8021C9E8 + offset;
    func_000016C4(source);
    sets = func_00001330(8);
    bzero(sets, 8);
    sets[0] = func_001B8CDC(1, 1, 0, 1, one);
    sets[1] = func_001B8CDC(1, 1, 0, 0, one);
    return sets;
}

/* Free each cached image once through its frame, then release the set. */
static inline void free_sprite_set(SprSet *set)
{
    u32 i;
    u32 j;
    if (set != 0) {
        for (i = 0; i < set->nFrames; i++) {
            for (j = 0; j < set->frames[i].n; j++) {
                func_000016C4(set->frames[i].img[j]);
            }
        }
        func_000016C4(set);
    }
}

/* Release both sides, their pointer array and the shared selector table. */
void scenario_end_free_soldier_sprite_sets(u8 **s)
{
    free_sprite_set((SprSet *)s[0]);
    free_sprite_set((SprSet *)s[1]);
    func_000016C4(s);
    func_000016C4(D_8021C9E8);
    D_8021C9E8 = 0;
}

/* === Clipped sprite strips === */

#define MINIMUM(a, b) ((a) < (b) ? (a) : (b))
#define PAIR COMBAT_DRAW_PAIR
#define SYNC() PAIR(0xE7000000, 0)
#define QUARTER(x) ((s32)((u32)(x) << 2))
#define CLIPPED(x) ((u32)((s16)QUARTER(x) > 0 ? (s16)QUARTER(x) : 0) & 0xFFF)
#define POSITIVE(x) ((x) > 0 ? (x) : 0)
#define ADJUST(x) ((s16)QUARTER(x) * 8)
#define NEGATIVE(x) ((x) < 0 ? (x) : 0)
#define LEFT (x + frame->part[part].x)
#define TOP (y + row + frame->part[part].y)
#define RIGHT (LEFT + frame->part[part].w)
#define BOTTOM (TOP + rows)
#define MIRROR_RIGHT (x - frame->part[part].x)
#define MIRROR_LEFT (x - (width + frame->part[part].x))
#define LINE (((((s32)image->width * 2 + 7) >> 3) & 0x1FF) << 9)
#define END_X (((((u32)image->width - 1) * 4) & 0xFFF) << 12)

/* Return padded bytes per row for the expanded image format. */
static inline s32 image_pitch(ImageHeader *image)
{
    u32 format = image->flags;
    u32 width = image->width;
    if (format == 3)
        return ((width + 3) >> 2) << 4;
    if (format == 2)
        return ((width + 3) >> 2) << 3;
    if (format == 1)
        return ((width + 7) >> 3) << 3;
    return ((width + 15) >> 4) << 3;
}

/* Return the corresponding padded width in pixels. */
static inline s32 tile_width(ImageHeader *image)
{
    u32 format = image->flags;
    u32 width = image->width;
    if (format == 3)
        return ((width + 3) >> 2) << 2;
    if (format == 2)
        return ((width + 3) >> 2) << 2;
    if (format == 1)
        return ((width + 7) >> 3) << 3;
    return ((width + 15) >> 4) << 4;
}

/* Draw the frame named by list and slot at the supplied origin, optionally mirrored. */
void scenario_end_draw_sprite_frame(SprSet **sets, s32 list, s32 slot, s32 primary, s32 mirrored, s32 origin_x,
                   s32 origin_y)
{
    SprSet *set;
    SprFrame *frame;
    u32 part, row;
    if (primary)
        set = sets[0];
    else
        set = sets[1];
    if (list == 0) {
        for (part = 0; part < set->nFrames; part++) {
            if (set->frames[part].idx == set->l[0].id[slot])
                break;
        }
    } else {
        for (part = 0; part < set->nFrames; part++) {
            if (set->frames[part].idx == set->l[1].id[slot])
                break;
        }
    }
    frame = &set->frames[part];
    {
        s32 x = origin_x, y = origin_y;
        for (part = 0; part < frame->n; part++) {
            ImageHeader *image = frame->img[part];
            s32 pitch = image_pitch(image);
            s32 width = tile_width(image);
            /* Fit whole rows into 4096 bytes per strip. */
            s32 limit = 4096 / pitch;
            for (row = 0; row < frame->part[part].h; row += limit) {
                u32 rows, first_y;
                rows = MINIMUM(frame->part[part].h - row, (u32)limit);
                first_y = (row * 4) & 0xFFF;

                PAIR(0xFD180000 | ((width - 1) & 0xFFF), (u32)(image + 1));
                PAIR(0xF5180000 | LINE, 0x07000000);
                PAIR(0xE6000000, 0);
                PAIR(0xF4000000 | first_y, 0x07000000 | END_X | (((row + rows - 1) * 4) & 0xFFF));
                SYNC();
                PAIR(0xF5180000 | LINE, 0);
                PAIR(0xF2000000 | first_y, END_X | (((row + rows - 1) * 4) & 0xFFF));
                /*
                 * Mirroring reverses the X texture step and measures the left edge
                 * from padded width.
                 */
                if (mirrored) {
                    SYNC();
                    PAIR(0xE4000000 | (CLIPPED(MIRROR_RIGHT) << 12) | CLIPPED(BOTTOM),
                         (CLIPPED(MIRROR_LEFT) << 12) | CLIPPED(TOP));
                    PAIR(0xE1000000,
                         ((u32)(((s16)QUARTER(MIRROR_LEFT) < 0)
                                    ? ((width - 1) * 32) -
                                          POSITIVE(((s16)QUARTER(MIRROR_LEFT) * -1024) >> 7)
                                    : (u16)((width - 1) * 32))
                          << 16) |
                             (u16)((row << 5) - (QUARTER(TOP) < 0 ? NEGATIVE(ADJUST(TOP)) : 0)));
                    PAIR(0xF1000000, 0xFC000400);
                    SYNC();
                } else {
                    SYNC();
                    PAIR(0xE4000000 | (CLIPPED(RIGHT) << 12) | CLIPPED(BOTTOM),
                         (CLIPPED(LEFT) << 12) | CLIPPED(TOP));
                    PAIR(0xE1000000,
                         ((u32)(0 - ((s16)QUARTER(LEFT) < 0 ? NEGATIVE(ADJUST(LEFT)) : 0)) << 16) |
                             (u16)((row << 5) - (QUARTER(TOP) < 0 ? NEGATIVE(ADJUST(TOP)) : 0)));
                    PAIR(0xF1000000, 0x04000400);
                    SYNC();
                }
            }
        }
    }
}

#undef MINIMUM
#undef PAIR
#undef SYNC
#undef QUARTER
#undef CLIPPED
#undef POSITIVE
#undef ADJUST
#undef NEGATIVE
#undef LEFT
#undef TOP
#undef RIGHT
#undef BOTTOM
#undef MIRROR_RIGHT
#undef MIRROR_LEFT
#undef LINE
#undef END_X
