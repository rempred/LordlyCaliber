/*
 * Build character sprite tables from model parts and palette data.
 * Decode and tint frames, draw their tiles with func_00070988 and free
 * the table and its frame buffers with func_000708f0.
 */
#include "common/bcopy.h"
#include "game/combat_draw_commands.h"
#include "game/descriptor_10_resource_header.h"
#include "game/ovl01_sprite.h"
#include "game/sprite_sequence.h"

typedef Descriptor10ResourceHeader ImageHeader;
#define IMAGE_HEADER(data) ((ImageHeader *)(data))

void *D_8019A794;
u16 *D_8019A798;

extern void *D_8019A790;
extern u8 D_80187C59[][72];
static const u8 s_textA590[472];

const u8 *const D_8019A380 = s_textA590;

const u8 D_8019A384[88] = {
    0xF6, 0x00, 0xF2, 0xF6, 0xF3, 0xE8, 0x00, 0x02, 0xF7, 0x1E, 0x00, 0x02,
    0xF7, 0x1E, 0x01, 0x02, 0xF7, 0x1E, 0x01, 0x02, 0xF7, 0x1E, 0x02, 0x02,
    0xF7, 0x1E, 0x02, 0x02, 0xF7, 0x1E, 0x03, 0x02, 0xF7, 0x1E, 0x03, 0x02,
    0xF6, 0xFF, 0xF1, 0x02, 0x00, 0x04, 0x01, 0x04, 0x02, 0x04, 0x03, 0x04,
    0xF9, 0x14, 0x00, 0x02, 0xF7, 0xE2, 0x00, 0x02, 0xF7, 0xE2, 0x01, 0x02,
    0xF7, 0xE2, 0x01, 0x02, 0xF7, 0xE2, 0x02, 0x02, 0xF7, 0xE2, 0x02, 0x02,
    0xF7, 0xE2, 0x03, 0x02, 0xF7, 0xE2, 0x03, 0x01, 0xF6, 0x00, 0x03, 0x01,
    0xF0, 0x00, 0x00, 0x00,
};

const u8 D_8019A3DC[64] = {
    0xF6, 0x32, 0xF2, 0xFE, 0xF3, 0xF0, 0xF5, 0x03, 0x00, 0x01, 0xF7, 0x32,
    0x00, 0x01, 0xF7, 0x32, 0x00, 0x01, 0xF7, 0x32, 0x00, 0x01, 0xF6, 0xFF,
    0xF5, 0x03, 0x00, 0x02, 0xF5, 0x03, 0x00, 0x02, 0xF5, 0x02, 0x00, 0x03,
    0xF5, 0x01, 0x00, 0x02, 0xF5, 0xFF, 0x00, 0x01, 0xF5, 0xFF, 0x00, 0x11,
    0xF1, 0x04, 0xF7, 0xCE, 0x00, 0x01, 0xF9, 0x19, 0xF6, 0x00, 0x00, 0x01,
    0xF0, 0x00, 0x00, 0x00,
};

const u8 D_8019A41C[64] = {
    0xF6, 0x32, 0xF2, 0xFE, 0xF3, 0xF0, 0xF5, 0xFD, 0x00, 0x01, 0xF7, 0x32,
    0x00, 0x01, 0xF7, 0x32, 0x00, 0x01, 0xF7, 0x32, 0x00, 0x01, 0xF6, 0xFF,
    0xF5, 0xFD, 0x00, 0x02, 0xF5, 0xFD, 0x00, 0x02, 0xF5, 0x01, 0x00, 0x02,
    0xF5, 0x01, 0x00, 0x02, 0xF5, 0xFF, 0x00, 0x01, 0xF5, 0xFF, 0x00, 0x12,
    0xF1, 0x04, 0xF7, 0xCE, 0x00, 0x01, 0xF9, 0x19, 0xF6, 0x00, 0x00, 0x01,
    0xF0, 0x00, 0x00, 0x00,
};

const SpriteCommand D_8019A45C[2] = {
    { 1, 10 }, { 0xF8, 0 },
};

const SpriteCommand D_8019A460[2] = {
    { 2, 10 }, { 0xF8, 0 },
};

const SpriteCommand D_8019A464[4] = {
    { 0xF2, 241 }, { 0xF3, 39 }, { 3, 10 }, { 0xF8, 2 },
};

const SpriteCommand D_8019A46C[22] = {
    { 0xF1, 0 }, { 0xF2, 241 }, { 0xF3, 39 }, { 3, 1 }, { 0xF2, 242 },
    { 4, 1 }, { 0xF2, 246 }, { 0xF3, 41 }, { 5, 1 }, { 0xF2, 10 },
    { 0xF3, 40 }, { 6, 1 }, { 0xF2, 21 }, { 7, 1 }, { 0xF2, 22 },
    { 0xF3, 35 }, { 8, 1 }, { 0xF3, 29 }, { 9, 6 }, { 0xF1, 1 },
    { 0xF8, 18 }, { 0, 0 },
};

const SpriteCommand D_8019A498[22] = {
    { 0xF1, 0 }, { 0xF2, 22 }, { 0xF3, 29 }, { 9, 1 }, { 0xF3, 35 },
    { 8, 1 }, { 0xF2, 21 }, { 0xF3, 40 }, { 7, 1 }, { 0xF2, 10 },
    { 6, 1 }, { 0xF2, 246 }, { 0xF3, 41 }, { 5, 1 }, { 0xF2, 241 },
    { 0xF2, 242 }, { 4, 1 }, { 0xF3, 39 }, { 3, 39 }, { 0xF1, 1 },
    { 0xF8, 18 }, { 0, 0 },
};

const SpriteCommand D_8019A4C4[6] = {
    { 0, 11 }, { 1, 1 }, { 0, 2 }, { 1, 10 }, { 0xF8, 3 },
    { 0, 0 },
};

const SpriteCommand D_8019A4D0[6] = {
    { 0, 11 }, { 2, 1 }, { 0, 2 }, { 2, 10 }, { 0xF8, 3 },
    { 0, 0 },
};

const SpriteCommand D_8019A4DC[38] = {
    { 0xF1, 0 }, { 0xF3, 16 }, { 10, 2 }, { 0xF3, 0 }, { 11, 1 },
    { 0xF3, 240 }, { 11, 1 }, { 0xF3, 242 }, { 11, 1 }, { 0xF3, 244 },
    { 11, 1 }, { 0xF3, 246 }, { 11, 1 }, { 0xF3, 248 }, { 11, 1 },
    { 0xF3, 250 }, { 11, 1 }, { 0xF3, 252 }, { 11, 1 }, { 0xF3, 254 },
    { 11, 1 }, { 0xF2, 22 }, { 0xF3, 29 }, { 9, 1 }, { 0xF2, 0 },
    { 0xF3, 16 }, { 10, 1 }, { 0xF3, 0 }, { 11, 1 }, { 0xF2, 22 },
    { 0xF3, 29 }, { 9, 1 }, { 0xF1, 1 }, { 9, 16 }, { 0xF1, 2 },
    { 9, 10 }, { 0xF8, 35 }, { 0, 0 },
};

const SpriteCommand D_8019A528[8] = {
    { 0xF1, 0 }, { 0xF5, 1 }, { 1, 1 }, { 0xF3, 0 }, { 0xF1, 1 },
    { 1, 1 }, { 0xF8, 5 }, { 0, 0 },
};

const SpriteCommand D_8019A538[6] = {
    { 0xF1, 0 }, { 2, 8 }, { 3, 33 }, { 0, 1 }, { 0xF8, 3 },
    { 0, 0 },
};

const SpriteCommand D_8019A544[8] = {
    { 0, 5 }, { 1, 4 }, { 2, 4 }, { 3, 5 }, { 2, 4 },
    { 1, 4 }, { 0xF8, 0 }, { 0, 0 },
};

const SpriteCommand D_8019A554[8] = {
    { 1, 4 }, { 2, 4 }, { 3, 5 }, { 2, 4 }, { 1, 4 },
    { 0, 5 }, { 0xF8, 0 }, { 0, 0 },
};

static const u32 s_padA564[3] = { 0 };

static const u8 D_8019A570[32] = {
    1, 3, 3, 2, 2, 2, 1, 1, 1, 1, 1, 1, 4, 3, 3, 2,
    3, 3, 3, 3, 3, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

/* Shift-JIS text, followed by the original NUL padding. */
static const u8 s_textA590[472] = {
    0x89, 0xEF, 0x8E, 0xD0, 0x8A, 0x54, 0x97, 0x76, 0x81, 0x40, 0x89, 0xEF,
    0x8E, 0xD0, 0x96, 0xBC, 0x81, 0x97, 0x81, 0x40, 0x8A, 0x94, 0x8E, 0xAE,
    0x89, 0xEF, 0x8E, 0xD0, 0x81, 0x40, 0x83, 0x4E, 0x83, 0x47, 0x83, 0x58,
    0x83, 0x67, 0x81, 0x97, 0x8F, 0xA4, 0x95, 0x69, 0x83, 0x75, 0x83, 0x89,
    0x83, 0x93, 0x83, 0x68, 0x96, 0xBC, 0x81, 0x97, 0x81, 0x40, 0x83, 0x4E,
    0x83, 0x47, 0x83, 0x58, 0x83, 0x67, 0x81, 0x40, 0x82, 0x70, 0x82, 0x74,
    0x82, 0x64, 0x82, 0x72, 0x82, 0x73, 0x81, 0x97, 0x8F, 0x8A, 0x8D, 0xDD,
    0x92, 0x6E, 0x81, 0x97, 0x81, 0x40, 0x93, 0x8C, 0x8B, 0x9E, 0x93, 0x73,
    0x90, 0xA2, 0x93, 0x63, 0x92, 0x4A, 0x8B, 0xE6, 0x8B, 0xCA, 0x90, 0xEC,
    0x91, 0xE4, 0x82, 0x51, 0x81, 0x7C, 0x82, 0x50, 0x82, 0x52, 0x81, 0x7C,
    0x82, 0x51, 0x81, 0x97, 0x81, 0x40, 0x8B, 0xCA, 0x90, 0xEC, 0x91, 0xE4,
    0x93, 0x8C, 0x8B, 0x7D, 0x83, 0x72, 0x83, 0x8B, 0x82, 0x51, 0x82, 0x65,
    0x81, 0x97, 0x90, 0xDD, 0x97, 0xA7, 0x81, 0x97, 0x81, 0x40, 0x82, 0x50,
    0x82, 0x58, 0x82, 0x57, 0x82, 0x57, 0x94, 0x4E, 0x82, 0x56, 0x8C, 0x8E,
    0x81, 0x97, 0x8E, 0x91, 0x96, 0x7B, 0x8B, 0xE0, 0x81, 0x97, 0x81, 0x40,
    0x82, 0x52, 0x82, 0x4F, 0x82, 0x4F, 0x82, 0x4F, 0x96, 0x9C, 0x89, 0x7E,
    0x81, 0x97, 0x96, 0xF0, 0x88, 0xF5, 0x81, 0x97, 0x81, 0x40, 0x91, 0xE3,
    0x95, 0x5C, 0x8E, 0xE6, 0x92, 0xF7, 0x96, 0xF0, 0x8E, 0xD0, 0x92, 0xB7,
    0x81, 0x40, 0x93, 0xBF, 0x90, 0xEC, 0x90, 0xBD, 0x81, 0x97, 0x81, 0x40,
    0x8E, 0xE6, 0x92, 0xF7, 0x96, 0xF0, 0x81, 0x40, 0x8F, 0xAC, 0x97, 0xD1,
    0x96, 0xAB, 0x81, 0x97, 0x81, 0x40, 0x91, 0x8A, 0x92, 0x6B, 0x96, 0xF0,
    0x81, 0x40, 0x94, 0xAA, 0x8A, 0xAA, 0x97, 0xB4, 0x88, 0xEA, 0x81, 0x97,
    0x8E, 0xD0, 0x88, 0xF5, 0x90, 0x94, 0x81, 0x97, 0x81, 0x40, 0x82, 0x52,
    0x82, 0x4F, 0x96, 0xBC, 0x81, 0x69, 0x95, 0xBD, 0x90, 0xAC, 0x82, 0x58,
    0x94, 0x4E, 0x82, 0x50, 0x82, 0x51, 0x8C, 0x8E, 0x82, 0x50, 0x93, 0xFA,
    0x8C, 0xBB, 0x8D, 0xDD, 0x81, 0x6A, 0x81, 0x97, 0x94, 0x4E, 0x8F, 0xA4,
    0x8D, 0x82, 0x81, 0x97, 0x81, 0x40, 0x82, 0x56, 0x89, 0xAD, 0x82, 0x52,
    0x82, 0x4F, 0x82, 0x4F, 0x82, 0x4F, 0x96, 0x9C, 0x89, 0x7E, 0x81, 0x69,
    0x31, 0x39, 0x39, 0x37, 0x94, 0x4E, 0x93, 0x78, 0x8E, 0xC0, 0x90, 0xD1,
    0x81, 0x6A, 0x81, 0x97, 0x8E, 0xE5, 0x97, 0x76, 0x8E, 0xE6, 0x88, 0xF8,
    0x8B, 0xE2, 0x8D, 0x73, 0x81, 0x97, 0x81, 0x40, 0x93, 0x8C, 0x8B, 0x9E,
    0x8E, 0x4F, 0x95, 0x48, 0x8B, 0xE2, 0x8D, 0x73, 0x81, 0x40, 0x97, 0x70,
    0x89, 0xEA, 0x8E, 0x78, 0x93, 0x58, 0x81, 0x97, 0x81, 0x40, 0x93, 0xFA,
    0x96, 0x7B, 0x8B, 0xBB, 0x8B, 0xC6, 0x8B, 0xE2, 0x8D, 0x73, 0x81, 0x40,
    0x93, 0x8C, 0x8B, 0x9E, 0x8E, 0x78, 0x93, 0x58, 0x81, 0x97, 0x81, 0x40,
    0x8F, 0x5A, 0x97, 0x46, 0x8B, 0xE2, 0x8D, 0x73, 0x81, 0x40, 0x8C, 0xD5,
    0x83, 0x6D, 0x96, 0xE5, 0x8E, 0x78, 0x93, 0x58, 0x81, 0x97, 0x81, 0x40,
    0x8F, 0x5A, 0x97, 0x46, 0x90, 0x4D, 0x91, 0xF5, 0x8B, 0xE2, 0x8D, 0x73,
    0x81, 0x40, 0x8F, 0x61, 0x92, 0x4A, 0x8E, 0x78, 0x93, 0x58, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,
};

u32 resource_read_header_size(u32 handle);
void *resource_dma_read(void *dst, u32 handle);
void *resource_alloc(unsigned int);
void *resource_free(void *ptr);
s32 equipment_get_element(s32);
void *resource_load_decompressed(u32);
void bzero(void *, s32);

void func_0006e810(void) {
    u16 *resource = resource_alloc(resource_read_header_size(0x315736));
    u32 offset;
    resource_dma_read(resource, 0x315736);
    D_8019A798 = resource_alloc(resource[0x16 / 2]);
    bcopy(resource, D_8019A798, resource[0x16 / 2]);
    offset = D_8019A798[0];
    D_8019A790 = (u8 *)D_8019A798 + offset;
    offset = D_8019A798[2];
    D_8019A794 = (u8 *)D_8019A798 + offset;
    resource_free(resource);
}

void func_0006e8a8(void)
{
    resource_free(D_8019A798);
    D_8019A798 = 0;
}

u8 *func_0006e8d4(u8 *data, u32 page) {
    u32 width;
    s32 height;
    u32 primary_bytes;
    u32 secondary_bytes;
    u32 offset;
    u32 i;
    u8 *entry;
    u8 flags;
    u8 entry_flags;
    if (data == 0) {
        return 0;
    }
    flags = IMAGE_HEADER(data)->flags;
    width = IMAGE_HEADER(data)->width;
    height = IMAGE_HEADER(data)->height;
    if (flags & 2) {
        primary_bytes = ((width + 3) >> 2 << 4) * height;
        secondary_bytes = 0;
    } else if (flags & 4) {
        primary_bytes = ((width + 7) >> 3 << 3) * height;
        if (flags & 1) {
            secondary_bytes = ((width + 15) >> 4 << 3) * height;
        } else {
            secondary_bytes = primary_bytes;
        }
    } else {
        primary_bytes = ((width + 3) >> 2 << 3) * height;
        if (flags & 1) {
            secondary_bytes = ((width + 15) >> 4 << 3) * height;
        } else {
            secondary_bytes = ((width + 7) >> 3 << 3) * height;
        }
    }
    offset = 8;
    entry = data + 8;
    for (i = 0; i < IMAGE_HEADER(data)->field_02; i++) {
        if (i == page) {
            return entry;
        }
        entry_flags = IMAGE_HEADER(entry)->flags;
        offset += 8;
        if (entry_flags & 1) {
            offset += primary_bytes;
        }
        if (entry_flags & 2) {
            offset += secondary_bytes;
        }
        if (entry_flags & 4) {
            offset += 0x200;
        }
        entry = data + offset;
    }
    return 0;
}

u8 *func_0006e9f8(u8 *descriptor, u32 page)
{
    ImageHeader *image = (ImageHeader *)descriptor;
    u32 width, height, pitch;
    ImageHeader *entry = (ImageHeader *)func_0006e8d4(descriptor, page);

    if (!entry) return 0;
    width = image->width;
    height = image->height;
    if (entry->flags & 2) {
        if (entry->flags & 1) {
            if (image->flags & 2) pitch = ((width + 3) >> 2) << 4;
            else if (image->flags & 4) pitch = ((width + 7) >> 3) << 3;
            else pitch = ((width + 3) >> 2) << 3;
            return (u8 *)(entry + 1) + pitch * height;
        }
        return (u8 *)(entry + 1);
    }
    return 0;
}

u8 *func_0006eaa4(u8 *descriptor, u32 index) {
    ImageHeader *image = (ImageHeader *)descriptor;
    u32 width = image->width;
    u32 height = image->height;
    u8 *entry = func_0006e8d4(descriptor, index);
    u32 offset;
    if (entry == 0) {
        return 0;
    }
    offset = 8;
    if (((ImageHeader *)entry)->flags & 1) {
        if (image->flags & 2) {
            offset = height * (((width + 3) >> 2) << 4) + 8;
        } else if (image->flags & 4) {
            offset = height * (((width + 7) >> 3) << 3) + 8;
        } else {
            offset = height * (((width + 3) >> 2) << 3) + 8;
        }
    }
    if (((ImageHeader *)entry)->flags & 2) {
        if (image->flags & 1) {
            offset += height * (((width + 15) >> 4) << 3);
        } else {
            offset += height * (((width + 7) >> 3) << 3);
        }
    }
    if (((ImageHeader *)entry)->flags & 4) {
        return entry + offset;
    }
    return 0;
}

static inline u8 *primary_pixels(u8 *data, u32 index)
{
    ImageHeader *entry = (ImageHeader *)func_0006e8d4(data, index);
    if (entry == 0) return 0;
    if (entry->flags & 1) return (u8 *)(entry + 1);
    return 0;
}

u8 *func_0006eb9c(u8 *data, u32 index) {
    u8 flags = IMAGE_HEADER(data)->flags;
    u32 width = IMAGE_HEADER(data)->width;
    u32 height = IMAGE_HEADER(data)->height;
    s32 pitch;
    s32 secondary_pitch;
    s32 primary_bytes;
    s32 secondary_bytes;
    s32 size;
    u8 *entry;
    s32 decoded_size;
    u8 *out;
    u8 *base;
    u8 *header;
    u8 entry_flags;
    u32 x;
    u32 y;
    u16 packed_width;
    if (flags & 2) {
        pitch = ((u32)(width + 3) >> 2) * 16;
        secondary_pitch = 0;
    } else if (flags & 4) {
        pitch = ((u32)(width + 7) >> 3) * 8;
        if (flags & 1) {
            secondary_pitch = ((u32)(width + 15) >> 4) * 8;
        } else {
            secondary_pitch = pitch;
        }
    } else {
        pitch = ((u32)(width + 3) >> 2) * 8;
        if (flags & 1) {
            secondary_pitch = ((u32)(width + 15) >> 4) * 8;
        } else {
            secondary_pitch = ((u32)(width + 7) >> 3) * 8;
        }
    }
    primary_bytes = pitch * height;
    entry = func_0006e8d4(data, index);
    secondary_bytes = secondary_pitch * height;
    if (index == IMAGE_HEADER(entry)->field_02) {
        entry_flags = IMAGE_HEADER(entry)->flags;
        size = 0x10;
        if (entry_flags & 1) {
            size = primary_bytes + 0x10;
        }
        if (entry_flags & 2) {
            size += secondary_bytes;
        }
        if (entry_flags & 4) {
            size += 0x200;
        }
        out = resource_alloc(size);
        bcopy(data, out, 8);
        IMAGE_HEADER(out)->field_02 = 1;
        bcopy(entry, out + 8, size - 8);
        IMAGE_HEADER(out)[1].field_02 = 0;
        return out;
    }
    base = func_0006eb9c(data, IMAGE_HEADER(entry)->field_02);
    entry_flags = IMAGE_HEADER(entry)->flags;
    decoded_size = 0x10;
    if (entry_flags & 1) {
        decoded_size = primary_bytes + 0x10;
    }
    if (entry_flags & 2) {
        decoded_size += secondary_bytes;
    }
    if (entry_flags & 4) {
        decoded_size += 0x200;
    }
    out = resource_alloc(decoded_size);
    bcopy(data, out, 8);
    header = out + 8;
    IMAGE_HEADER(out)->field_02 = 1;
    bcopy(entry, header, 8);
    IMAGE_HEADER(out)[1].field_02 = 0;
    flags = IMAGE_HEADER(data)->flags;
    if (flags & 2) {
        u8 *src;
        u8 *prev;
        u8 *dst;
        src = primary_pixels(data, index);
        prev = primary_pixels(base, 0);
        dst = primary_pixels(out, 0);
        for (y = 0; y < height; y++) {
            for (x = 0; x < width; x++) {
                ((u32 *)dst)[x] = ((u32 *)prev)[x] ^ ((u32 *)src)[x];
            }
            dst += pitch;
            prev += pitch;
            src += pitch;
        }
    } else if (flags & 4) {
        u8 *src;
        u8 *secondary_src;
        u8 *prev;
        u8 *secondary_prev;
        u8 *dst;
        u8 *secondary_dst;
        src = primary_pixels(data, index);
        secondary_src = func_0006e9f8(data, index);
        prev = primary_pixels(base, 0);
        secondary_prev = func_0006e9f8(base, 0);
        dst = primary_pixels(out, 0);
        secondary_dst = func_0006e9f8(out, 0);
        entry_flags = IMAGE_HEADER(header)->flags;
        if (entry_flags & 1) {
            if (entry_flags & 8) {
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
        if (IMAGE_HEADER(header)->flags & 2) {
            if (IMAGE_HEADER(data)->flags & 1) {
                packed_width = (width + 1) >> 1;
                for (y = 0; y < height; y++) {
                    for (x = 0; x < packed_width; x++) {
                        u8 hi = ((secondary_prev[x] & 0xF0) - (secondary_src[x] & 0xF0)) & ~0xF;
                        u8 lo = ((secondary_prev[x] & 0xF) - (secondary_src[x] & 0xF)) & 0xF;
                        secondary_dst[x] = lo | hi;
                    }
                    secondary_dst += secondary_pitch;
                    secondary_prev += secondary_pitch;
                    secondary_src += secondary_pitch;
                }
            } else {
                for (y = 0; y < height; y++) {
                    for (x = 0; x < width; x++) {
                        secondary_dst[x] = secondary_prev[x] - secondary_src[x];
                    }
                    secondary_dst += secondary_pitch;
                    secondary_prev += secondary_pitch;
                    secondary_src += secondary_pitch;
                }
            }
        }
        if (IMAGE_HEADER(header)->flags & 4) {
            bcopy(func_0006eaa4(data, index), func_0006eaa4(out, 0), 0x200);
        }
    } else if (!(flags & 6)) {
        u8 *src;
        u8 *secondary_src;
        u8 *prev;
        u8 *secondary_prev;
        u8 *dst;
        u8 *secondary_dst;
        src = primary_pixels(data, index);
        secondary_src = func_0006e9f8(data, index);
        prev = primary_pixels(base, 0);
        secondary_prev = func_0006e9f8(base, 0);
        dst = primary_pixels(out, 0);
        secondary_dst = func_0006e9f8(out, 0);
        entry_flags = IMAGE_HEADER(header)->flags;
        if (entry_flags & 1) {
            if (entry_flags & 8) {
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
        if (IMAGE_HEADER(header)->flags & 2) {
            if (IMAGE_HEADER(data)->flags & 1) {
                packed_width = (width + 1) >> 1;
                for (y = 0; y < height; y++) {
                    for (x = 0; x < packed_width; x++) {
                        u8 hi = ((secondary_prev[x] & 0xF0) - (secondary_src[x] & 0xF0)) & ~0xF;
                        u8 lo = ((secondary_prev[x] & 0xF) - (secondary_src[x] & 0xF)) & 0xF;
                        secondary_dst[x] = lo | hi;
                    }
                    secondary_dst += secondary_pitch;
                    secondary_prev += secondary_pitch;
                    secondary_src += secondary_pitch;
                }
            } else {
                for (y = 0; y < height; y++) {
                    for (x = 0; x < width; x++) {
                        secondary_dst[x] = secondary_prev[x] - secondary_src[x];
                    }
                    secondary_dst += secondary_pitch;
                    secondary_prev += secondary_pitch;
                    secondary_src += secondary_pitch;
                }
            }
        }
    }
    resource_free(base);
    return out;
}

static u32 func_0006f47c(u32 rgba) {
    s32 green = (rgba >> 16) & 0xFF;
    s32 red;
    s32 blue = (rgba >> 8) & 0xFF;
    u32 alpha = rgba & 0xFF;
    s32 brightest = rgba >> 24;
    if (brightest < green) {
        brightest = green;
    }
    if (brightest < blue) {
        brightest = blue;
    }
    if (brightest < 128) {
        red = brightest * 112 / 128 + 24;
        green = brightest * 112 / 128 + 28;
        blue = brightest * 96 / 128 + 8;
    } else {
        red = brightest * 80 / 128 + 56;
        green = brightest * 80 / 128 + 60;
        blue = brightest * 80 / 128 + 40;
    }
    red <<= 8;
    return (((u32)red << 16) + ((u32)green << 16) + ((u32)blue << 8)) | alpha;
}

static inline u32 expand_pixel(u32 pixel)
{
    u32 result = ((u32)(pixel & 0xF800) << 16)
               | ((u32)(pixel & 0x07C0) << 13);
    result |= (pixel & 0x003E) << 10;
    if (pixel & 1) result |= 0xFF;
    return result;
}

static inline u32 expand_alpha(u32 pixel, u32 alpha)
{
    u32 result = ((u32)(pixel & 0xF800) << 16)
               | ((u32)(pixel & 0x07C0) << 13)
               | ((u32)(pixel & 0x003E) << 10);
    result |= alpha;
    return result;
}

u8 *func_0006f53c(u8 *input, u32 page, u16 *table, u8 *attribute)
{
    ImageHeader *source = (ImageHeader *)func_0006eb9c(input, page);
    s32 color_pitch;
    u32 width, height;
    s32 output_pitch, alpha_pitch;
    ImageHeader *result;
    s32 output_bytes;
    u32 *destination;
    u32 x, y;

    if (source == 0) return 0;
    if (attribute != 0) *attribute = ((u8 *)source)[12];
    width = source->width;
    height = source->height;
    output_pitch = ((width + 3) >> 2) * 16;
    output_bytes = output_pitch * (s32)height;
    if (source->flags & 2) {
        color_pitch = output_pitch;
        alpha_pitch = 0;
    } else if (source->flags & 4) {
        color_pitch = ((width + 7) >> 3) * 8;
        if (source->flags & 1) alpha_pitch = ((width + 15) >> 4) * 8;
        else alpha_pitch = color_pitch;
    } else {
        color_pitch = ((width + 3) >> 2) * 8;
        if (source->flags & 1) alpha_pitch = ((width + 15) >> 4) * 8;
        else alpha_pitch = ((width + 7) >> 3) * 8;
    }
    result = resource_alloc(output_bytes + 8);
    result->magic0 = 0x36;
    result->magic1 = 0x34;
    result->field_02 = 0;
    result->flags = 3;
    result->width = width;
    result->height = height;
    destination = (u32 *)(result + 1);
    if (!(source->flags & 2)) {
        if (source->flags & 4) {
            u8 *primary;
            u8 *alpha;
            primary = primary_pixels((u8 *)source, 0);
            alpha = func_0006e9f8((u8 *)source, 0);
            if (source->flags & 1) {
                for (y = 0; y < height; y++) {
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
            primary = (u16 *)primary_pixels((u8 *)source, 0);
            alpha = func_0006e9f8((u8 *)source, 0);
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

static inline u32 model_kind(s32 primary, s32 secondary, s32 variant, s32 side)
{
    if (D_80187C59[primary][0] == secondary)
        return ((u16 *)D_8019A790)[primary * 4 + variant * 2 + side] >> 12;
    return ((u16 *)D_8019A790)[secondary * 4 + variant * 2 + side] >> 12;
}

static inline float part_scale(u16 value)
{
    return (value >> 10) + (value & 0x3FF) / 1024.0f;
}

static inline u32 frame_pitch(u32 format, u32 width)
{
    if (format == 3) return ((width + 3U) >> 2) << 4;
    else if (format == 2) return ((width + 3U) >> 2) << 3;
    else if (format == 1) return ((width + 7U) >> 3) << 3;
    else return ((width + 15U) >> 4) << 3;
}

static inline void tint_frame(u8 *frame)
{
    ImageHeader *image = (ImageHeader *)frame;
    u32 width = image->width;
    u32 height = image->height;
    u32 x, y;
    u32 pitch;
    u8 *row;

    pitch = frame_pitch(image->flags, width);
    row = frame + 8;
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) ((u32 *)row)[x] = func_0006f47c(((u32 *)row)[x]);
        row += pitch;
    }
}

SpriteEntry *func_0006fa94(SpriteEntry *entry, Model6E *model, s32 primary, s32 secondary,
                           s32 variant, s32 side, s32 palette, u32 index, s32 tint)
{
    u32 *offsets = model->p44;
    u16 *record;
    u32 i;
    u32 page = 0;

    if (index >= offsets[0] / 4) return 0;
    record = (u16 *)((u8 *)offsets + offsets[index]);
    entry->count = *record++;
    for (i = 0; i < entry->count; i++) {
        u32 id = record[0];
        u8 *descriptor;
        u8 *frame;
        u16 *colors;

        entry->parts[i].part_index = id;
        entry->parts[i].x = (s16)record[1];
        entry->parts[i].y = (s16)record[2];
        entry->parts[i].width = record[3];
        entry->parts[i].height = record[4];
        entry->parts[i].parameter = record[5];
        entry->parts[i].scale_x = part_scale(record[6]);
        entry->parts[i].scale_y = part_scale(record[7]);
        record += 8;
        switch (model->p48[id]) {
        case 0:
            page = model_kind(primary, secondary, variant, side);
            break;
        case 1: page = ((u8 *)D_8019A794)[palette]; break;
        case 2: page = (u8)equipment_get_element((u16)palette); break;
        }
        descriptor = resource_load_decompressed(model->p08[id + 4]);
        colors = (u16 *)model->p50 + model->p4C[id] * 256;
        if (page >= ((ImageHeader *)descriptor)->field_02) page = 0;
        frame = func_0006f53c(descriptor, page, colors, 0);
        entry->frames[i] = frame;
        if (tint) tint_frame(entry->frames[i]);
        resource_free(descriptor);
    }
    return entry;
}

static inline u16 model_selector(s32 primary, s32 secondary, s32 variant, s32 side)
{
    if (D_80187C59[primary][0] == secondary)
        return ((u16 *)D_8019A790)[primary * 4 + variant * 2 + side];
    return ((u16 *)D_8019A790)[secondary * 4 + variant * 2 + side];
}

Model6E *func_0006fe44(Model6E *model, s32 primary, s32 secondary, s32 variant, s32 side, s32 palette)
{
    u32 *handles;
    u32 *layout;
    u32 pointer_bytes, index_bytes, size;
    u8 *next;

    model->id = model_selector(primary, secondary, variant, side) & 0xFFF;
    if (!model->id) return 0;
    handles = resource_alloc(resource_read_header_size(0x3B6CD0));
    resource_dma_read(handles, 0x3B6CD0);
    model->handle = handles[model->id - 1];
    model->p08 = resource_alloc(resource_read_header_size(model->handle));
    if (!model->p08) {
        resource_free(handles);
        return 0;
    }
    resource_dma_read(model->p08, model->handle);
    resource_free(handles);
    model->p44 = resource_load_decompressed(model->p08[0]);
    model->p40 = resource_load_decompressed(model->p08[1]);
    layout = resource_load_decompressed(model->p08[2]);
    model->p50 = resource_load_decompressed(model->p08[3]);
    model->kind = (u8)model_kind(primary, secondary, variant, side);
    model->unk10 = ((u8 *)D_8019A794)[palette];
    model->unk14 = (u8)equipment_get_element((u16)palette);
    model->count = layout[0];
    model->unk1C = layout[1];
    model->unk20 = layout[2];
    model->unk24 = layout[3];
    index_bytes = (model->count + 7) & ~7U;
    pointer_bytes = (model->count * sizeof(void *) + 7) & ~7U;
    size = pointer_bytes + index_bytes + index_bytes + index_bytes + index_bytes;
    model->p28 = resource_alloc(size);
    model->p2C = model->p28 + size;
    next = model->p28;
    model->parts = (void **)next;
    next += pointer_bytes;
    model->p48 = next;
    next += index_bytes;
    model->p3C = next;
    next += index_bytes;
    model->p4C = next;
    next += index_bytes;
    model->p38 = next;
    bzero(model->parts, pointer_bytes);
    bzero(model->p3C, index_bytes);
    bzero(model->p38, index_bytes);
    bcopy(layout + 8, model->p48, model->count);
    bcopy((u8 *)layout + layout[7], model->p4C, model->count);
    resource_free(layout);
    return model;
}

static inline void FreeModel6E(Model6E *model) {
    u32 part;
    for (part = 0; part < model->count; part++) {
        resource_free(model->parts[part]);
    }
    resource_free(model->p08);
    resource_free(model->p44);
    resource_free(model->p40);
    resource_free(model->p50);
    resource_free(model->p28);
}

SpriteTable *func_00070114(s32 primary, s32 secondary, s32 variant, s32 side, s32 palette, s32 index) {
    Model6E storage;
    Model6E *model = func_0006fe44(&storage, primary, secondary, variant, side, palette);
    SpriteTable *table;
    if (model == 0) {
        return 0;
    }
    table = resource_alloc(sizeof(*table));
    bzero(table, sizeof(*table));
    if (func_0006fa94(table->entries, model, primary, secondary, variant, side, palette, index, 0) == 0) {
        func_000708f0(table);
        FreeModel6E(model);
        return 0;
    }
    table->count = 1;
    FreeModel6E(model);
    return table;
}

static inline void read_frames(u8 *streams, u32 group, u32 *frames)
{
    u32 i, count;
    u8 *command;

    command = streams + ((u32 *)streams)[group];
    /* Preserve the order of the two default frame stores. */
    ((volatile u32 *)frames)[1] = 0;
    ((volatile u32 *)frames)[0] = 0;
    count = *command++;
    for (i = 0; i < count; i++) {
        if (command[0] == 1) {
            frames[0] = command[1];
            break;
        }
        command += D_8019A570[*command];
    }
    command = streams + ((u32 *)streams)[group + 38];
    count = *command++;
    for (i = 0; i < count; i++) {
        if (command[0] == 1) frames[1] = command[1];
        command += D_8019A570[*command];
    }
    command = streams + ((u32 *)streams)[group + 10];
    count = *command++;
    for (i = 0; i < count; i++) {
        if (command[0] == 1) {
            frames[2] = command[1];
            break;
        }
        command += D_8019A570[*command];
    }
}

static inline void release_model(Model6E *model)
{
    u32 part;
    for (part = 0; part < model->count; part++) resource_free(model->parts[part]);
    resource_free(model->p08);
    resource_free(model->p44);
    resource_free(model->p40);
    resource_free(model->p50);
    resource_free(model->p28);
}

SpriteTable *func_000702c0(s32 primary, s32 secondary, s32 variant, s32 side,
                           s32 palette, u32 count, s32 mode)
{
    Model6E storage;
    u32 frames[3];
    Model6E *model;
    SpriteTable *table;
    u8 *streams;

    model = func_0006fe44(&storage, primary, secondary, variant, side, palette);
    if (!model) return 0;
    table = resource_alloc(sizeof(*table));
    bzero(table, sizeof(*table));
    streams = model->p40;
    read_frames(streams, 0, frames);
    if (!func_0006fa94(&table->entries[0], model, primary, secondary, variant, side, palette,
                       mode ? (mode == 1 ? frames[1] : frames[2]) : frames[0], mode == 1)) {
        func_000708f0(table);
        release_model(model);
        return 0;
    }
    table->count++;
    if (secondary == 10 || secondary == 25 || secondary == 123) {
        read_frames(streams, 50, frames);
        if (!func_0006fa94(&table->entries[1], model, primary, secondary, variant, side,
                           palette, frames[0], mode == 1)) {
            func_000708f0(table);
            release_model(model);
            return 0;
        }
        table->entries[1].x = 10;
        table->entries[1].y = 3;
        table->count++;
    }
    if (primary == 1 && count >= 2) {
        if (count >= 2) {
            func_0006fa94(&table->entries[1], model, primary, secondary, variant, side, palette,
                          frames[0], mode == 1);
            table->entries[0].x = 8;
            table->entries[0].y = -8;
            table->entries[1].x = -10;
            table->entries[1].y = -3;
            table->count++;
        }
        if (count >= 3) {
            func_0006fa94(&table->entries[2], model, primary, secondary, variant, side, palette,
                          frames[0], mode);
            table->entries[0].x = 8;
            table->entries[0].y = -10;
            table->entries[1].x = -12;
            table->entries[1].y = -5;
            table->entries[2].x = 2;
            table->entries[2].y = 0;
            table->count++;
        }
    }
    release_model(model);
    return table;
}

SpriteTable *func_00070864(s32 primary, s32 secondary, s32 variant, s32 side, s32 palette, u32 count)
{
    return func_000702c0(primary, secondary, variant, side, palette, count, 0);
}

SpriteTable *func_00070890(s32 primary, s32 secondary, s32 variant, s32 side, s32 palette, u32 count)
{
    return func_000702c0(primary, secondary, variant, side, palette, count, 1);
}

SpriteTable *func_000708c0(s32 primary, s32 secondary, s32 variant, s32 side, s32 palette, u32 count)
{
    return func_000702c0(primary, secondary, variant, side, palette, count, 2);
}

void func_000708f0(SpriteTable *table)
{
    u32 entry, frame;

    if (table) {
        for (entry = 0; entry < table->count; entry++) {
            for (frame = 0; frame < table->entries[entry].count; frame++) {
                resource_free(table->entries[entry].frames[frame]);
            }
        }
        resource_free(table);
    }
}

#define MINIMUM(a, b) ((a) < (b) ? (a) : (b))
#define PAIR COMBAT_DRAW_PAIR
#define SYNC() PAIR(0xE7000000, 0)
#define QUARTER(x) ((s32)((u32)(x) << 2))
#define CLIPPED(x) ((u32)((s16)QUARTER(x) > 0 ? (s16)QUARTER(x) : 0) & 0xFFF)
#define ADJUST(x) ((s16)QUARTER(x) * 8)
#define NEGATIVE(x) ((x) < 0 ? (x) : 0)
#define LEFT (entry_x + entry->parts[frame_index].x)
#define TOP (entry_y + row + entry->parts[frame_index].y)
#define RIGHT (LEFT + entry->parts[frame_index].width)
#define BOTTOM (TOP + rows)
#define LINE (((((s32)image->width * 2 + 7) >> 3) & 0x1FF) << 9)
#define END_X (((((u32)image->width - 1) * 4) & 0xFFF) << 12)

static inline s32 tile_width(ImageHeader *image)
{
    u32 format = image->flags;
    u32 width = image->width;
    if (format == 3) return ((width + 3) >> 2) << 2;
    if (format == 2) return ((width + 3) >> 2) << 2;
    if (format == 1) return ((width + 7) >> 3) << 3;
    return ((width + 15) >> 4) << 4;
}

void func_00070988(SpriteTable *table, s32 x, s32 y)
{
    u32 entry_index;
    u32 frame_index, row;

    for (entry_index = 0; entry_index < table->count; entry_index++) {
        SpriteEntry *entry = &table->entries[entry_index];
        s32 entry_x = x + entry->x;
        s32 entry_y = y + entry->y;

        for (frame_index = 0; frame_index < entry->count; frame_index++) {
            ImageHeader *image = entry->frames[frame_index];
            s32 pitch = frame_pitch(image->flags, image->width);
            s32 width = tile_width(image);
            s32 limit = 4096 / pitch;

            for (row = 0; row < entry->parts[frame_index].height; row += limit) {
                u32 rows;
                u32 first_y;
                u32 last_y;

                rows = MINIMUM(entry->parts[frame_index].height - row, (u32)limit);
                first_y = (row * 4) & 0xFFF;
                last_y = ((row + rows - 1) * 4) & 0xFFF;
                PAIR(0xFD180000 | ((width - 1) & 0xFFF), (u32)(image + 1));
                PAIR(0xF5180000 | LINE, 0x07000000);
                PAIR(0xE6000000, 0);
                PAIR(0xF4000000 | first_y, 0x07000000 | END_X | last_y);
                SYNC();
                PAIR(0xF5180000 | LINE, 0);
                PAIR(0xF2000000 | first_y, END_X | last_y);
                SYNC();
                PAIR(0xE4000000 | (CLIPPED(RIGHT) << 12) | CLIPPED(BOTTOM),
                     (CLIPPED(LEFT) << 12) | CLIPPED(TOP));
                PAIR(0xE1000000, ((u32)(0 - ((s16)QUARTER(LEFT) < 0 ? NEGATIVE(ADJUST(LEFT)) : 0)) << 16) |
                     (u16)((row << 5) - (QUARTER(TOP) < 0 ? NEGATIVE(ADJUST(TOP)) : 0)));
                PAIR(0xF1000000, 0x04000400);
                SYNC();
            }
        }
    }
}
