/*
 * Campaign start menu and shared scene resources. The menu begins at load_slot. Its 17
 * Descriptor15SceneSlot records at D_801B80C0 pair each image with row, motion or byte
 * state. Slot 13 controls the blink, 14 holds the highlighted row mask and 15 holds the
 * cursor and last visible row.
 *
 * To change when loading is offered, keep init_selection, func_001D1DAC and draw_rows
 * in step. The menu stores a result in D_801BA545. Only result 1 clears the campaign
 * data, late in campaign_start_menu_update. The boot scene caller chooses the next
 * state.
 *
 * For timing changes, compare the phase counter D_801BA6F0 with the separate timeout
 * D_801BA540 and the opacity divisors in campaign_start_menu_draw. The resource,
 * animation and sprite helpers above the menu also serve other scenes.
 */

#include "common/bcopy.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/boot_archive_record.h"
#include "game/boot_mode_message_fields.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"
#include "game/descriptor_15_animation.h"
#include "game/descriptor_15_animation_calls.h"
#include "game/descriptor_15_image.h"
#include "game/descriptor_15_image_scene.h"
#include "game/descriptor_15_image_slots.h"
#include "game/descriptor_15_indexed_pixels.h"
#include "game/descriptor_15_pose_key.h"
#include "game/descriptor_15_slot_state.h"
#include "game/descriptor_15_texture.h"
#include "game/framebuffer_list.h"
#include "game/ovl03_curve.h"
#include "game/resource_arena.h"
#include "game/sound_channel.h"
#include "game/sound_channel_services.h"
#include "game/sound_channel_table.h"

typedef float f32;

typedef Descriptor10ResourceHeader Header;

/* Sprite table offsets 0x38 and 0x3C hold command and pose pointers respectively. */
typedef struct {
    s32 id;
    u8 unk04[4];
    void *p08;
    u8 unk0C[0xC];
    u32 count;
    u8 unk1C[0xC];
    void *p28;
    u8 unk2C[8];
    void **parts;
    void *p38;
    void *p3C;
    u8 unk40[0x18];
    void *p58;
} Ent1CE;

typedef struct {
    u16 a;
    s16 b;
    s16 c;
    u16 d;
    u16 e;
    u16 f;
    u16 sx;
    u16 sy;
} Key1CE;

typedef struct {
    s16 v[9];
} Cfg1CE;

extern ResourceArchiveTemplate D_801B99A0;
extern s32 g_resource_state_word;
extern void *D_801B8080[2];
extern u8 *D_801B8088[2];
extern u8 D_800E7A0C;
extern u8 *D_801B808C;
extern void *D_801B8084;
extern u8 g_resource_state_byte_0;
extern u8 g_resource_state_byte_1;
extern u8 g_resource_state_byte_2;
extern void *D_800A8204[3];
extern void *D_800C4BB8;
extern void *D_800E8210;
extern const CombatDrawCommand D_80186380[];
extern u8 D_801BA710[];
extern u8 D_80243DB0[];
const double D_801B99B0 = 1.0;
const double D_801B99B8 = 3.0;
extern Ent1CE *D_801BA6F8;
/* Menu fade, six update animation counter, image index and alternating sound index. */
extern s32 D_801BA530;
s32 D_801BA534;
s32 D_801BA538;
u32 D_801BA53C;
/* Scene timeout, menu entry latch and pending action result. */
s32 D_801BA540;
u8 D_801BA544;
u8 D_801BA545;
extern u8 D_801BA6E1;
extern s32 D_801BA6EC;
extern s32 D_801BA6F0;
extern u16 D_800E8700;
extern u16 D_800E8100;
extern SoundChannel D_800EB240;
extern SoundChannel g_bgm_sound_channel;
extern s32 D_800E9C0A;
extern s32 D_80186FF0;
extern u8 g_item_inventory[];
extern u8 g_equipment_inventory[];
extern u8 g_character_roster_order[];
extern u8 D_80197168[];
extern u8 D_801951B0[];
extern u8 D_80196A38[];
extern Cfg1CE D_800E9C08;
extern Cfg1CE D_800ABD80;
extern u16 D_800C4B28;
extern u16 D_800E9BE4;
extern u8 D_800E82C4;
extern u8 D_800E9C11;
extern u8 D_801BA533;

typedef struct { s16 x, z; } PanelPosition;
extern SoundChannel D_800EB290;

/* Resource arena selection, menu slots, and the two sound channels. */
static s32 D_801B8090 = 1;
static s32 D_801B8094 = 0;
static u8 D_801B8098[] = {
    0x01, 0x03, 0x03, 0x02, 0x02, 0x02, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x04, 0x03, 0x03, 0x02,
    0x03, 0x03, 0x03, 0x03, 0x03, 0x04, 0x00, 0x00,
};
static s16 D_801B80B0[] = { 1280, 960, 511, 0, 1280, 960, 511, 0 };
Descriptor15SceneSlot *D_801B80C0 = 0;
static s32 D_801B80C4[] = { 0, 1, 15 };
static s16 D_801B80D0[] = { 0, 24, 80, 126 };
static SoundChannel *D_801B80D8[] = { &D_800EB240, &D_800EB290 };
static s32 D_801B80E0[] = {
    114, 114, -114, -60, -78, 120, 30, 30,
    48, -12, 60, -204,
};
static CombatDrawCommand D_801B8110[] = {
    { 0xE7000000, 0x00000000 },
    { 0xFC11FE23, 0xFFFFF3F9 },
    { 0xDF000000, 0x00000000 },
};
static u8 D_801B8128[] = { 0x00, 0x18, 0x30, 0x68 };
static u8 D_801B812C[] = { 0x00, 0x18, 0x30, 0x68 };
static CombatDrawCommand D_801B8130[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xE3001001, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xE2001E01, 0x00000000 },
    { 0xE3001201, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFCF279 },
    { 0xE200001C, 0x00504240 },
    { 0xD7000002, 0x80008000 },
    { 0xDF000000, 0x00000000 },
};
static s16 D_801B8198[] = {
    640, 480, 511, 4, 640, 480, 511, 4,
    0, 0, 0, 0,
};

/* Animation pool and camera coordinates used by the scene tasks. */
u8 *D_801B81B0 = 0;
float D_801B81B4 = 53.0f;
float D_801B81B8 = 33.0f;
float D_801B81BC = 53.0f;
float D_801B81C0 = 0.0f;
float D_801B81C4 = 0.0f;
float D_801B81C8 = 0.0f;
float D_801B81CC = 0.0f;
float D_801B81D0 = 0.0f;
float D_801B81D4 = 0.0f;
PanelPosition D_801B81D8[] = { { -45, 0 }, { 0, -45 }, { 0, 45 }, { 45, 0 } };
PanelPosition D_801B81E8[] = {
    { 0, -18 }, { 0, 0 }, { 0, 18 }, { -18, 0 },
    { 0, 0 }, { 18, 0 }, { -18, 0 }, { 0, 0 },
    { 18, 0 }, { 0, -18 }, { 0, 0 }, { 0, 18 },
};
CombatDrawCommand D_801B8218[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200404 },
    { 0xE200001C, 0x00504240 },
    { 0xFCFFFFFF, 0xFFFE773B },
    { 0xE3000C00, 0x00080000 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801B8268[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xE200001C, 0x00504240 },
    { 0xFC343268, 0x5566FF7F },
    { 0xE3000C00, 0x00080000 },
};
s32 D_801B82B0[] = {
    0xE3000F00, 0x00010000,
    0xE3001201, 0x00003000,
    0xE3001402, 0x00000C00,
    0xE3000D01, 0x00000000,
    0xE3001001, 0x00000000,
    0xE2001E01, 0x00000000,
    0xDF000000, 0x00000000,
};
static s32 s_values_801B82E8[] = { 1, 1, 1, 3, 3, 2, 2, 0 };
CombatDrawCommand D_801B8308[] = {
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD7000002, 0x80008000 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3001801, 0x000000C0 },
    { 0xE3000C00, 0x00080000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000F00, 0x00000000 },
    { 0xE2001E01, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801B8358[] = {
    { 0xFCFFFFFF, 0xFFFD7238 },
    { 0xDF000000, 0x00000000 },
};
u8 D_801B8368[] = { 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01 };
u8 D_801B8370[] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
u8 D_801B8378[] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01 };
u8 D_801B8380[] = { 0x00, 0x00, 0x00, 0x49, 0x00, 0x00, 0x00, 0x49 };
CombatDrawCommand D_801B8388[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xFC119623, 0xFF2FFBFD },
    { 0xE200001C, 0x00504240 },
    { 0xE2001E01, 0x00000000 },
    { 0xE3001201, 0x00000000 },
    { 0xE3001001, 0x00008000 },
    { 0xDF000000, 0x00000000 },
};
s32 D_801B83E0[] = {
    1, 2, 3, 4, 2, 4, 3, 1,
    3, 3, 2, 3, 3,
};

extern SoundChannel D_800EB100, D_800EB150, D_800EB1A0, D_800EB1F0;
SoundChannel *D_801B8414[] = {
    &g_bgm_sound_channel, &D_800EB100, &D_800EB150,
    &D_800EB1A0, &D_800EB1F0, &D_800EB240,
    &D_800EB290,
};

u32 resource_read_header_size(u32 id);
void *resource_dma_read(void *destination, u32 handle);
u32 func_0000ABE0(const u8 *p);
u32 boot_lzss_decompress(u8 *dst, const u8 *src);
u8 func_00042c30(void);
void func_00019e10(void);
void boot_mode_message_select(s32 a);
void func_00019fc0(void);
void func_00025a10(u32 f);
void func_00042c50(signed char a);
u32 os_virtual_to_physical(void *p);
void boot_resource_global_handle_release(void);
void func_0004f1bc(void);
void func_00051e10(void);
void func_00003798(void);
void func_0004ef58(void);
void func_00001314(void);
void func_0002DEEC(void);
void func_0004ef60(void);
void func_00051cc0(void);
void boot_resource_global_handle_slot_record_prepare(void);
void func_00022e90(float matrix[4][4], float x, float y, float z);
void guMtxCatF(float a[4][4], float b[4][4], float out[4][4]);
void bzero(void *destination, s32 bytes);
void *boot_resource_probe_dispatch_result_build(s32 id);
void func_0003fd74(SoundChannel *, int);
void func_0003FE5C(s32 v);
void calendar_init_default_state(void);
void func_0005ac70(void);
s32 story_event_read_masked_rom_word(s32 mask);

/* === Image sizing and texture loads === */

/* Return padded bytes per row for sizes 3, 2, 1 and the packed fallback. */
u32 campaign_image_row_bytes(s32 siz, u32 w) {
    if (siz == 3) {
        /* Four pixels per group take 16 bytes here and eight bytes for size 2. */
        return ((w + 3) >> 2) << 4;
    }
    if (siz == 2) {
        return ((w + 3) >> 2) << 3;
    }
    if (siz == 1) {
        return ((w + 7) >> 3) << 3;
    }
    return ((w + 15) >> 4) << 3;
}

/* Round pixel width up to a multiple of 4, 4, 8 or 16 for the same size cases. */
u32 campaign_image_aligned_width(s32 siz, u32 w) {
    if (siz == 3) {
        return ((w + 3) >> 2) << 2;
    }
    if (siz == 2) {
        return ((w + 3) >> 2) << 2;
    }
    if (siz == 1) {
        return ((w + 7) >> 3) << 3;
    }
    return ((w + 15) >> 4) << 4;
}

/* Multiply the padded row stride by height, excluding the header and palette. */
u32 campaign_image_pixel_bytes(s32 siz, u32 w, s32 h) {
    u32 r;
    if (siz == 3) {
        r = ((w + 3) >> 2) << 4;
    } else if (siz == 2) {
        r = ((w + 3) >> 2) << 3;
    } else if (siz == 1) {
        r = ((w + 7) >> 3) << 3;
    } else {
        r = ((w + 15) >> 4) << 3;
    }
    return r * h;
}

/* Same code as func_001FD56C apart from placement-relative jumps. */
#define PAIR COMBAT_DRAW_PAIR
#define LOAD_FLAGS \
    (COMBAT_DRAW_FIELD(7, 24, 3) | COMBAT_DRAW_FIELD(cmt, 18, 2) | \
     COMBAT_DRAW_FIELD(maskt, 14, 4) | COMBAT_DRAW_FIELD(shiftt, 10, 4) | \
     COMBAT_DRAW_FIELD(cms, 8, 2) | COMBAT_DRAW_FIELD(masks, 4, 4) | \
     COMBAT_DRAW_FIELD(shifts, 0, 4))
#define RENDER_FLAGS \
    (COMBAT_DRAW_FIELD(tile, 24, 3) | COMBAT_DRAW_FIELD(palette, 20, 4) | \
     COMBAT_DRAW_FIELD(cmt, 18, 2) | COMBAT_DRAW_FIELD(maskt, 14, 4) | \
     COMBAT_DRAW_FIELD(shiftt, 10, 4) | COMBAT_DRAW_FIELD(cms, 8, 2) | \
     COMBAT_DRAW_FIELD(masks, 4, 4) | COMBAT_DRAW_FIELD(shifts, 0, 4))
#define COORD(x, y, shift, prefix) \
    ((prefix) | COMBAT_DRAW_FIELD((u32)(x) << (shift), 12, 12) | COMBAT_DRAW_FIELD((u32)(y) << 2, 0, 12))
#define TEXTURE(imageWord, loadWord, renderWord, imageWidth, line, xshift) { \
    PAIR((imageWord) | (((imageWidth) - 1) & 0xFFF), (u32)image); \
    PAIR((loadWord) | (((line) & 0x1FF) << 9) | COMBAT_DRAW_FIELD(textureMemory, 0, 9), LOAD_FLAGS); \
    PAIR(0xE6000000, 0); \
    PAIR(COORD(x0, y0, xshift, 0xF4000000), COORD(x1, y1, xshift, 0x07000000)); \
    PAIR(0xE7000000, 0); \
    PAIR((renderWord) | (((line) & 0x1FF) << 9) | COMBAT_DRAW_FIELD(textureMemory, 0, 9), RENDER_FLAGS); \
    PAIR(COORD(x0, y0, 2, 0xF2000000), COORD(x1, y1, 2, COMBAT_DRAW_FIELD(tile, 24, 3))); \
}

/* Load and configure a tile for the supported image type and size pairs. */
/* The height argument is an unused ABI slot. End coordinates are inclusive.
 * Signed shifts in the line calculations retain the original negative-input
 * rounding. Coordinate packing uses unsigned shifts before masking.
 * Plain compound command macros and prefix-first field packing preserve the
 * compiler's command scheduling. The do/while wrappers retain extra loop notes.
 */
void campaign_load_texture_tile(void *image, u32 textureMemory, u32 tile,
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

/* === Scene resource loading === */

/*
 * Load a resource directly by ID and return the decoded allocation. Release the
 * temporary input after either decoding path.
 */
void *campaign_load_resource(s32 id) {
    s32 size = resource_read_header_size(id);
    u8 *raw = resource_alloc(size);
    void *out;
    resource_dma_read(raw, id);
    /*
     * The three bytes at offset 2 select the archive path. The other path gets its
     * allocation size from the input before decoding.
     */
    if (raw[2] == '-' && raw[3] == 'l' && raw[4] == 'h') {
        ResourceArchiveInput arc = D_801B99A0.input;
        ResourceArchiveRequest req = D_801B99A0.request;
        arc.buffer = raw;
        arc.size = size;
        boot_resource_archive_load_many(&arc, &req, 1);
        out = req.buffer;
    } else {
        out = resource_alloc(func_0000ABE0(raw));
        boot_lzss_decompress(out, raw);
    }
    resource_free(raw);
    return out;
}

/*
 * Read key k from directory id and return its decoded buffer. When outSize is supplied,
 * report the decoded length on either path.
 */
void *campaign_load_indexed_resource_with_size(s32 id, s32 k, s32 *outSize) {
    s32 *index = resource_alloc(resource_read_header_size(id));
    s32 size;
    u8 *raw;
    void *out;
    raw = (u8 *)index;
    resource_dma_read(raw, id);
    {
        /*
         * k is a zero based word index. The directory is freed before reading the
         * selected resource.
         */
        s32 e = index[k];
        resource_free(raw);
        size = resource_read_header_size(e);
        raw = resource_alloc(size);
        resource_dma_read(raw, e);
    }
    if (raw[2] == '-' && raw[3] == 'l' && raw[4] == 'h') {
        ResourceArchiveInput arc = D_801B99A0.input;
        ResourceArchiveRequest req = D_801B99A0.request;
        arc.buffer = raw;
        arc.size = size;
        boot_resource_archive_load_many(&arc, &req, 1);
        out = req.buffer;
        size = req.size;
    } else {
        size = func_0000ABE0(raw);
        out = resource_alloc(size);
        boot_lzss_decompress(out, raw);
    }
    if (outSize != 0) {
        *outSize = size;
    }
    resource_free(raw);
    return out;
}

/* Copy the shared archive template before filling the request fields. */
static inline void ArcInit1CE(ResourceArchiveTemplate *a) {
    *a = D_801B99A0;
}

/* Return the decoded resource at directory index k without reporting its length. */
void *campaign_load_indexed_resource(s32 id, s32 k) {
    s32 *index = resource_alloc(resource_read_header_size(id));
    s32 size;
    u8 *raw;
    void *out;
    raw = (u8 *)index;
    resource_dma_read(raw, id);
    {
        s32 e = index[k];
        resource_free(raw);
        size = resource_read_header_size(e);
        raw = resource_alloc(size);
        resource_dma_read(raw, e);
    }
    if (raw[2] == '-' && raw[3] == 'l' && raw[4] == 'h') {
        ResourceArchiveTemplate arc;
        ResourceArchiveTemplate req;
        ArcInit1CE(&arc);
        ArcInit1CE(&req);
        arc.input.buffer = raw;
        arc.input.size = size;
        boot_resource_archive_load_many(&arc.input, &req.request, 1);
        out = req.request.buffer;
    } else {
        out = resource_alloc(func_0000ABE0(raw));
        boot_lzss_decompress(out, raw);
    }
    resource_free(raw);
    return out;
}

/* === Drawing rectangular image regions === */

/* Compute the padded byte stride of the requested region. */
static inline u32 row_bytes(s32 size, u32 width)
{
    if (size == 3) {
        return ((width + 3) >> 2) << 4;
    }
    if (size == 2) {
        return ((width + 3) >> 2) << 3;
    }
    if (size == 1) {
        return ((width + 7) >> 3) << 3;
    }
    return ((width + 15) >> 4) << 3;
}

/* Compute the padded pixel width passed to the tile loader. */
static inline u32 tile_width(s32 size, u32 width)
{
    if (size == 3) {
        return ((width + 3) >> 2) << 2;
    }
    if (size == 2) {
        return ((width + 3) >> 2) << 2;
    }
    if (size == 1) {
        return ((width + 7) >> 3) << 3;
    }
    return ((width + 15) >> 4) << 4;
}

#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)
#define SCALED(pixel) ((s32)((u32)(pixel) << coord_shift))
#define NONNEGATIVE(value) ((value) > 0 ? (value) : 0)
#define NONPOSITIVE(value) ((value) < 0 ? (value) : 0)
#define CLIPPED(pixel) ((u32)NONNEGATIVE((s16)SCALED(pixel)) & 0xFFF)
#define DELTA (1 << step_shift)

/* Clipping advances the texture origin in units of 1/32 texel. */
#define ADJUST(pixel, delta) (((s16)SCALED(pixel) * (s16)(delta)) >> 7)
#define CORRECTION(pixel, delta) \
    ((s16)(delta) < 0 ? NONNEGATIVE(ADJUST(pixel, delta)) : NONPOSITIVE(ADJUST(pixel, delta)))

/* The texture S test uses a signed halfword. The T test uses the full shifted coordinate. */
#define START_S(pixel, texel) \
    ((s16)SCALED(pixel) < 0 ? (u16)((texel) - CORRECTION(pixel, DELTA)) : (u16)(texel))
#define START_T(pixel, texel) \
    ((u16)((texel) - (SCALED(pixel) < 0 ? CORRECTION(pixel, DELTA) : 0)))
#define DRAW_RECT(left, top, right, bottom, texture_s, texture_t) { \
    SYNC(); \
    EMIT(0xE4000000 | (CLIPPED(right) << 12) | CLIPPED(bottom), \
         (CLIPPED(left) << 12) | CLIPPED(top)); \
    EMIT(0xE1000000, ((u32)START_S(left, texture_s) << 16) | START_T(top, texture_t)); \
    EMIT(0xF1000000, ((u32)(u16)DELTA << 16) | (u16)DELTA); \
    SYNC(); \
}

/* Draw the region at (x, y) in batches of whole rows that fit in texture memory. */
void campaign_draw_image_region(SizeCE *image, s32 left, s32 top, s32 width, s32 height, s32 x, s32 y)
{
    s32 coord_shift = (func_00042c30() ? 3 : 0) | 2;
    s32 step_shift = func_00042c30() ? 9 : 10;
    s32 stride = row_bytes(image->unk0[3], width);
    s32 row;
    /*
     * Type 2 uses 0x800 bytes, other types 0x1000. The stride must be positive and fit
     * at least once for the row loop to advance.
     */
    s32 rows = 0x1000 / stride;
    if (image->unk0[2] == 2) rows = 0x800 / stride;
    for (row = 0; row < height; row += rows) {
        s32 size = rows;
        if (height - row < size) size = height - row;
        campaign_load_texture_tile(image + 1, 0, 0, image->unk0[2], image->unk0[3],
                      tile_width(image->unk0[3], image->w), image->h, left, top + row,
                      left + tile_width(image->unk0[3], width) - 1, top + row + size - 1,
                      0, 0, 0, 0, 0, 0, 0);
        DRAW_RECT(x, y + row, x + width, y + row + size, (u32)left << 5, (u32)(top + row) << 5);
    }
    EMIT(0xE0000000, 0);
    SYNC();
}

/* Draw the complete image with its upper left corner at (a, b). */
void campaign_draw_image(SizeCE *s, s32 a, s32 b) {
    campaign_draw_image_region(s, 0, 0, s->w, s->h, a, b);
}

/* === Framebuffers and resource arenas === */

/* Suppress the current target fill on the next enabled clear pass. */
static void func_001CF3E0(void) {
    D_801B8090 = 0;
}

/* Select mode 9 with two aligned framebuffers, retaining the raw addresses for release. */
void campaign_init_double_framebuffers(void) {
    u8 **raw = D_801B8088;
    void **fb;
    u8 *r0;
    u8 *r1;
    u32 mask;
    /* Allow up to 63 bytes of padding before each 0x96000 byte buffer. */
    raw[0] = resource_alloc(0x9603F);
    r1 = D_801B8088[1] = resource_alloc(0x9603F);
    r0 = raw[0];
    mask = ~0x3F;
    fb = D_801B8080;
    D_801B8080[1] = (void *)(((u32)r1 + 0x3F) & mask);
    g_resource_state_word = 0;
    D_801B8094 = 0;
    fb[0] = (void *)(((u32)r0 + 0x3F) & mask);
    func_00019e10();
    boot_mode_message_select(9);
    func_00019fc0();
    func_00019eb0(fb, 2);
    func_00025a10(0x9A);
    D_800E7A0C = 0;
    func_00042c50(1);
    D_801B8090 = 1;
}

/* Inlining scalar slot accesses keeps KMC's separate symbol references. */
static __inline__ void store_raw_slot(u8 **slot, u8 *value)
{
    *slot = value;
}

/* Read the saved allocation before computing its aligned address. */
static __inline__ u8 *load_raw_slot(u8 **slot)
{
    return *slot;
}

/* Save the aligned display address separately from the original allocation. */
static __inline__ void store_aligned_slot(void **slot, void *value)
{
    *slot = value;
}

/* Set up the same pair and reserve a third allocation for the auxiliary target. */
void campaign_init_double_framebuffers_with_aux_buffer(void) {
    u8 *r0;
    u8 *r1;
    u32 mask;
    store_raw_slot(D_801B8088, resource_alloc(0x9603F));
    r1 = D_801B808C = resource_alloc(0x9603F);
    r0 = load_raw_slot(D_801B8088);
    mask = ~0x3F;
    D_801B8084 = (void *)(((u32)r1 + 0x3F) & mask);
    g_resource_state_word = 0;
    D_801B8094 = 0;
    store_aligned_slot(D_801B8080, (void *)(((u32)r0 + 0x3F) & mask));
    func_00019e10();
    boot_mode_message_select(9);
    func_00019fc0();
    func_00019eb0(D_801B8080, 2);
    func_00025a10(0x9A);
    D_800E7A0C = 0;
    func_00042c50(1);
    D_801B8090 = 1;
    D_801B8094 = (s32)resource_alloc(0x9603F);
}

/*
 * Restore mode 2 and the original three buffers. Release the two raw allocations and
 * clear the auxiliary state if its allocation exists.
 */
void campaign_restore_triple_framebuffers(void) {
    u8 **raw;
    func_00019e10();
    boot_mode_message_select(2);
    func_00019fc0();
    func_00019eb0(D_800A8204, 3);
    D_800E7A0C = 1;
    D_800C4BB8 = D_800A8204[0];
    func_00042c50(0);
    raw = D_801B8088;
    D_801B8090 = 1;
    resource_free(raw[0]);
    raw[0] = 0;
    resource_free(D_801B808C);
    D_801B808C = 0;
    if (D_801B8094 != 0) {
        resource_free((void *)D_801B8094);
        g_resource_state_word = 0;
        D_801B8094 = 0;
        g_resource_state_byte_2 = 0;
        g_resource_state_byte_1 = 0;
        g_resource_state_byte_0 = 0;
    }
}

/* Emit the optional auxiliary fill and the gated current target fill when enabled. */
void campaign_emit_framebuffer_clears(void) {
    if (func_00042c30()) {
        func_00025a10(0x9A);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3000A01, 0x300000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE200001C, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000, 0xA00780);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        if (g_resource_state_word != 0) {
            COMBAT_DRAW_PAIR(0xFE000000, g_resource_state_word - 0x80000000);
            COMBAT_DRAW_PAIR(0xFF10027F, g_resource_state_word - 0x80000000);
            COMBAT_DRAW_PAIR(0xF7000000, 0xFFFCFFFC);
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80186380);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
        COMBAT_DRAW_PAIR(0xFF10027F, os_virtual_to_physical(D_800E8210));
        if (D_801B8090 != 0) {
            COMBAT_DRAW_PAIR(0xF7000000, 0x10001);
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80186380);
        }
        /* Rearm the current target fill even if this pass skipped it. */
        D_801B8090 = 1;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3000A01, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

/* Set all three flags, align the auxiliary target on first use and emit clears. */
void campaign_prepare_aux_buffer_and_clear(void) {
    if (func_00042c30()) {
        g_resource_state_byte_2 = 1;
        g_resource_state_byte_1 = 1;
        g_resource_state_byte_0 = 1;
        if (g_resource_state_word == 0) {
            g_resource_state_word = (D_801B8094 + 0x3F) & ~0x3F;
        }
        campaign_emit_framebuffer_clears();
    }
}

/* Release the global handle and start the arena at D_801BA710 up to 0x80400000. */
void campaign_reset_scene_resource_arena(void) {
    boot_resource_global_handle_release();
    func_0004f1bc();
    func_00051e10();
    func_00003798();
    func_0004ef58();
    func_00001314();
    resource_arena_init(D_801BA710, 0x80400000U - (u32)D_801BA710);
    func_0002DEEC();
}

/* Restore the arena at D_80243DB0 with the same end and prepare the handle slot. */
void func_001CF9C0(void) {
    func_00003798();
    func_00001314();
    resource_arena_init(D_80243DB0, 0x80400000U - (u32)D_80243DB0);
    func_0002DEEC();
    func_0004ef60();
    func_00051cc0();
    boot_resource_global_handle_slot_record_prepare();
}

/* Synchronize and submit the shared drawing state at D_801B80B0. */
void func_001CFA18(void)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDC080008, (u32)D_801B80B0);
}

/* === Animation curves and linked transforms === */

/*
 * Sample a curve at time, returning zero for a missing or empty curve. Outside the
 * keys, modes 0, 1 and 2 hold, extrapolate and wrap respectively. Wrapping multiple
 * keys requires a positive time span.
 */
float func_001CFA60(Curve *curve, float time)
{
    CurveKey *left, *right;
    int low, high, middle;
    float firstTime, lastTime, period, leftTangent, rightTangent;
    float span, slope, leftValue, rightValue, leftTime, rightTime;
    float squared, inverse, inverseSquared;
    float cubic, quadratic, tangent, twiceCubic, threeSquared;

    CurveKey *before, *after;
    if (!curve || !curve->n) return 0.0f;
    before = curve->keys;
    if (time < before[0].t) {
        switch (curve->pre) {
        case 1:
            if (curve->n == 1) return before[0].v;
            left = before;
            span = left[1].t - left->t;
            /*
             * Use the adjacent secant only in slope mode 1 with distinct times.
             * Otherwise use the outer tangent, mirrored by the post case below.
             */
            if (curve->slopeMode == 1 && span != 0.0) {
                slope = (left[1].v - left->v) / span;
            } else {
                slope = left->in;
            }
            return left->v - (left->t - time) * slope;
        case 0:
            return before[0].v;
        case 2:
            if (curve->n == 1) return before[0].v;
            span = before[0].t;
            lastTime = before[curve->n - 1].t;
            period = lastTime - span;
            while (time < span) time += period;
            break;
        default:
            return 0.0f;
        }
    }
    after = curve->keys;
    if (time >= after[curve->n - 1].t) {
        switch (curve->post) {
        case 0:
            return after[curve->n - 1].v;
        case 1:
            if (curve->n == 1) return after[0].v;
            left = &after[curve->n - 2];
            right = &after[curve->n - 1];
            span = right->t - left->t;
            if (curve->slopeMode == 1 && span != 0.0) {
                slope = (right->v - left->v) / span;
            } else {
                slope = right->out;
            }
            return right->v + (time - right->t) * slope;
        case 2:
            if (curve->n == 1) return after[0].v;
            span = after[curve->n - 1].t;
            firstTime = after[0].t;
            period = span - firstTime;
            /* Strict comparison leaves an exact final key time at that endpoint. */
            while (time > span) time -= period;
            break;
        default:
            return 0.0f;
        }
    }
    /* Find the right endpoint by binary search, then step back to obtain the left key. */
    low = 1;
    high = curve->n - 1;
    while (low < high) {
        middle = (low + high) / 2;
        left = &curve->keys[middle];
        if (time < left->t) high = middle;
        else low = middle + 1;
    }
    left = &curve->keys[low];
    rightTime = left->t;
    if (time == rightTime) return left->v;
    rightValue = left->v;
    rightTangent = left->in;
    left--;
    leftTime = left->t;
    leftValue = left->v;
    leftTangent = left->out;
    /*
     * The left key selects a hold, linear interpolation or a cubic using its outgoing
     * tangent and the right key's incoming tangent.
     */
    switch (left->interp) {
    case 0:
        return leftValue;
    case 1:
        return leftValue + (rightValue - leftValue) * (time - leftTime) / (rightTime - leftTime);
    case 2:
        span = time - leftTime;
        squared = span * span;
        inverse = D_801B99B0 / (rightTime - leftTime);
        inverseSquared = inverse * inverse;
        cubic = squared * span * inverseSquared;
        quadratic = squared * inverse;
        tangent = cubic - quadratic;
        twiceCubic = 2.0 * cubic * inverse;
        threeSquared = squared * D_801B99B8 * inverseSquared;
        return (twiceCubic - threeSquared) * leftValue + leftValue
             + rightValue * (-twiceCubic + threeSquared)
             + leftTangent * (tangent - quadratic + span)
             + rightTangent * tangent;
    }
    return 0.0f;
}

/* Channels 3 to 5 build the matrix, 0 to 2 scale rows and 6 to 8 set translation. */
static inline void apply_values(float *values, float matrix[4][4])
{
    func_00022e90(matrix, values[3], values[4], values[5]);
    matrix[0][0] *= values[0];
    matrix[0][1] *= values[0];
    matrix[0][2] *= values[0];
    matrix[1][0] *= values[1];
    matrix[1][1] *= values[1];
    matrix[1][2] *= values[1];
    matrix[2][0] *= values[2];
    matrix[2][1] *= values[2];
    matrix[2][2] *= values[2];
    matrix[3][0] = values[6];
    matrix[3][1] = values[7];
    matrix[3][2] = values[8];
}

/* Override only channels with curves. Channel 9 becomes a separate slot scale. */
static inline void apply_curves(float value, Curve **curves,
                   Descriptor15Transform *output, float *values)
{
    s32 i;
    for (i = 0; i < 10; i++) {
        if (curves[i] != 0) {
            values[i] = func_001CFA60(curves[i], value);
        }
    }
    apply_values(values, output->matrix);
    output->scale = values[9];
}

/*
 * Sample each item at frame divided by 30. Start with nine stored values and scale one
 * so a missing curve group still produces a transform.
 */
void func_001CFE68(s32 argument, CurveInput *input, Descriptor15Transform *output)
{
    float values[10];
    float value = (float)argument / 30.0f;
    u32 item;
    u32 component;
    for (item = 0; item < input->count; item++) {
        for (component = 0; component < 9; component++) {
            values[component] = input->values[item][component];
        }
        values[9] = 1.0f;
        if (input->curves[item] != 0) {
            apply_curves(value, input->curves[item], &output[item], values);
        } else {
            apply_values(values, output[item].matrix);
            output[item].scale = 1.0f;
        }
    }
}

/*
 * Compose each indexed matrix with its linked parent in place. The second link selects
 * a parent in the 32 pointer stack, with the root at zero. The result occupies the next
 * depth, so the parent index must leave room for that write.
 */
void campaign_compose_linked_transforms(void *root, SkelCE *s, MtxCE *out) {
    void *m[32];
    u32 i;
    MtxCE *dst;
    void **pm;
    m[0] = root;
    for (i = 0; i < s->n; i++) {
        dst = &out[s->links[i][0]];
        pm = (void **)(s->links[i][1] * 4 + (s32)m);
        guMtxCatF(dst->m, *pm, dst->m);
        pm[1] = dst;
    }
}

/*
 * Convert animation offsets to pointers in place, once per loaded block. This includes
 * the curve groups and their key arrays, records, links and default value pointers.
 */
void campaign_relocate_animation_set(void *data)
{
    CurveInput *input = data;
    u32 i;
    u32 k;
    u32 *entry;
    u32 *curve;

    input->curves = (Curve ***)((u32)input->curves + (u32)input);
    input->records = (u16 (*)[5])((u32)input->records + (u32)input);
    input->field_10 = (void *)((u32)input->field_10 + (u32)input);
    if (input->field_14 != 0) {
        input->field_14 = (u32 *)((u32)input->field_14 + (u32)input);
    }
    input->values = (float **)((u32)input->values + (u32)input);
    for (i = 0; i < input->count; i++) {
        entry = (u32 *)(i * sizeof(*input->curves) + (u32)input->curves);
        if (*entry != 0) {
            *entry += (u32)input;
            curve = (u32 *)input->curves[i];
            for (k = 0; k < 10; k++, curve++) {
                if (*curve != 0) {
                    /*
                     * Each present channel has both a curve offset and a key offset in
                     * its first word.
                     */
                    *curve += (u32)input;
                    *(u32 *)*curve += (u32)input;
                }
            }
        }
    }
    for (i = 0; i < input->count; i++) {
        u16 flags = input->records[i][1];
        /*
         * The high bit requests an additional fixup. The low 15 bits index the optional
         * table.
         */
        if (flags & 0x8000) {
            k = flags & 0x7FFF;
            input->field_14[k] += (u32)input;
        }
    }
    for (i = 0; i < input->count; i++) {
        entry = (u32 *)(i * sizeof(*input->values) + (u32)input->values);
        if (*entry != 0) {
            *entry += (u32)input;
        }
    }
}

/* Allocate a 0x24 byte slot for each nonzero h6, keeping nulls at other record indices. */
void campaign_alloc_animation_slots(SkelCE *s, void **out) {
    u32 i;
    for (i = 0; i < s->n; i++) {
        if (s->recs[i].h6 != 0) {
            out[i] = resource_alloc(0x24);
        } else {
            out[i] = 0;
        }
    }
}

/* === Sprite page lookup and reconstruction === */

/*
 * Walk the variable length page records and return the requested header or null. The
 * container and each page have eight byte headers with different flag meanings.
 */
u8 *campaign_get_image_page_record(u8 *t, u32 page) {
    u32 w;
    s32 h;
    u32 pix;
    u32 sub;
    u32 off;
    u32 i;
    u8 *e;
    u8 f;
    u8 g;
    if (t == 0) {
        return 0;
    }
    f = t[3];
    w = *(u16 *)(t + 4);
    h = *(u16 *)(t + 6);
    /*
     * Container bit 0x02 selects 32 bit pixels with no separate alpha stride. Otherwise
     * 0x04 selects byte indices over 16 bit color, and 0x01 packs two alpha samples per
     * byte.
     */
    if (f & 2) {
        pix = ((w + 3) >> 2 << 4) * h;
        sub = 0;
    } else if (f & 4) {
        pix = ((w + 7) >> 3 << 3) * h;
        if (f & 1) {
            sub = ((w + 15) >> 4 << 3) * h;
        } else {
            sub = pix;
        }
    } else {
        pix = ((w + 3) >> 2 << 3) * h;
        if (f & 1) {
            sub = ((w + 15) >> 4 << 3) * h;
        } else {
            sub = ((w + 7) >> 3 << 3) * h;
        }
    }
    off = 8;
    e = t + 8;
    for (i = 0; i < t[2]; i++) {
        if (i == page) {
            return e;
        }
        /*
         * Page bits 0x01, 0x02 and 0x04 add primary data, alpha data and a 512 byte
         * palette in that order.
         */
        g = e[3];
        off += 8;
        if (g & 1) {
            off += pix;
        }
        if (g & 2) {
            off += sub;
        }
        if (g & 4) {
            off += 0x200;
        }
        e = t + off;
    }
    return 0;
}

/* Return the alpha plane after the header and any primary pixels, or null if absent. */
u8 *campaign_get_image_page_alpha(u8 *t, u32 page) {
    u8 *e = campaign_get_image_page_record(t, page);
    u16 w;
    s32 h;
    s32 stride;
    if (e == 0) {
        return 0;
    }
    w = *(u16 *)(t + 4);
    h = *(u16 *)(t + 6);
    if (e[3] & 2) {
        if (!(e[3] & 1)) {
            return e + 8;
        }
        if (t[3] & 2) {
            stride = ((u32)(w + 3) >> 2) << 4;
        } else if (t[3] & 4) {
            stride = ((u32)(w + 7) >> 3) << 3;
        } else {
            stride = ((u32)(w + 3) >> 2) << 3;
        }
        return e + (stride * h + 8);
    }
    return 0;
}

/* Skip the present pixel planes and return the page palette, or null if absent. */
u8 *campaign_get_image_page_palette(u8 *desc, u32 index) {
    u32 w = *(u16 *)(desc + 4);
    u32 h = *(u16 *)(desc + 6);
    u8 *tex = campaign_get_image_page_record(desc, index);
    u32 off;
    if (tex == 0) {
        return 0;
    }
    off = 8;
    if (tex[3] & 1) {
        if (desc[3] & 2) {
            off = h * (((w + 3) >> 2) << 4) + 8;
        } else if (desc[3] & 4) {
            off = h * (((w + 7) >> 3) << 3) + 8;
        } else {
            off = h * (((w + 3) >> 2) << 3) + 8;
        }
    }
    if (tex[3] & 2) {
        if (desc[3] & 1) {
            off += h * (((w + 15) >> 4) << 3);
        } else {
            off += h * (((w + 7) >> 3) << 3);
        }
    }
    if (tex[3] & 4) {
        return tex + off;
    }
    return 0;
}

/* Subtract alpha nibbles separately so a borrow cannot change the adjacent sample. */
static inline u32 subtract_nibbles(u8 previous, u8 delta, u32 highMask)
{
    u32 high = (previous & 0xF0) - (delta & 0xF0);
    u32 low;
    high &= highMask;
    low = (previous & 0x0F) - (delta & 0x0F);
    return (low & 0x0F) | high;
}

/* Subtract the paired samples for the first byte of a two byte prefix. */
static inline u32 subtract_prefix_nibbles(u8 previous, u8 delta)
{
    u32 high;
    u32 low;
    /* The KMC barrier schedules the high-nibble mask before the two-byte prefix. */
    do {
        high = previous & 0xF0;
    } while (0);
    high -= delta & 0xF0;
    low = (previous & 0x0F) - (delta & 0x0F);
    return (low & 0x0F) | high;
}

/* Return the padded byte count for one plane of the selected format. */
static inline u32 image_bytes(s32 format, u32 width, s32 height)
{
    u32 stride;
    if (format == 3) {
        stride = ((width + 3) >> 2) << 4;
    } else if (format == 2) {
        stride = ((width + 3) >> 2) << 3;
    } else if (format == 1) {
        stride = ((width + 7) >> 3) << 3;
    } else {
        stride = ((width + 15) >> 4) << 3;
    }
    return stride * height;
}

/*
 * Reconstruct page index as a newly allocated single page container. The page reference
 * in field_02 must name a valid page and eventually reach a page that references
 * itself. Each recursive step releases its temporary predecessor.
 */
Header *func_001D0694(Header *header, u32 index)
{
    u32 width = header->width;
    u32 height = header->height;
    s32 primaryStride, alphaStride;
    s32 primaryBytes, alphaBytes;
    Header *record;
    Header *result;
    Header *previous;
    Header *resultRecord;
    if (header->flags & 2) {
        primaryStride = ((width + 3) >> 2) * 16;
        alphaStride = 0;
    } else if (header->flags & 4) {
        primaryStride = ((width + 7) >> 3) * 8;
        if (header->flags & 1) alphaStride = ((width + 15) >> 4) * 8;
        else alphaStride = primaryStride;
    } else {
        primaryStride = ((width + 3) >> 2) * 8;
        if (header->flags & 1) alphaStride = ((width + 15) >> 4) * 8;
        else alphaStride = ((width + 7) >> 3) * 8;
    }
    primaryBytes = primaryStride * (s32)height;
    alphaBytes = alphaStride * (s32)height;
    record = (Header *)campaign_get_image_page_record((u8 *)header, index);
    /*
     * A self reference stores the complete page. Include both headers and copy the
     * payload unchanged, then renumber the page to zero.
     */
    if (index == record->field_02) {
        u32 size = 16;
        if (record->flags & 1) size += primaryBytes;
        if (record->flags & 2) size += alphaBytes;
        if (record->flags & 4) size += 512;
        result = resource_alloc_tree_scan(size);
        bcopy(header, result, 8);
        result->field_02 = 1;
        bcopy(record, result + 1, size - 8);
        ((Header *)(result + 1))->field_02 = 0;
        return result;
    } else {
        u32 size;
        previous = func_001D0694(header, record->field_02);
        size = 16;
        if (record->flags & 1) size += primaryBytes;
        if (record->flags & 2) size += alphaBytes;
        if (record->flags & 4) size += 512;
        result = resource_alloc_tree_scan(size);
        bcopy(header, result, 8);
        resultRecord = result + 1;
        result->field_02 = 1;
        bcopy(record, resultRecord, 8);
        resultRecord->field_02 = 0;
        if (header->flags & 2) {
            /* The 32 bit path combines primary words by XOR. */
            u32 *deltaData = (u32 *)primary_data(header, index);
            u32 *previousData = (u32 *)primary_data(previous, 0);
            u32 *outputData = (u32 *)primary_data(result, 0);
            s32 count = (image_bytes(3, width, height)) >> 2;
            while (count--) {
                *outputData++ = *previousData++ ^ *deltaData++;
            }
        } else if (header->flags & 4) {
            u8 *deltaData = primary_data(header, index);
            u8 *deltaAlpha = campaign_get_image_page_alpha((u8 *)header, index);
            u8 *previousData = primary_data(previous, 0);
            u8 *previousAlpha = campaign_get_image_page_alpha((u8 *)previous, 0);
            u8 *outputData = primary_data(result, 0);
            u8 *outputAlpha = campaign_get_image_page_alpha((u8 *)result, 0);
            if (resultRecord->flags & 1) {
                /*
                 * Page bit 0x08 supplies literal indices. Otherwise subtract deltas
                 * from the previous indices modulo 256.
                 */
                if (resultRecord->flags & 8) {
                    bcopy(deltaData, outputData, image_bytes(1, width, height));
                } else {
                    u32 size = image_bytes(1, width, height);
                    if (size & 1) {
                        u8 deltaValue = *deltaData++;
                        u8 previousValue = *previousData++;
                        size -= 1;
                        *outputData++ = previousValue - deltaValue;
                    }
                    if (size & 2) {
                        {
                            u8 deltaValue = *deltaData++;
                            u8 previousValue = *previousData++;
                            size -= 2;
                            *outputData++ = previousValue - deltaValue;
                        }
                        {
                            u8 previousValue = *previousData;
                            u8 deltaValue = *deltaData++;
                            previousData++;
                            *outputData++ = previousValue - deltaValue;
                        }
                    }
                    while (size) {
                        {
                            u8 deltaValue = *deltaData++;
                            u8 previousValue = *previousData++;
                            size -= 4;
                            *outputData++ = previousValue - deltaValue;
                        }
                        {
                            u8 previousValue = *previousData;
                            u8 deltaValue = *deltaData++;
                            previousData++;
                            *outputData++ = previousValue - deltaValue;
                        }
                        {
                            u8 previousValue = *previousData;
                            u8 deltaValue = *deltaData++;
                            previousData++;
                            *outputData++ = previousValue - deltaValue;
                        }
                        {
                            u8 previousValue = *previousData;
                            u8 deltaValue = *deltaData++;
                            previousData++;
                            *outputData++ = previousValue - deltaValue;
                        }
                    }
                }
            }
            if (resultRecord->flags & 2) {
                /*
                 * The container decides between independent four bit differences and
                 * full byte differences for alpha.
                 */
                if (header->flags & 1) {
                    u32 size = image_bytes(0, width, height);
                    if (size & 1) {
                        u8 deltaValue = *deltaAlpha++;
                        u8 previousValue = *previousAlpha++;
                        size -= 1;
                        *outputAlpha++ = subtract_nibbles(previousValue, deltaValue, ~0U);
                    }
                    if (size & 2) {
                        u32 highMask = ~0x0Fu;
                        {
                            u8 deltaValue = *deltaAlpha++;
                            u8 previousValue = *previousAlpha++;
                            size -= 2;
                            *outputAlpha++ = subtract_prefix_nibbles(previousValue, deltaValue);
                        }
                        {
                            u8 deltaValue = *deltaAlpha++;
                            u8 previousValue = *previousAlpha++;
                            *outputAlpha++ = subtract_nibbles(previousValue, deltaValue, highMask);
                        }
                    }
                    while (size) {
                        u32 highMask = ~0x0Fu;
                        {
                            u8 deltaValue = *deltaAlpha++;
                            u8 previousValue = *previousAlpha++;
                            size -= 4;
                            *outputAlpha++ = subtract_nibbles(previousValue, deltaValue, highMask);
                        }
                        {
                            u8 previousValue = *previousAlpha;
                            u8 deltaValue = *deltaAlpha++;
                            previousAlpha++;
                            *outputAlpha++ = subtract_nibbles(previousValue, deltaValue, highMask);
                        }
                        {
                            u8 previousValue = *previousAlpha;
                            u8 deltaValue = *deltaAlpha++;
                            previousAlpha++;
                            *outputAlpha++ = subtract_nibbles(previousValue, deltaValue, highMask);
                        }
                        {
                            u8 previousValue = *previousAlpha;
                            u8 deltaValue = *deltaAlpha++;
                            previousAlpha++;
                            *outputAlpha++ = subtract_nibbles(previousValue, deltaValue, highMask);
                        }
                    }
                } else {
                    u32 size = image_bytes(1, width, height);
                    if (size & 1) {
                        u8 deltaValue = *deltaAlpha++;
                        u8 previousValue = *previousAlpha++;
                        size -= 1;
                        *outputAlpha++ = previousValue - deltaValue;
                    }
                    if (size & 2) {
                        {
                            u8 deltaValue = *deltaAlpha++;
                            u8 previousValue = *previousAlpha++;
                            size -= 2;
                            *outputAlpha++ = previousValue - deltaValue;
                        }
                        {
                            u8 previousValue = *previousAlpha;
                            u8 deltaValue = *deltaAlpha++;
                            previousAlpha++;
                            *outputAlpha++ = previousValue - deltaValue;
                        }
                    }
                    while (size) {
                        {
                            {
                                u8 deltaValue = *deltaAlpha++;
                                u8 previousValue = *previousAlpha++;
                                size -= 4;
                                *outputAlpha++ = previousValue - deltaValue;
                            }
                            {
                                u8 previousValue = *previousAlpha;
                                u8 deltaValue = *deltaAlpha++;
                                previousAlpha++;
                                *outputAlpha++ = previousValue - deltaValue;
                            }
                        }
                        {
                            u8 previousValue = *previousAlpha;
                            u8 deltaValue = *deltaAlpha++;
                            previousAlpha++;
                            *outputAlpha++ = previousValue - deltaValue;
                        }
                        {
                            u8 previousValue = *previousAlpha;
                            u8 deltaValue = *deltaAlpha++;
                            previousAlpha++;
                            *outputAlpha++ = previousValue - deltaValue;
                        }
                    }
                }
            }
            if (resultRecord->flags & 4) {
                /* Copy all 256 palette entries directly from the requested page. */
                void *palette = campaign_get_image_page_palette((u8 *)header, index);
                void *outputPalette = campaign_get_image_page_palette((u8 *)result, 0);
                bcopy(palette, outputPalette, 512);
            }
        } else if (!(header->flags & 6)) {
            u16 *deltaData = (u16 *)primary_data(header, index);
            u8 *deltaAlpha = campaign_get_image_page_alpha((u8 *)header, index);
            u16 *previousData = (u16 *)primary_data(previous, 0);
            u8 *previousAlpha = campaign_get_image_page_alpha((u8 *)previous, 0);
            u16 *outputData = (u16 *)primary_data(result, 0);
            u8 *outputAlpha = campaign_get_image_page_alpha((u8 *)result, 0);
            if (resultRecord->flags & 1) {
                /*
                 * Direct 16 bit pixels use the same literal flag, with subtraction per
                 * halfword.
                 */
                if (resultRecord->flags & 8) {
                    bcopy(deltaData, outputData, image_bytes(2, width, height));
                } else {
                    s32 count = (image_bytes(2, width, height)) >> 1;
                    while (count--) {
                        *outputData++ = *previousData++ - *deltaData++;
                    }
                }
            }
            if (resultRecord->flags & 2) {
                if (header->flags & 1) {
                    s32 count = image_bytes(0, width, height);
                    while (count--) {
                        u8 previousValue = *previousAlpha++;
                        u8 deltaValue = *deltaAlpha++;
                        *outputAlpha++ = subtract_nibbles(previousValue, deltaValue, ~0x0F);
                    }
                } else {
                    s32 count = image_bytes(1, width, height);
                    while (count--) {
                        *outputAlpha++ = *previousAlpha++ - *deltaAlpha++;
                    }
                }
            }
        }
        resource_free(previous);
        return result;
    }
}

/*
 * Return two consecutive images with separate headers for color and alpha. Indexed
 * pages expand through the supplied halfword table. If requested, copy byte 0x0C of the
 * reconstructed container to valueOut.
 */
void *campaign_decode_sprite_page_and_alpha(Header *input, u32 page, u16 *table, u8 *valueOut)
{
    Header *source = func_001D0694(input, page);
    Header *result;
    Header *secondary;
    u32 width;
    u32 height;
    u8 flags;
    s32 secondaryBytes;
    s32 sourceStride;
    s32 secondaryStride;
    s32 primaryBytes;
    s32 destinationStride;
    u8 *secondaryDestination;
    u16 *destination;
    u8 *indices;
    u8 *primary;
    u8 *auxiliary;
    u32 y;

    if (source == 0) return 0;
    if (valueOut != 0) *valueOut = ((u8 *)source)[12];
    width = source->width;
    height = source->height;
    destinationStride = ((width + 3) >> 2) * 8;
    primaryBytes = destinationStride * (s32)height;
    if (source->flags & 4) {
        sourceStride = ((width + 7) >> 3) * 8;
        if (source->flags & 1) secondaryStride = ((width + 15) >> 4) * 8;
        else secondaryStride = sourceStride;
    } else {
        sourceStride = destinationStride;
        if (source->flags & 1) secondaryStride = ((width + 15) >> 4) * 8;
        else secondaryStride = ((width + 7) >> 3) * 8;
    }
    secondaryBytes = secondaryStride * (s32)height;
    {
        s32 allocationBytes = secondaryBytes + 16;
        result = resource_alloc(primaryBytes + allocationBytes);
    }
    /* The second header follows the padded 16 bit color plane, before its alpha pixels. */
    secondary = (Header *)((u8 *)result + (primaryBytes + 8));
    result->magic0 = 0x36;
    result->magic1 = 0x34;
    result->field_02 = 0;
    result->flags = 2;
    result->width = width;
    result->height = height;
    secondary->magic0 = 0x36;
    secondary->magic1 = 0x34;
    secondary->field_02 = 4;
    flags = source->flags;
    secondary->width = width;
    secondary->height = height;
    /* Packed alpha maps to size 0 and byte alpha to size 1. */
    secondary->flags = (flags ^ 1) & 1;
    destination = (u16 *)(result + 1);
    secondaryDestination = (u8 *)(secondary + 1);
    if (source->flags & 4) {
        indices = primary_data(source, 0);
        bcopy(campaign_get_image_page_alpha((u8 *)source, 0), secondaryDestination, secondaryBytes);
        for (y = 0; y < height; y++) {
            u32 remaining = width;
            u16 *destinationRow = destination;
            u8 *sourceRow = indices;
            if (remaining & 1) {
                *destination++ = table[*indices++];
                remaining--;
            }
            if (remaining & 2) {
                *destination++ = table[*indices++];
                *destination++ = table[*indices++];
                remaining -= 2;
            }
            while (remaining != 0) {
                *destination++ = table[*indices++];
                *destination++ = table[*indices++];
                *destination++ = table[*indices++];
                *destination++ = table[*indices++];
                remaining -= 4;
            }
            /*
             * Expand only the visible width, then step by each plane's own padded
             * stride.
             */
            destination = (u16 *)((u8 *)destinationRow + destinationStride);
            indices = sourceRow + sourceStride;
        }
    } else {
        primary = primary_data(source, 0);
        auxiliary = campaign_get_image_page_alpha((u8 *)source, 0);
        bcopy(primary, destination, primaryBytes);
        bcopy(auxiliary, secondaryDestination, secondaryBytes);
    }
    resource_free(source);
    return result;
}

/* === Sprite pool and sequence readers === */

/* Allocate and clear ten sprite entries of 0x5C bytes each. */
void campaign_init_sprite_pool(void) {
    void *p = resource_alloc(0x398);
    D_801BA6F8 = p;
    bzero(p, 0x398);
}

/* Release populated parts and each entry's tables, then clear the shared pool pointer. */
void func_001D143C(void) {
    u32 i, j;
    if (D_801BA6F8 != 0) {
        for (i = 0; i < 10; i++) {
            for (j = 0; j < D_801BA6F8[i].count; j++) {
                if (D_801BA6F8[i].parts[j] != 0) {
                    resource_free(D_801BA6F8[i].parts[j]);
                }
            }
            resource_free(D_801BA6F8[i].p08);
            resource_free(D_801BA6F8[i].p3C);
            resource_free(D_801BA6F8[i].p38);
            resource_free(D_801BA6F8[i].p58);
            resource_free(D_801BA6F8[i].p28);
        }
        resource_free(D_801BA6F8);
        D_801BA6F8 = 0;
    }
}

/*
 * Read one pose key from the matching nonzero sprite ID and animation. Return one after
 * filling out or zero for an index beyond the key count. The count read assumes a valid
 * ID and pose table.
 */
s32 func_001D1554(s32 id, s32 animation, u32 index, KeyOut1CE *out) {
    Ent1CE *entry = D_801BA6F8;
    s32 remaining = 9;
    u8 *table;
    u16 *keys;
    Key1CE *key;
    do {
        if (entry->id != 0 && entry->id == id) {
            table = entry->p3C;
            goto found;
        }
        entry++;
    } while (remaining--);
    table = 0;
found:
    if (table != 0) {
        keys = (u16 *)(table + ((s32 *)table)[animation]);
    } else {
        keys = 0;
    }
    /* A halfword count precedes the array of 16 byte keys. */
    if (index < *keys++) {
        keys = (u16 *)((Key1CE *)keys + index);
        key = (Key1CE *)keys;
        out->index = index;
        out->a = key->a;
        out->b = key->b;
        out->c = key->c;
        out->d = key->d;
        out->e = key->e;
        out->f = key->f;
        /* Each axis stores ten fractional bits, giving steps of 1/1024. */
        out->sx = (key->sx >> 10) + (key->sx & 0x3FF) / 1024.0f;
        out->sy = (key->sy >> 10) + (key->sy & 0x3FF) / 1024.0f;
        return 1;
    }
    return 0;
}

/*
 * Return the opcode at command index in the sprite's animation, or zero past the count.
 * The ID and command table must exist. Lengths 2 to 4 supply one to three operands.
 * Only write the supplied outputs that have operands.
 */
u8 campaign_read_sprite_sequence_command(s32 id, s32 animation, u32 index, u8 *p1, u8 *p2, u8 *p3) {
    Ent1CE *entry = D_801BA6F8;
    s32 remaining = 9;
    u8 *table;
    u8 *cursor;
    u32 count;
    u32 i;
    do {
        if (entry->id != 0 && entry->id == id) {
            table = entry->p38;
            goto found;
        }
        entry++;
    } while (remaining--);
    table = 0;
found:
    if (table != 0) {
        cursor = (u8 *)(((s32 *)table)[animation] + (s32)table);
    } else {
        cursor = 0;
    }
    /*
     * At the table relative offset, a byte counts commands. D_801B8098 gives each
     * length including its opcode, so changes to a length shift all following commands.
     */
    count = *cursor++;
    for (i = 0; i < count; i++) {
        if (i == index) {
            /*
             * For example, func_001D5E08 uses the first two operands of opcode 1 for
             * image and delay. This reader only extracts the bytes.
             */
            switch (D_801B8098[cursor[0]]) {
                case 2:
                    if (p1 != 0) {
                        *p1 = cursor[1];
                    }
                    break;
                case 3:
                    if (p1 != 0) {
                        *p1 = cursor[1];
                    }
                    if (p2 != 0) {
                        *p2 = cursor[2];
                    }
                    break;
                case 4:
                    if (p1 != 0) {
                        *p1 = cursor[1];
                    }
                    if (p2 != 0) {
                        *p2 = cursor[2];
                    }
                    if (p3 != 0) {
                        *p3 = cursor[3];
                    }
                    break;
            }
            return cursor[0];
        }
        cursor += D_801B8098[cursor[0]];
    }
    return 0;
}

/* === Start menu images and available actions === */

/* Load a direct resource for index -1 or look up the indexed entry in its directory. */
static inline void load_slot(Descriptor15SceneSlot *slot, s32 archive, s32 index)
{
    if (index == -1) slot->data = campaign_load_resource(archive);
    else slot->data = campaign_load_indexed_resource(archive, index);
}

/*
 * Return the number of usable previews among all three supplied IDs. The menu only
 * needs their presence and releases each returned copy immediately.
 */
static inline s32 count_available(const s32 *ids)
{
    s32 i = 0;
    s32 available = 0;
    for (; i < 3; i++) {
        void *resource = boot_resource_probe_dispatch_result_build(ids[i]);
        if (resource != 0) {
            resource_free(resource);
            available++;
        }
    }
    return available;
}

/*
 * The mode is the last visible index, including the option row. With no previews, show
 * three rows and start on the first action. With any preview, show four rows and start
 * on the load action.
 */
static inline void init_selection(Descriptor15SlotState *state)
{
    /* The expression produces 2 or 3. The last cursor position is y = 140 + 14 * mode. */
    state->row.mode = (count_available(D_801B80C4) != 0 ? 3 : 0) | 2;
    state->row.x = 110;
    state->row.y = state->row.mode == 2 ? 140 : 154;
}

/*
 * Reset the scene arena and load the 17 images into zeroed slots. Initialize the
 * scrolling rates, probe the action layout and start fully covered with no pending
 * result.
 */
void campaign_start_menu_init(void)
{
    s32 i;
    Descriptor15SlotState *state;

    campaign_reset_scene_resource_arena();
    D_801B80C0 = resource_alloc(17 * sizeof(Descriptor15SceneSlot));
    bzero(D_801B80C0, 17 * sizeof(Descriptor15SceneSlot));
    /* Slots 0 to 3 use fixed positions. Slots 4 to 6 cycle at (22, 127). */
    for (i = 0; i < 4; i++) load_slot(&D_801B80C0[i], 0x32E9FE, i);
    for (i = 0; i < 3; i++) load_slot(&D_801B80C0[i + 4], 0x35AAF4, i);
    /* Slots 7 and 9 both use entry zero. The draw path mirrors slot 9 horizontally. */
    for (i = 0; i < 2; i++) load_slot(&D_801B80C0[i + 7], 0x35B51A, i);
    load_slot(&D_801B80C0[9], 0x35B51A, 0);
    /*
     * Slot 10 supplies five layers. Slot 11 and the footer images in 12 and 16 appear
     * later.
     */
    load_slot(&D_801B80C0[10], 0x35C16E, -1);
    load_slot(&D_801B80C0[11], 0x362C1C, -1);
    load_slot(&D_801B80C0[12], 0x3699A2, -1);
    load_slot(&D_801B80C0[16], 0x01A904C2, -1);
    /* Slots 13, 14 and 15 supply the blinking image, five row slices and the cursor. */
    load_slot(&D_801B80C0[13], 0x369B14, -1);
    load_slot(&D_801B80C0[14], 0x369DA2, -1);
    load_slot(&D_801B80C0[15], 0x369FE8, -1);
    for (i = 0; i < 4; i++) {
        D_801B80C0[i].state.row.x = 0;
        D_801B80C0[i].state.row.y = D_801B80D0[i];
    }
    /*
     * The update subtracts each rate from x and wraps at one image width. The middle
     * layer also varies its horizontal offset by scanline during drawing.
     */
    for (i = 0; i < 2; i++) {
        state = &D_801B80C0[i + 7].state;
        state->motion.x = 0;
        state->motion.y = i == 0 ? 16 : 176;
        state->motion.rate = i == 0 ? 0.5f : 1.0f;
        state->motion.field0C = 0;
        state->motion.field10 = 0;
    }
    {
        Descriptor15SceneSlot *slots = D_801B80C0;
        state = &slots[9].state;
        state->motion.x = 0;
        state->motion.y = 64;
        state->motion.rate = 0.75f;
        state->motion.field0C = 0;
        state->motion.field10 = 0;
        slots[13].state.bytes[0] = 0;
        slots[13].state.row.y = 0;
    }
    /*
     * The cursor has a position immediately. The visible row mask starts clear until
     * the input handler derives it from y.
     */
    D_801B80C0[14].state.bytes[0] = 0;
    init_selection(&D_801B80C0[15].state);
    D_801BA530 = 255;
    D_801BA538 = 0;
    D_801BA534 = 0;
    D_801BA53C = 0;
    D_801BA540 = 0;
    D_801BA544 = 0;
    D_801BA545 = 0;
    D_801BA6EC = 0;
    D_801BA6E1 = 0;
    D_801BA6F0 = 0;
    func_00003564(0, 1, 1, 1, 1, 1, 0x2000);
}

/* Free the image if present and clear the slot pointer. */
static inline void free_slot(Descriptor15SceneSlot *slot)
{
    if (slot->data != 0) {
        resource_free(slot->data);
        slot->data = 0;
    }
}

/* Release all 17 images before freeing the slot array and restoring the resource arena. */
void campaign_start_menu_cleanup(void)
{
    s32 index;
    for (index = 0; index < 4; index++) {
        free_slot(&D_801B80C0[index]);
    }
    for (index = 0; index < 3; index++) {
        free_slot(&D_801B80C0[index + 4]);
    }
    for (index = 0; index < 3; index++) {
        free_slot(&D_801B80C0[index + 7]);
    }
    free_slot(&D_801B80C0[10]);
    free_slot(&D_801B80C0[11]);
    free_slot(&D_801B80C0[12]);
    free_slot(&D_801B80C0[16]);
    free_slot(&D_801B80C0[13]);
    free_slot(&D_801B80C0[14]);
    free_slot(&D_801B80C0[15]);
    resource_free(D_801B80C0);
    D_801B80C0 = 0;
    func_001CF9C0();
}

/* === Start menu input and fresh campaign reset === */

/*
 * Move the cursor, update its highlight, then act on the resulting row. The last row
 * toggles an option in place. Other rows store a result and begin the exit fade. The
 * campaign reset waits until the end of that transition.
 */
static void func_001D1DAC(void) {
    Descriptor15SceneSlot *t = D_801B80C0;
    /*
     * Each slot spans 0x24 bytes. Offset 0x220 reaches slot 15 after its image pointer.
     * The three halfwords are x, y and the last visible row index.
     */
    s16 *mode = (s16 *)((u8 *)t + 0x220);
    u8 *flags = t[14].state.bytes;
    u8 *opt;
    s32 i;
    /*
     * Up and down have independent repeat tests. Wrap in 14 pixel steps, alternate
     * between two sound channels and reset only the phase timer on each move.
     */
    if (D_800E8700 & 0x800) {
        mode[1] -= 14;
        if (mode[1] < 0x8C) {
            mode[1] = mode[2] * 14 + 0x8C;
        }
        func_0003fb94(D_801B80D8[D_801BA53C], 6);
        D_801BA53C++;
        if (D_801BA53C >= 2) {
            D_801BA53C = 0;
        }
        D_801BA6F0 = 0;
    }
    if (D_800E8700 & 0x400) {
        mode[1] += 14;
        if (mode[1] > mode[2] * 14 + 0x8C) {
            mode[1] = 0x8C;
        }
        func_0003fb94(D_801B80D8[D_801BA53C], 6);
        D_801BA53C++;
        if (D_801BA53C >= 2) {
            D_801BA53C = 0;
        }
        D_801BA6F0 = 0;
    }
    /*
     * One bit per visible row, numbered from zero at y = 140. Shifting by the last row
     * index isolates the option.
     */
    *flags = 1 << ((mode[1] - 0x8C) / 14);
    if (*flags >> mode[2]) {
        if (D_800E8700 & 0x8300) {
            /*
             * Any bit in 0x8300 toggles bit zero of D_800E9C11. Pass the resulting zero
             * test to D_800EA8CC. Toggling alone leaves the phase timer running.
             */
            opt = (u8 *)&D_800E9C0A + 7;
            *opt ^= 1;
            func_0003FE5C(*opt == 0);
            func_0003fb94(D_801B80D8[D_801BA53C], 6);
            D_801BA53C++;
            if (D_801BA53C >= 2) {
                D_801BA53C = 0;
            }
        }
    } else if (D_800E8100 & 0x9000) {
        /*
         * Either new press in 0x9000 confirms an action. The option branch above
         * consumes that row without producing a result.
         */
        func_0003fb94(&D_800EB240, 0);
        func_0003fd74(&g_bgm_sound_channel, 0x1E);
        for (i = 0; i < 3; i++) {
            if ((*flags >> i) & 1) {
                break;
            }
        }
        /*
         * Results start at 1. The shorter menu skips source slice 1 in draw_rows, so
         * its second action still returns 3.
         */
        D_801BA545 = i + 1;
        if (mode[2] == 2 && D_801BA545 == mode[2]) {
            D_801BA545 = 3;
        }
        D_801BA6F0 = 0;
        D_801BA6EC++;
    }
}

/*
 * Clear campaign data for result 1 before the boot scene starts story dispatch. For
 * changes to starting data, account for the calls after the clears and the final copy
 * of defaults. The menu option at byte 9 survives that copy.
 */
static void func_001D207C(void) {
    u8 keep;
    bzero(g_player_character_records, 0x15E0);
    bzero(g_scenario_character_records, 0x1450);
    /*
     * 0x4E2 covers 50 squad records of 0x19 bytes each, even though SQUAD_RECORD_COUNT
     * is 30. The legion clear covers ten 0x0B byte records.
     */
    bzero(g_squad_records, 0x4E2);
    bzero(g_legion_records, 0x6E);
    /* Each pool includes counts, maximum HP, 120 HP entries and 120 status bytes. */
    bzero(&g_player_soldier_pool, 0x16C);
    bzero(&g_scenario_soldier_pool, 0x16C);
    bzero(g_item_inventory, 0xA0);
    bzero(g_equipment_inventory, 0x458);
    /* The order arrays are separate from the character, squad and legion data. */
    bzero(g_character_roster_order, 0x64);
    bzero(g_army_squad_order, 0x32);
    bzero(g_army_legion_order, 0xA);
    bzero(D_80196A38, 0x20);
    bzero(D_80197168, 0x10);
    bzero(D_801951B0, 0x240);
    D_80186FF0 = 0;
    func_0005ac70();
    calendar_init_default_state();
    /*
     * Offset 9 from D_800E9C08 is the same option as offset 7 from D_800E9C0A. Save it
     * across the assignment of all nine halfwords.
     */
    keep = ((u8 *)&D_800E9C08)[9];
    D_800E9C08 = D_800ABD80;
    ((u8 *)&D_800E9C08)[9] = keep;
}

/* === Start menu timing and results === */

/* Enter interactive phase 14 immediately with the fade and phase timer cleared. */
static inline void skip_phase(void)
{
    if (D_801BA530) D_801BA530 = 0;
    D_801BA6F0 = 0;
    D_801BA6EC = 14;
}

/* Count this update toward duration and reset the timer when advancing a phase. */
static inline void wait_phase(s32 duration)
{
    if (++D_801BA6F0 >= duration) {
        D_801BA6F0 = 0;
        D_801BA6EC++;
    }
}

/* Cycle the three image indices from 0 through 2 and back to 0. */
static inline s32 cycle_index(s32 old)
{
    if (old == 2) return 0;
    return old + 1;
}

/*
 * Advance the background, opening sequence and menu. Return zero while running. On the
 * fourth update in phase 18, return the chosen action or 4 if there was none.
 *
 * boot_scene_route_story_and_state_requests uses 1 for story startup, 2 for replacement
 * state 18 and 3 for child 23. Result 4 advances the selector for children 11 and 12.
 */
s32 campaign_start_menu_update(void)
{
    s32 i;
    s32 phase;
    /* The image cycle advances every six updates, even before the skip checks. */
    if (++D_801BA534 == 6) {
        D_801BA538 = cycle_index(D_801BA538);
        D_801BA534 = 0;
    }
    for (i = 0; i < 3; i++) {
        s32 offset;
        Descriptor15SceneSlot *slot;
        /* Keep the byte offset as the loop induction variable. */
        do {
            offset = (i + 7) * sizeof(Descriptor15SceneSlot);
        } while (0);
        slot = (Descriptor15SceneSlot *)((u8 *)D_801B80C0 + offset);
        /* Discard any fractional overshoot when a whole tile has scrolled off. */
        slot->state.motion.x -= slot->state.motion.rate;
        if (slot->state.motion.x <= -slot->data->w) slot->state.motion.x = 0;
    }
    phase = D_801BA6EC;
    /*
     * Only phases 2 through 16 can jump to the menu. A jump returns before dispatch, so
     * the opening press cannot also confirm an action on this call.
     */
    if ((u32)(phase - 2) < 15) {
        if (!D_801BA544) {
            u32 keys;
            /*
             * With ROM bit 0x20 set, any press in D_800C4B28 works. Otherwise require
             * 0x1000.
             */
            if (story_event_read_masked_rom_word(32)) {
                keys = D_800C4B28;
            } else {
                keys = D_800C4B28 & 0x1000;
            }
            if (keys) {
                D_801BA544 = 1;
                skip_phase();
                return 0;
            }
        } else if (phase >= 15 && !D_801BA545 && D_800E9BE4) {
            /*
             * After entry, held input can interrupt phases 15 or 16 only while no
             * action is pending.
             */
            skip_phase();
            return 0;
        }
    }
    switch (D_801BA6EC) {
    case 0:
        D_801BA6E1 = 1;
        D_801BA6EC++;
        break;
    case 1:
        /* Request BGM 0 once, then reduce the cover from 255 to zero over ten updates. */
        if (!D_801BA6F0) func_0003FC40(&g_bgm_sound_channel, 0, 10);
        D_801BA530 = 255 - ++D_801BA6F0 * 255 / 10;
        if (D_801BA6F0 >= 10) {
            D_801BA6F0 = 0;
            D_801BA530 = 0;
            D_801BA6EC++;
        }
        break;
    /*
     * After the initial 240 update hold, phases 3 through 7 reveal the layers. Phases 8
     * and 9 hold them, 10 fades them together, 11 waits and 12 brings in slot 11.
     */
    case 2: wait_phase(240); break;
    case 9: case 11: wait_phase(120); break;
    case 3: case 4: case 5: case 6: case 7: case 8: case 10: case 12:
        wait_phase(80);
        break;
    case 13: {
        /*
         * Offset 0x1D8 is slot 13's state. Testing the old counter against 20 toggles
         * its first byte once per 21 calls starting at zero.
         */
        u8 *record = (u8 *)D_801B80C0 + 0x1D8;
        s16 *counter = (s16 *)(record + 2);
        s16 ticks = *counter;
        *counter = ticks + 1;
        if (ticks == 20) {
            *counter = 0;
            record[0] ^= 1;
        }
        break;
    }
    case 14:
        func_001D1DAC();
        /*
         * Movement resets D_801BA6F0 but leaves D_801BA540 alone. Once the latter
         * reaches 2000, the old phase count must reach 201, taking 202 tests from zero
         * without a reset.
         */
        if (D_801BA540 >= 2000) {
            /*
             * Writing 2001 here makes the final increment produce 2002 and miss the
             * equality test below.
             */
            D_801BA540 = 2001;
            if (D_801BA6F0++ >= 201) {
                D_801BA6F0 = 0;
                D_801BA6EC = 15;
            }
        }
        break;
    case 15: case 16:
        /*
         * Both exit paths raise cover with the same ten step ramp and share the phase
         * counter.
         */
        D_801BA530 = ++D_801BA6F0 * 255 / 10;
        if (D_801BA6F0 >= 10) {
            D_801BA530 = 255;
            D_801BA6F0 = 0;
            D_801BA6EC = 17;
        }
        break;
    case 17:
        /* Disable drawing on the second call, then count four more updates in phase 18. */
        if (++D_801BA6F0 != 1) {
            D_801BA6E1 = 0;
            D_801BA6F0 = 0;
            D_801BA6EC = 18;
        }
        break;
    case 18:
        if (++D_801BA6F0 == 4) {
            /*
             * Only a fresh start clears the campaign. An unset result returns 4 without
             * clearing it.
             */
            if (D_801BA545 == 1) func_001D207C();
            return D_801BA545 ? D_801BA545 : 4;
        }
        break;
    }
    /*
     * This independent timeout forces phase 16 on equality only. The early jumps to
     * phase 14 bypass the increment, and this test does not reset the phase counter.
     */
    if (++D_801BA540 == 2001) D_801BA6EC = 16;
    return 0;
}

/* === Scrolling layers and menu drawing === */

/* Clipping advances the texture origin in units of 1/32 texel. */
#define MIRRORED_DELTA ((s32)(~0u << step_shift))
#define CLIPPED_TEXEL(origin, pixel, step) \
    ((s16)(step) < 0 ? (origin) - NONNEGATIVE(ADJUST(pixel, step)) \
                     : (origin) - NONPOSITIVE(ADJUST(pixel, step)))

/* Draw a region with a negative horizontal texture step, ignoring a null image. */
void campaign_draw_image_region_mirrored_x(SizeCE *image, s32 left, s32 top, s32 width, s32 height, s32 x, s32 y)
{
    if (!image) return;
    {
        s32 coord_shift = (func_00042c30() ? 3 : 0) | 2;
        s32 step_shift = func_00042c30() ? 9 : 10;
        s32 stride = campaign_image_row_bytes(image->unk0[3], width);
        s32 rows = 0x1000 / stride;
        s32 row;
        if (image->unk0[2] == 2) rows = 0x800 / stride;
        for (row = 0; row < height; row += rows) {
            s32 size = rows;
            s32 source_row;
            if (height - row < size) size = height - row;
            source_row = top + row;
            campaign_load_texture_tile(image + 1, 0, 0, image->unk0[2], image->unk0[3],
                          campaign_image_aligned_width(image->unk0[3], image->w), image->h, left, source_row,
                          left + campaign_image_aligned_width(image->unk0[3], width) - 1, source_row + size - 1,
                          0, 0, 0, 0, 0, 0, 0);
            SYNC();
            EMIT(0xE4000000 | (CLIPPED(x + width) << 12) | CLIPPED(y + row + size),
                 (CLIPPED(x) << 12) | CLIPPED(y + row));
            {
                u32 preceding, end_texel;
                s32 tile_width, s_start;
                CombatDrawCommand *command;
                u32 t_start;

                command = g_display_list_cursor++;
                command->first = 0xE1000000;
                /*
                 * Start at left plus the aligned full image width minus one, in units
                 * of 1/32 texel.
                 */
                tile_width = campaign_image_aligned_width(image->unk0[3], image->w);
                preceding = (u32)left - 1;
                end_texel = preceding + tile_width;
                s_start = (u32)end_texel << 5;
                t_start = (u32)source_row << 5;
                command->second =
                    ((s16)SCALED(x) < 0 ? (u32)(u16)CLIPPED_TEXEL(s_start, x, MIRRORED_DELTA) << 16
                                        : (u32)(u16)s_start << 16) |
                    (SCALED(y + row) < 0 ? (u32)CLIPPED_TEXEL(t_start, y + row, DELTA) & 0xFFFF
                                         : t_start & 0xFFFF);
            }
            EMIT(0xF1000000, ((u32)(u16)MIRRORED_DELTA << 16) | (u16)DELTA);
            SYNC();
        }
        EMIT(0xE0000000, 0);
    }
}

#undef CLIPPED
#define CLIPPED(pixel) ((u32)NONNEGATIVE((s16)(pixel)) & 0xFFF)
#undef ADJUST
#define ADJUST(pixel, delta) (((s16)(pixel) * (s16)(delta)) >> 7)
#undef CORRECTION
#define CORRECTION(pixel, delta) ((s16)(delta) < 0 ? NONNEGATIVE(ADJUST(pixel, delta)) : NONPOSITIVE(ADJUST(pixel, delta)))

/* Clipping tests S as a halfword and T as a full shifted coordinate. */
#undef DRAW_RECT
#define DRAW_RECT(left, top, right, bottom, texture_s, texture_t) { \
    SYNC(); \
    EMIT(0xE4000000 | (CLIPPED(right) << 12) | CLIPPED(bottom), \
         (CLIPPED(left) << 12) | CLIPPED(top)); \
    EMIT(0xE1000000, \
         ((u32)(((s16)(left) < 0) ? (u16)((texture_s) - CORRECTION(left, DELTA)) : (u16)(texture_s)) << 16) | \
         (u16)((texture_t) - ((s32)(top) < 0 ? CORRECTION(top, DELTA) : 0))); \
    EMIT(0xF1000000, (((u32)DELTA & 0xFFFF) << 16) | ((u32)DELTA & 0xFFFF)); \
    SYNC(); \
}

/* Draw one source scanline at the already scaled horizontal coordinate. */
static inline void draw_scan_line(s32 screen_x, s32 scan, s32 coord_shift, s32 width,
                                  SizeCE *image, s32 step_shift, s32 y)
{
    s32 source_row, size, rows, row, stride;

    stride = campaign_image_row_bytes(image->unk0[3], width);
    rows = 4096 / stride;
    if (image->unk0[2] == 2) {
        rows = 2048 / stride;
    }
    for (row = 0; row < 1; row += rows) {
        size = rows;
        if (1 - row < size) {
            size = 1 - row;
        }
        source_row = scan + row;
        campaign_load_texture_tile(image + 1, 0, 0, image->unk0[2], image->unk0[3],
                      campaign_image_aligned_width(image->unk0[3], image->w), image->h, 0, source_row,
                      campaign_image_aligned_width(image->unk0[3], width) - 1, source_row + size - 1,
                      0, 0, 0, 0, 0, 0, 0);
        DRAW_RECT(screen_x, SCALED(y + row), SCALED(width) + screen_x, SCALED(y + row + size),
                  0, (u32)source_row << 5);
    }
}

/*
 * Tile layers 0 and 2 six times, mirroring 2. Draw layer 1 by scanline in seven
 * columns.
 */
static void func_001D2AB4(s32 index)
{
    Descriptor15SceneSlot *slot;
    Descriptor15SlotState *state;
    s32 step_shift, column, x;
    SizeCE *image;
    s32 coord_shift;

    slot = D_801B80C0 + (index + 7);
    image = slot->data;
    state = &slot->state;
    coord_shift = (func_00042c30() ? 3 : 0) | 2;
    step_shift = func_00042c30() ? 9 : 10;
    x = (s32)slot->state.motion.x;
    if (index == 1) {
        s32 limit = D_801B80E0[state->motion.field0C];

        /*
         * Move two units per draw until equal, then select the next of 12 targets.
         * Starting from zero requires even targets to reach equality.
         */
        if (state->motion.field10 < limit) {
            state->motion.field10 += 2;
        } else if (state->motion.field10 > limit) {
            state->motion.field10 -= 2;
        } else if ((u32)++state->motion.field0C >= 12) {
            state->motion.field0C = 0;
        }

        column = 0;
        do {
            s32 scan;
            for (scan = 0; scan < image->h; ++scan) {
                s32 source_line, y;
                u32 width;
                s32 height, screen_x, offset, half_height;

                height = image->h;
                source_line = scan;
                half_height = height / 2;
                /*
                 * Center the horizontal shift at half height. Integer division happens
                 * before doubling.
                 */
                offset = state->motion.field10 * (source_line - half_height) / half_height * 2;
                width = image->w;
                screen_x = SCALED(x + column * width) + offset;
                y = (s32)(state->motion.y + (float)scan);
                draw_scan_line(screen_x, source_line, coord_shift, width, image, step_shift, y);
            }
            EMIT(0xE0000000, 0);
        } while (++column < 7);
    } else {
        for (column = 0; column < 6; column++) {
            if (index == 2) {
                s32 width = image->w;
                s32 screen_x = x + column * width;
                s32 y = (s32)state->motion.y;
                campaign_draw_image_region_mirrored_x(image, 0, 0, width, image->h, screen_x, y);
            } else {
                s32 width = image->w;
                campaign_draw_image(image, x + column * width, (s32)state->motion.y);
            }
        }
    }
}

#define LOAD_SLOT_PALETTE(img) { \
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)(img) + (campaign_image_pixel_bytes(0, (img)->w, (img)->h) + 8))); \
    COMBAT_DRAW_PAIR(0xE8000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

/* Draw 11 pixel footer slices from slots 12 and 16 according to D_80170794(1). */
static void func_001D30B8(s32 opacity) {
    SizeCE *s = D_801B80C0[12].data;
    SizeCE *t;
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    LOAD_SLOT_PALETTE(s);
    if (story_event_read_masked_rom_word(1)) {
        campaign_draw_image_region(s, 0, 11, s->w, 11, 0x80, 200);
    } else {
        campaign_draw_image_region(s, 0, 0, s->w, 11, 0x50, 200);
        campaign_draw_image_region(s, 0, 11, s->w, 11, 0xB0, 200);
    }
    t = D_801B80C0[16].data;
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    LOAD_SLOT_PALETTE(t);
    if (!story_event_read_masked_rom_word(1)) {
        campaign_draw_image_region(t, 0, 0, t->w, 11, 0x40, 0xD4);
    }
}

/* When the blink flag is set, draw the upper third or lower two thirds of slot 13. */
static void func_001D338C(void) {
    Descriptor15SceneSlot *t = D_801B80C0;
    SizeCE *s;
    if (t[13].state.bytes[0] == 0) {
        return;
    }
    s = t[13].data;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    LOAD_SLOT_PALETTE(s);
    campaign_draw_image_region(s, 0, (D_800E82C4 & 1) ? 0 : s->h / 3, s->w,
                             (D_800E82C4 & 1) ? s->h / 3 : s->h * 2 / 3, 0x5D, 0x90);
}

/*
 * Map five source slices to three or four visible rows. The highlight follows the
 * visible index while the image lookup follows the source index. Keep the 14 pixel
 * pitch in sync with cursor movement.
 */
static inline void draw_rows(SizeCE *image, u8 *flags, const Descriptor15SlotState *state)
{
    s32 visible_row = 0;
    s32 row = 0;
    s32 y = 142;
    for (; row < 4; row++) {
        u32 red, green, blue;
        u16 height;
        /* Hide the load slice without consuming a visible row or moving y. */
        if ((state->row.mode == 2) & (row == 1)) {
            continue;
        }
        /* The option byte substitutes slice 4 for 3 at the same screen position. */
        if (row == 3 && D_800E9C11 != 0) {
            row = 4;
        }
        /* Selected rows use full intensity and all others use 128. Alpha stays at 255. */
        if (((*flags) >> visible_row) & 1) {
            red = green = blue = 255;
        } else {
            red = green = blue = 128;
        }
        COMBAT_DRAW_PAIR(0xFA000000, (red << 24) | (green << 16) | (blue << 8) | 255);
        /*
         * The source height sets the slice size. Screen spacing stays fixed at 14
         * pixels.
         */
        height = image->h / 5;
        campaign_draw_image_region(image, 0, row * height, image->w, height, 130, y);
        visible_row++;
        y += 14;
    }
}

/* Draw slot 14 with its own highlight mask and the cursor layout from slot 15. */
static void func_001D359C(void)
{
    Descriptor15SceneSlot *slots = D_801B80C0;
    SizeCE *image = slots[14].data;
    u8 *flags = slots[14].state.bytes;
    const Descriptor15SlotState *state = &slots[15].state;

    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    LOAD_SLOT_PALETTE(image);
    draw_rows(image, flags, state);
}

/* Draw the cursor at the stored position, two pixels above its row's image origin. */
static void func_001D37EC(void)
{
    Descriptor15SceneSlot *slots = D_801B80C0;
    SizeCE *image = slots[15].data;

    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
    LOAD_SLOT_PALETTE(image);
    campaign_draw_image(image, slots[15].state.row.x, slots[15].state.row.y);
}

/* Apply a full screen cover only for nonzero alpha. */
static void func_001D3938(u8 alpha)
{
    if (alpha != 0) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3001001, 0);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xFA000000, alpha);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE44FC3BC, 0);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

/* Use the layer tables to place four strips of six pixels each from slot 10. */
static inline void draw_layer(s32 slot, s32 opacity)
{
    s32 src_y = D_801B8128[slot];
    s32 dst_y = D_801B812C[slot] + 32;
    SizeCE *image = D_801B80C0[10].data;
    s32 i;
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | (u8)opacity);
    for (i = 0; i < 4; i++) {
        campaign_draw_image_region(image, 0, src_y, image->w, 6, 32, dst_y);
        src_y += 6;
        dst_y += 6;
    }
}

/* Draw the indexed scene image at its stored row coordinates. */
static inline void draw_scene_slot(s32 index)
{
    Descriptor15SceneSlot *slot = &D_801B80C0[index];
    campaign_draw_image(slot->data, slot->state.row.x, slot->state.row.y);
}

/*
 * When enabled, interleave the fixed images with scrolling layers and the three image
 * cycle. The phase controls the foreground. Apply the final cover after the foreground
 * so that the rows and cursor fade with it.
 */
void campaign_start_menu_draw(void)
{
    s32 layer;
    if (!D_801BA6E1) return;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDC080008, (u32)D_801B8198);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8130);
    draw_scene_slot(0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFF73B9);
    func_001D2AB4(0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    draw_scene_slot(1);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFF73B9);
    func_001D2AB4(2);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    draw_scene_slot(2);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFF73B9);
    func_001D2AB4(1);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8110);
    COMBAT_DRAW_PAIR(0xFA000000, 0);
    campaign_draw_image(D_801B80C0[D_801BA538 + 4].data, 22, 127);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8130);
    draw_scene_slot(3);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    switch (D_801BA6EC) {
    case 3: case 4: case 5: case 6: case 7:
        /* Earlier layers stay fully visible while the next uses the 80 update ramp. */
        for (layer = 0; layer < D_801BA6EC - 3; layer++) draw_layer(layer, 255);
        draw_layer(layer, D_801BA6F0 * 255 / 80);
        break;
    case 8: case 9:
        draw_layer(0, 255);
        draw_layer(1, 255);
        draw_layer(2, 255);
        draw_layer(3, 255);
        draw_layer(4, 255);
        break;
    case 10:
        /* Fade all five together with the inverse ramp. Phase 11 draws none of them. */
        draw_layer(0, 255 - D_801BA6F0 * 255 / 80);
        draw_layer(1, 255 - D_801BA6F0 * 255 / 80);
        draw_layer(2, 255 - D_801BA6F0 * 255 / 80);
        draw_layer(3, 255 - D_801BA6F0 * 255 / 80);
        draw_layer(4, 255 - D_801BA6F0 * 255 / 80);
        break;
    case 12:
        /* Slot 11 and the footer follow the ramp in phase 12. */
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | (u8)(D_801BA6F0 * 255 / 80));
        campaign_draw_image(D_801B80C0[11].data, 30, 40);
        func_001D30B8(D_801BA6F0 * 255 / 80);
        break;
    case 13: case 16:
        {
            Descriptor15SceneSlot *slots = D_801B80C0;
            COMBAT_DRAW_PAIR(0xFA000000, -1);
            campaign_draw_image(slots[11].data, 30, 40);
        }
        func_001D30B8(255);
        /*
         * Phase 16 can occur before or after menu entry. The latch chooses between the
         * blinking image and the active menu rows.
         */
        if (!D_801BA544) {
            func_001D338C();
            break;
        }
        goto draw_last;
    case 14: case 15:
        {
            Descriptor15SceneSlot *slots = D_801B80C0;
            COMBAT_DRAW_PAIR(0xFA000000, -1);
            campaign_draw_image(slots[11].data, 30, 40);
        }
        func_001D30B8(255);
draw_last:
        func_001D359C();
        func_001D37EC();
        break;
    }
    /* D_801BA533 reads the low byte of the fade word at D_801BA530. */
    func_001D3938(D_801BA533);
    COMBAT_DRAW_PAIR(0xD7000000, 0);
}
