/*
 * Campaign save selection and load scene. Descriptor15ImageScene holds the three
 * preview sources, their rendered images, the cursor and the animated slots. D_801BA6EC
 * tracks the phase, D_801BA6F0 counts updates and D_801BA6E1 records cancellation in
 * this scene.
 *
 * To change the default slot, check both func_001DF5F4 and frame 96 of
 * save_menu_update_load_scene. To change what a load does, follow D_801B8BD0 into
 * save_menu_apply_load_result. Drawing reads summary copies. The game applies a full
 * record only on the accepted path.
 *
 * Keep the frame 95 overlay build, frame 96 selection, animation freeze and jump to 142
 * together when retiming the animation. The timer for fades and preview setup runs
 * separately from the animation frame.
 */

#include "common/bcopy.h"
#include "common/ob64_runtime_strings.h"
#include "common/types.h"
#include "game/boot_euler_matrix.h"
#include "game/boot_mode_message_fields.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/descriptor_15_animation.h"
#include "game/ovl03_curve.h"
#include "game/descriptor_15_archive.h"
#include "game/descriptor_15_frame.h"
#include "game/descriptor_15_image_scene.h"
#include "game/descriptor_15_image_slots.h"
#include "game/descriptor_15_indexed_pixels.h"
#include "game/descriptor_15_load_palette.h"
#include "game/descriptor_15_palettes.h"
#include "game/dispatch_view.h"
#include "game/sound_channel_services.h"
#include "game/sound_channel_table.h"

typedef struct {
    u32 field00, count;
    Curve ***curves;
    u16 (*records)[5];
    void *field_10;
    u32 *field_14;
    float **values;
} CurveInput;

typedef struct {
    float m[4][4];
    s32 pad;
} MtxCE;

float func_001CFA60(Curve *curve, float time);
void func_001CFE68(s32 frame, CurveInput *set, Descriptor15Transform *transforms);
void campaign_compose_linked_transforms(void *animation, SkelCE *set, MtxCE *matrix);

/*
 * Preview layout from army_write_progress_summary. Byte 0 counts consecutive set flags
 * starting at 1 and stopping at the first gap or before flag 5. Bytes 1 and 2 hold the
 * scene number and category. A Clock420 starts at offset 4 and the 17 byte protagonist
 * name starts at offset 8.
 */
typedef struct {
    u8 kind, number, category, unused;
    u16 value;
    u8 detail[2];
    u8 text[1];
} ImageTextRecord;

/* Origins for the three summaries followed by the three direct color images. */
static s32 D_801B8B30[][2] = {
    { 20, 34 }, { 20, 24 }, { 12, 24 }, { 16, 40 }, { 16, 40 }, { 16, 40 }
};
/* The first six columns supply tile arguments. Column 6 selects the draw mode. */
static s32 D_801B8B60[][7] = {
    { 0, 2, 5, 6, 12, 0, 0 },
    { 2, 2, 4, 5, 0, 0, 1 },
    { 1, 1, 5, 5, 15, 15, 1 }
};
static s32 D_801B8BB4[7] = { 2, 2, 0, 0, 0, 0, 0 };
/* Cursor positions 0, 1 and 2 map to these record IDs. ID 14 holds separate settings. */
static s32 D_801B8BD0[] = { 0, 1, 15 };
static Descriptor15ImageScene *image_scene = 0;
static Descriptor15Archive *image_archive = 0;
static Descriptor15Slot *D_801B8BE4 = 0;
static s32 D_801B8BE8 = -1;
static s32 D_801B8BEC = 0;

/* Keep the slot displacement separate from the images field offset. */
static inline SizeCE **scene_image_slot(s32 index)
{
    Descriptor15ImageScene *scene = image_scene;
    u32 offset = (u32)index * sizeof(scene->images[0]);
    u32 field = (u8 *)scene->images - (u8 *)scene;
    return (SizeCE **)((u8 *)(offset + (u32)scene) + field);
}

extern const u16 D_80190CF0[][4];
extern const u16 D_80190CC0[][4];
/* Scene labels and chapter selectors. Unnamed entries share the empty string. */
extern const char D_801B9B88[];
static const char s_scene_801B87F0[16] = "Castro Canyon";
static const char s_scene_801B8800[16] = "Zenobian Border";
static const char s_scene_801B8810[16] = "Crenel Canyon";
static const char s_scene_801B8820[12] = "Volmus Mine";
static const char s_scene_801B882C[12] = "Volmus Mine";
static const char s_scene_801B8838[16] = "Tenne Plains";
static const char s_scene_801B8848[8] = "Alba";
static const char s_scene_801B8850[16] = "Dardunnelles";
static const char s_scene_801B8860[20] = "Gunther Piedmont";
static const char s_scene_801B8874[8] = "Mylesia";
static const char s_scene_801B887C[12] = "Gules Hills";
static const char s_scene_801B8888[20] = "Tremos Mountains";
static const char s_scene_801B889C[16] = "Fair Heights";
static const char s_scene_801B88AC[20] = "Temple of Berthe";
static const char s_scene_801B88C0[12] = "Capitrium";
static const char s_scene_801B88CC[8] = "Celesis";
static const char s_scene_801B88D4[20] = "Tremos Mountains";
static const char s_scene_801B88E8[16] = "Sable Lowlands";
static const char s_scene_801B88F8[16] = "Audvera Heights";
static const char s_scene_801B8908[8] = "Soathon";
static const char s_scene_801B8910[16] = "Mount Ithaca";
static const char s_scene_801B8920[16] = "Azure Plains";
static const char s_scene_801B8930[12] = "Wentinus";
static const char s_scene_801B893C[16] = "Mount Keryoleth";
static const char s_scene_801B894C[8] = "Tybell";
static const char s_scene_801B8954[8] = "Argent";
static const char s_scene_801B895C[16] = "Vert Plateau";
static const char s_scene_801B896C[16] = "Aurua Plains";
static const char s_scene_801B897C[12] = "Barpheth";
static const char s_scene_801B8988[8] = "Latium";
static const char s_scene_801B8990[20] = "The Blue Basilica";
static const char s_scene_801B89A4[8] = "Ptia";
static const char s_scene_801B89AC[8] = "Romulus";
static const char s_scene_801B89B4[12] = "Wentinus";
static const char s_scene_801B89C0[16] = "Dardunnelles";
static const char s_scene_801B89D0[16] = "Mount Keryoleth";
static const char s_scene_801B89E0[8] = "Winnea";
static const char s_scene_801B89E8[16] = "Castle Talpaea";
static const char s_scene_801B89F8[16] = "Fort Romulus";
static const char s_scene_801B8A08[8] = "Alba";
static const char s_scene_801B8A10[12] = "Prologue";
static const char s_scene_801B8A1C[8] = "Ch. 1";
static const char s_scene_801B8A24[8] = "Ch. 2";
static const char s_scene_801B8A2C[8] = "Ch. 3";
static const char s_scene_801B8A34[8] = "Ch. 4";
static const char D_801B8A3C[8] = "No Data";
static const char *const D_801B8A44[] = {
    D_801B9B88, s_scene_801B87F0, s_scene_801B8800, s_scene_801B8810,
    s_scene_801B8820, s_scene_801B882C, s_scene_801B8838, s_scene_801B8848,
    s_scene_801B8850, s_scene_801B8860, D_801B9B88, s_scene_801B8874,
    s_scene_801B887C, D_801B9B88, s_scene_801B8888, D_801B9B88,
    s_scene_801B889C, s_scene_801B88AC, s_scene_801B88C0, D_801B9B88,
    s_scene_801B88CC, s_scene_801B88D4, s_scene_801B88E8, s_scene_801B88F8,
    s_scene_801B8908, s_scene_801B8910, s_scene_801B8920, s_scene_801B8930,
    s_scene_801B893C, D_801B9B88, s_scene_801B894C, s_scene_801B8954,
    D_801B9B88, s_scene_801B895C, s_scene_801B896C, s_scene_801B897C,
    s_scene_801B8988, s_scene_801B8990, s_scene_801B89A4, s_scene_801B89AC,
    D_801B9B88, D_801B9B88, D_801B9B88, s_scene_801B89B4,
    s_scene_801B89C0, s_scene_801B89D0, s_scene_801B89E0, s_scene_801B89E8,
    s_scene_801B89F8, D_801B9B88, D_801B9B88, D_801B9B88,
    D_801B9B88, s_scene_801B8A08,
};
static const char *const D_801B8B1C[] = {
    s_scene_801B8A10, s_scene_801B8A1C, s_scene_801B8A24, s_scene_801B8A2C,
    s_scene_801B8A34,
};

extern u16 D_801B8BF0[];
extern const char D_801B9B8C[]; /* "%s Scene %d" */
extern const char D_801B9B98[]; /* "999:59:59" */
extern const char D_801B9BA4[]; /* "%d:%02d:%02d" */
extern CombatDrawCommand D_801B8C20[];
extern u16 D_800C4B28;
extern u8 D_801B8C78[];
extern u8 D_80187031;
extern s32 D_801BA6F0;
extern s32 D_801BA6EC;
extern u8 D_801BA6E1;
extern SoundChannel g_bgm_sound_channel;
extern SoundChannel D_800EB290;
extern SoundChannel D_800EB1F0;
extern u16 D_800E8100;
extern u8 D_801936AA;
extern u16 g_state_slot_status;
extern u16 *D_800C4BBC;
extern s16 D_801B8CF0[];
extern CombatDrawCommand D_801B8C80[];
extern CombatDrawCommand D_801B8C50[];

u32 func_0000ABE0(const u8 *source);
u32 boot_lzss_decompress(u8 *destination, const u8 *source);
void guMtxF2L(float matrix[4][4], void *fixed);
u32 campaign_image_aligned_width(s32 size, u32 width);
void campaign_load_texture_tile(void *image, u32 textureMemory, u32 tile,
                   int type, int format, int width, int height,
                   int x0, int y0, int x1, int y1, u32 palette,
                   u32 cms, u32 cmt, u32 masks, u32 maskt,
                   u32 shifts, u32 shiftt);
u32 resource_read_header_size(u32 key);
void *resource_dma_read(void *destination, u32 key);
void campaign_relocate_animation_set(void *set);
s32 rand(void);
u16 func_0004f3c8(s8 *text);
u8 func_0004f2e4(u8 character, s32 alternate);
s32 func_00050620(u8 **cursor);
u8 *func_000507e8(s32 id);
s32 sprintf(char *buffer, const char *format, ...);
void guMtxIdent(void *matrix);
void *boot_resource_probe_dispatch_result_build(s32 id);
void campaign_reset_scene_resource_arena(void);
void func_0004ef60(void);
void func_00051cc0(void);
void boot_resource_probe_dispatch_apply(s32 key);
void func_0003fd74(SoundChannel *channel, s32 duration);
void func_00054d64(s32 key, u16 id, s16 left, s16 top, s16 right, s16 bottom);
void boot_resource_probe_finalize(s32 id);
s32 story_event_read_masked_rom_word(s32 mask);
void story_event_reload_programs(void);
s32 func_0004813C(s32 mask);
void story_event_free_programs(void);
void boot_resource_probe_dispatch_prepare(s32 id);
void func_00051e10(void);
void func_0004f1bc(void);
void func_001CF9C0(void);

/* === Animation artwork and pixel conversion === */

/*
 * Return an allocated copy of a one based entry in the scene art archive. An invalid
 * signature or index returns null. This directory supplies slot resources independently
 * of the save records.
 */
void *save_menu_load_archive_entry(u32 index)
{
    u8 *result = 0;
    Descriptor15Archive *archive = image_archive;
    u32 offset;
    u32 bytes;
    u8 *source;
    u8 *decoded;

    /* Zero wraps out of range on this unsigned subtraction. */
    index--;
    if (archive->signature == 0x4D583300 && index < archive->count) {
        void *directory = archive + 1;
        /*
         * Flag 0x02 selects 16 bit offsets. Adjacent archive offsets delimit each
         * entry.
         */
        if (archive->flags & 2) {
            u16 *entry = directory;
            u32 start, end;
            start = entry[index];
            end = entry[index + 1];
            bytes = end - start;
            offset = start;
        } else {
            u32 *entry = directory;
            u32 start, end;
            /* The KMC barrier keeps the range start live through the length calculation. */
            do {
                start = entry[index];
                end = entry[index + 1];
                bytes = end - start;
                offset = start;
            } while (0);
        }
        source = (u8 *)archive + offset;
        /*
         * Flag 0x01 selects LZSS. Only the raw copy uses the directory length as its
         * output size.
         */
        if (archive->flags & 1) {
            decoded = resource_alloc(func_0000ABE0(source));
            boot_lzss_decompress(decoded, source);
            result = decoded;
        } else {
            decoded = resource_alloc(bytes);
            bcopy(source, decoded, bytes);
            result = decoded;
        }
    }
    return result;
}

/* Expand five bits per color channel and map the low bit to zero or full alpha. */
static inline u32 expand_color(u32 pixel)
{
    u32 color;
    color = ((pixel & 0xF800) << 16) | ((pixel & 0x7C0) << 13) | ((pixel & 0x3E) << 10);
    if (pixel & 1) return color | 0xFF;
    return color;
}

/* Read one direct or indexed pixel as RGBA, returning zero for unsupported pairs. */
static u32 func_001DC064(u8 *pixels, void *palette, s32 format, s32 size, s32 width,
                  s32 height, u32 x, s32 y)
{
    u16 *colors = (u16 *)palette;
    u32 row = campaign_image_row_bytes(size, width) * y;
    u32 color = 0;

    u8 index;
    switch (format) {
    case 0:
        switch (size) {
        case 2: color = expand_color(*(u16 *)(pixels + (x * 2 + row))); break;
        case 3: color = *(u32 *)(pixels + (x * 4 + row)); break;
        }
        break;
    case 2:
        switch (size) {
        case 0:
            index = pixels[row + (x >> 1)];
            /* Even columns use the high nibble, odd columns the low nibble. */
            index = (x & 1) ? (index & 15) : (index >> 4);
            color = expand_color(colors[index]);
            break;
        case 1:
            color = expand_color(colors[pixels[row + x]]);
            break;
        }
        break;
    }
    return color;
}

/* Pack the high five bits of each component and force the opacity bit on. */
static inline u16 pack_color(u32 color)
{
    return ((color >> 16) & 0xF800) | ((color >> 13) & 0x7C0)
         | ((color >> 10) & 0x3E) | 1;
}

/* Return the first matching packed color index, or count on a miss. */
static inline u32 find_color(u16 *palette, u32 count, u32 color)
{
    u32 index;
    u16 packed = pack_color(color);
    for (index = 0; index < count; index++) {
        if (palette[index] == packed) {
            break;
        }
    }
    return index;
}

/* Write a direct color or a palette index, preserving the neighboring packed pixel. */
static inline void write_pixel(void *pixels, void *palette, s32 format, s32 size, s32 width,
                               u32 column, s32 y, u32 color)
{
    u8 *output = pixels;
    u16 *colors = palette;
    u32 row = campaign_image_row_bytes(size, width) * y;
    switch (format) {
    case 0:
        switch (size) {
        case 2: {
            u16 *destination = (u16 *)(output + (column * 2 + row));

            /* Finish computing the destination before packing the color. */
            do {
                *destination = pack_color(color);
            } while (0);
            break;
        }
        case 3:
            *(u32 *)(output + (column * 4 + row)) = color;
            break;
        }
        break;
    case 2:
        switch (size) {
        case 0: {
            /*
             * A miss returns 16 here or 256 below, which becomes zero at the stored
             * index width.
             */
            u32 index = find_color(colors, 16, color);
            u32 original = output[row + (column >> 1)];
            u32 nibble;
            if (column & 1) {
                nibble = index & 15;
                original &= 0xF0;
            } else {
                original &= 15;
                nibble = index << 4;
            }
            original |= nibble;
            output[row + (column >> 1)] = original;
            break;
        }
        case 1:
            output[row + column] = find_color(colors, 256, color);
            break;
        }
        break;
    }
}

/* Copy nonzero alpha pixels at (left, top) without clipping or alpha blending. */
void save_menu_blit_nontransparent_pixels(SizeCE *destination, SizeCE *source, s32 left, s32 top)
{
    u8 *input = (u8 *)(source + 1);
    u8 *output = (u8 *)(destination + 1);
    u16 *input_palette = (u16 *)first_palette(source);
    u16 *output_palette = (u16 *)first_palette(destination);
    s32 x, y;

    for (y = 0; y < source->h; y++) {
        for (x = 0; x < source->w; x++) {
            u32 color = func_001DC064(input, input_palette, source->unk0[2], source->unk0[3],
                                      source->w, source->h, x, y);
            if (color & 0xFF) {
                write_pixel(output, output_palette, destination->unk0[2], destination->unk0[3],
                            destination->w, left + x, top + y, color);
            }
        }
    }
}

/* === Animated image strips and camera === */

/*
 * Reassign image indices by animation record starting at frame 96. The groups use
 * templates 14 and 15, preview images 8 to 10, the current color image and grids 6 and
 * 7 at different points in the transition.
 */
static void func_001DC4D8(void)
{
    Descriptor15ImageScene *scene = image_scene;
    Descriptor15Resources *resources = &scene->animation.resources;
    s32 frame = resources->frame;
    u32 i;
    if (frame < 96) return;
    for (i = 0; i < resources->set->n; i++) {
        Descriptor15Slot *slot = resources->slots[i];
        if (slot == 0) continue;
        /*
         * Slots 40 to 48 change at 144 and 156. Slots 31 to 39 keep the color image
         * until 156.
         */
        if (i >= 40 && i < 49) {
            if ((u32)(frame - 96) < 48) slot->index = 14;
            else if ((u32)(frame - 144) < 12) slot->index = 10;
            else slot->index = 6;
        } else if (i >= 31 && i < 40) {
            slot->index = (u32)(frame - 96) < 60 ? image_scene->color : 6;
        } else if ((i >= 158 && i < 176) || (i >= 176 && i < 194)) {
            if (frame >= 96) slot->index = 6;
        } else if (i >= 49 && i < 67) {
            /* Both groups of 18 keep their preview through frame 156, one frame longer. */
            if ((u32)(frame - 96) < 48) slot->index = 15;
            else if (frame >= 157) slot->index = 7;
            else slot->index = 8;
        } else if (i >= 67 && i < 85) {
            if ((u32)(frame - 96) < 48) slot->index = 15;
            else if (frame >= 157) slot->index = 7;
            else slot->index = 9;
        }
    }
}

/* Draw the slot's transformed strip with its current palette and return zero. */
s32 func_001DC638(Descriptor15Slot *slot)
{
    Descriptor15ImageScene *scene;
    SizeCE *image;
    s32 *settings;
    s32 index;
    guMtxF2L(slot->transform->matrix, D_801969B0);
    COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0);
    index = slot->index;
    scene = image_scene;
    image = scene->images[index];
    settings = slot->index < 3 ? D_801B8B60[slot->index] : D_801B8BB4;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (D_801B8BE8 != settings[6]) {
        if (settings[6]) {
            COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
        } else {
            COMBAT_DRAW_PAIR(0xE200001C, 0x552078);
        }
        D_801B8BE8 = settings[6];
    }
    if (image->unk0[2] == 2) {
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        /*
         * values maps a selection to an image index. This access has no local guard for
         * the initial selection of -1.
         */
        if (image_scene->values[image_scene->selection] == slot->index) {
            DESCRIPTOR15_LOAD_PALETTE(second_palette(image));
        } else {
            DESCRIPTOR15_LOAD_PALETTE(first_palette(image));
        }
    } else {
        COMBAT_DRAW_PAIR(0xE3001001, 0);
    }
    campaign_load_texture_tile((u8 *)(image + 1), 0, 0, image->unk0[2], image->unk0[3],
                  campaign_image_aligned_width(image->unk0[3], image->w), image->h,
                  slot->left, 0, slot->right, image->h - 1, 0,
                  settings[0], settings[1], settings[2], settings[3], settings[4], settings[5]);
    if (slot->resource != 0) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xDB060038, (u32)slot->resource - 0x80000000u);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xDE000000, 0x0E000000);
    }
    COMBAT_DRAW_PAIR(0xD8380002, 0x40);
    D_801969B0++;
    return 0;
}

/* Return the strip group endpoint used as its origin, or zero outside the groups. */
static s32 func_001DCA34(s32 index)
{
    if ((u32)(index - 13) < 9) return 13;
    if ((u32)(index - 22) < 9) return 22;
    if ((u32)(index - 31) < 9) return 39;
    if ((u32)(index - 40) < 9) return 48;
    if ((u32)(index - 49) < 18) return 49;
    if ((u32)(index - 67) < 18) return 67;
    if ((u32)(index - 85) < 18) return 102;
    if ((u32)(index - 104) < 18) return 121;
    if ((u32)(index - 122) < 18) return 122;
    if ((u32)(index - 140) < 18) return 140;
    if ((u32)(index - 158) < 18) return 175;
    if ((u32)(index - 176) < 18) return 193;
    return 0;
}

/*
 * Attach archive resources to the populated animation slots. Split 144 pixels into nine
 * strips of 16 or eighteen of 8, counting from the opposite endpoint for reversed
 * groups. Both horizontal bounds are inclusive.
 */
static void func_001DCAFC(SkelCE *set, Descriptor15Transform *transforms, Descriptor15Slot **slots)
{
    s32 index;
    Descriptor15Archive *archive = resource_alloc(resource_read_header_size(0x39FAFC));

    resource_dma_read(archive, 0x39FAFC);
    image_archive = archive;
    for (index = 0; index < set->n; index++) {
        RecCE *record;
        if (slots[index] == 0) {
            continue;
        }
        bzero(slots[index], sizeof(Descriptor15Slot));
        slots[index]->draw = func_001DC638;
        record = &set->recs[index];
        if (record->h6 == 0) {
            continue;
        }
        slots[index]->transform = &transforms[index];
        /* h6 selects the archive entry. The halfword at offset 2 selects the image. */
        slots[index]->resource = save_menu_load_archive_entry(record->h6);
        slots[index]->index = *(u16 *)(record->unk0 + 2);
        slots[index]->field0C = *(u16 *)(record->unk0 + 4);
        if ((u32)index - 13 < 9 || (u32)index - 22 < 9) {
            slots[index]->left = ((u32)index - func_001DCA34(index)) * 16;
            {
                s32 edge = index + 1;
                s32 origin = func_001DCA34(index);
                slots[index]->right = (edge - origin) * 16 - 1;
            }
        } else if ((u32)index - 31 < 9 || (u32)index - 40 < 9) {
            slots[index]->left = (func_001DCA34(index) - index) * 16;
            {
                s32 edge = index - 1;
                s32 origin = func_001DCA34(index);
                slots[index]->right = (origin - edge) * 16 - 1;
            }
        } else if ((u32)index - 85 < 18 || (u32)index - 104 < 18 ||
                   (u32)index - 158 < 18 || (u32)index - 176 < 18) {
            slots[index]->left = (func_001DCA34(index) - index) * 8;
            {
                s32 edge = index - 1;
                s32 origin = func_001DCA34(index);
                slots[index]->right = (origin - edge) * 8 - 1;
            }
        } else if ((u32)index - 49 < 18 || (u32)index - 67 < 18 ||
                   (u32)index - 122 < 18 || (u32)index - 140 < 18) {
            slots[index]->left = ((u32)index - func_001DCA34(index)) * 8;
            {
                s32 edge = index + 1;
                s32 origin = func_001DCA34(index);
                slots[index]->right = (edge - origin) * 8 - 1;
            }
        } else if (index < 13) {
            SizeCE *image = image_scene->images[*(u16 *)(record->unk0 + 2)];
            slots[index]->left = 0;
            slots[index]->right = campaign_image_aligned_width(image->unk0[3], image->w) - 1;
        } else {
            slots[index]->left = 0;
            slots[index]->right = 0;
        }
        /* Save the original record number in top before compacting the draw list. */
        slots[index]->top = index;
        slots[index]->bottom = 0;
        if ((u32)index - 158 < 18) {
            slots[index]->index = image_scene->color;
        }
        {
            Descriptor15ImageScene *scene = image_scene;
            Descriptor15Slot *slot = slots[index];
            scene->slots[scene->last_slot++] = slot;
        }
    }
    resource_free(image_archive);
    image_archive = 0;
}

/* Relocate the camera tables in place and seed eye and target from the view array. */
static inline void load_camera(Descriptor15CameraView *view)
{
    Descriptor15CameraData *camera;
    u32 *groups;
    s32 index;

    view->data = campaign_load_indexed_resource(0x395218, 1);
    camera = view->data;
    camera->groups = (u32 **)((u32)camera->groups + (u32)camera);
    camera->view = (float *)((u32)camera->view + (u32)camera);
    *camera->groups = (u32 *)((u32)*camera->groups + (u32)camera);
    groups = *camera->groups;
    for (index = 0; index < 10; index++) {
        if (groups[index] != 0) {
            u32 *entry = (u32 *)(groups[index] + (u32)camera);
            groups[index] = (u32)entry;
            *entry += (u32)camera;
        }
    }
    view->fovy = 12.88f;
    view->near_plane = 100.0f;
    view->far_plane = 500.0f;
    view->eye[0] = camera->view[0];
    view->eye[1] = camera->view[1];
    view->eye[2] = camera->view[2];
    view->at[0] = camera->view[3];
    view->at[1] = camera->view[4];
    view->at[2] = camera->view[5];
}

/* Use one slot array and leave holes in the pointer table where h6 is zero. */
static inline void fill_slots(SkelCE *set, Descriptor15Slot **out)
{
    u32 index;

    D_801B8BE4 = resource_alloc(set->n * sizeof(*D_801B8BE4));
    for (index = 0; index < set->n; index++) {
        if (set->recs[index].h6 != 0) {
            out[index] = &D_801B8BE4[index];
        } else {
            out[index] = 0;
        }
    }
}

/*
 * Load set and camera from entries 0 and 1 of the same directory. Start at frame 10
 * with an identity root and one block for transforms and pointers rounded up to 64
 * bytes.
 */
static void func_001DCE74(void)
{
    Descriptor15ImageScene *scene = image_scene;
    Descriptor15Resources *resources = &scene->animation.resources;
    u32 bytes;

    resources->set = campaign_load_indexed_resource(0x395218, 0);
    campaign_relocate_animation_set(resources->set);
    bytes = resources->set->n * sizeof(Descriptor15Transform) + resources->set->n * sizeof(Descriptor15Slot *);
    if (bytes & 63) {
        bytes = (bytes & ~63u) + 64;
    }
    resources->allocation = resource_alloc(bytes);
    bzero(resources->allocation, bytes);
    resources->transforms = (Descriptor15Transform *)resources->allocation;
    resources->slots = (Descriptor15Slot **)(resources->allocation + resources->set->n * sizeof(Descriptor15Transform));
    fill_slots(resources->set, resources->slots);
    func_001DCAFC(resources->set, resources->transforms, resources->slots);
    guMtxIdentF(scene->animation.root.matrix);
    scene->animation.resources.frame = 10;
    scene->animation.root.scale = 1.0f;
    load_camera(&image_scene->camera);
}

/* Draw seven entries forward, then scan backward for scales of at least 0.8. */
static void func_001DD0C8(void)
{
    Descriptor15ImageScene *scene = image_scene;
    Descriptor15Slot *slot;
    s32 index;

    D_801B8BE8 = -1;
    for (index = 0; index < 7; index++) {
        slot = image_scene->slots[index];
        /* Frames 96 through 141 omit original records 2, 3 and 6 from the first pass. */
        if ((u32)(scene->animation.resources.frame - 96) < 46) {
            if ((u32)((u16)slot->top - 2) < 2 || slot->top == 6) {
                continue;
            }
        }
        if (slot != 0 && slot->transform->scale != 0.0f) {
            slot->draw(slot);
        }
    }
    for (index = image_scene->last_slot; index >= 7; index--) {
        slot = image_scene->slots[index];
        if (slot != 0 && slot->transform->scale >= 0.8f) {
            slot->draw(slot);
        }
    }
}

/* === Preview templates and decoration === */

/*
 * Return a new image based on the original or mirrored template chosen by alternate.
 * Direct color uses 16 bit pixels. Indexed copies carry separate normal and selected
 * palettes of 256 colors each.
 */
SizeCE *save_menu_create_image_from_template(s32 direct_color, s32 alternate)
{
    u8 format = 2, size = 1;
    u32 colors = 256;
    SizeCE *source, *image;

    if (direct_color) {
        format = 0;
        size = 2;
        colors = 0;
    }
    source = alternate ? image_scene->templates[1] : image_scene->templates[0];
    {
        s32 palette_bytes = colors * 2;
        s16 header_bytes = palette_bytes + sizeof(SizeCE);
        image = resource_alloc(campaign_image_pixel_bytes(size, source->w, source->h) + header_bytes + palette_bytes);
    }
    image->unk0[0] = '6';
    image->unk0[1] = '4';
    image->unk0[2] = format;
    image->unk0[3] = size;
    image->w = source->w;
    image->h = source->h;
    if (colors != 0) {
        bzero(first_palette(image), 0x400);
        /*
         * Both palettes share the first 64 colors. Override four colors starting at
         * index 0x80.
         */
        bcopy(first_palette(source), first_palette(image), 0x80);
        bcopy(D_80190CF0, first_palette(image) + 0x100, 8);
        bcopy(first_palette(source), second_palette(image), 0x80);
        bcopy(D_80190CC0, second_palette(image) + 0x100, 8);
        bcopy(source + 1, image + 1, campaign_image_pixel_bytes(size, source->w, source->h));
    } else {
        save_menu_blit_nontransparent_pixels(image, source, 0, 0);
    }
    return image;
}

/* Allocate a 144 by 112 overlay and seed its selection palettes. */
static SizeCE *func_001DD48C(void)
{
    s32 format = 2;
    u32 bytes = campaign_image_pixel_bytes(1, 144, 112);
    SizeCE *image = resource_alloc(bytes + 0x408);
    image->unk0[0] = '6';
    image->unk0[1] = '4';
    image->unk0[2] = format;
    image->unk0[3] = 1;
    image->w = 144;
    image->h = 112;
    /*
     * The clear starts after the eight byte header. Its length extends 0x200 bytes past
     * the requested allocation size.
     */
    bzero(image + 1, bytes + 0x600);
    bcopy(D_80190CF0, first_palette(image) + 0x100, 8);
    bcopy(D_80190CC0, second_palette(image) + 0x100, 8);
    bcopy(D_801B8BF0, first_palette(image) + 0x140, 48);
    ((u16 *)second_palette(image))[0x83] = 0xE7AF;
    return image;
}

/* Read a four or eight bit template index from the padded row. */
static inline u8 read_index(void *data, u8 size, u16 width, u32 x, u32 y)
{
    u8 *pixels = data;
    u32 row = campaign_image_row_bytes(size, width) * y;
    u8 color = 0;

    switch (size) {
    case 0:
        color = pixels[row + (x >> 1)];
        if (x & 1) {
            color &= 15;
        } else {
            color >>= 4;
        }
        break;
    case 1:
        color = pixels[row + x];
        break;
    }
    return color;
}

/* Write the supplied index at the reflected column computed by the caller. */
static inline void write_mirrored_index(void *data, u8 size, u16 width,
                                        u32 x, u32 y, u32 index)
{
    s32 color = (u8)index;
    u8 *pixels = data;
    u32 row = campaign_image_row_bytes(size, width) * y;

    switch (size) {
    case 0: {
        u32 value = pixels[row + (x >> 1)];
        u8 packed;
        if (x & 1) {
            packed = (value & 0xF0) | (color & 15);
        } else {
            packed = (value & 15) | (index << 4);
        }
        pixels[row + (x >> 1)] = packed;
        break;
    }
    case 1:
        pixels[row + x] = color;
        break;
    }
}

/* Keep entry 6 in image 14 and reflect its nonzero indices into image 15. */
static void func_001DD5F0(void)
{
    SizeCE *loaded = campaign_load_indexed_resource(0x39A1B0, 6);
    SizeCE *image;
    SizeCE *source;
    u32 x, y;
    u8 *palette;

    image_scene->templates[0] = loaded;
    if (loaded != 0) {
        image_scene->images[14] = loaded;
    }
    source = image_scene->templates[0];
    image = resource_alloc(campaign_image_pixel_bytes(source->unk0[3], source->w, source->h) + 0x208);
    bcopy(source, image, sizeof(SizeCE));
    for (y = 0; y < source->h; y++) {
        for (x = 0; x < source->w; x++) {
            u32 sample;

            sample = read_index(source + 1, image->unk0[3], source->w, x, y);
            if (sample != 0) {
                u32 mirrored = (image->w - x) - 1;
                write_mirrored_index(image + 1, image->unk0[3], image->w, mirrored, y,
                                     sample);
            }
        }
    }
    palette = first_palette(source);
    bcopy(palette, first_palette(image), 0x200);
    image_scene->templates[1] = image;
    if (image != 0) {
        image_scene->images[15] = image;
    }
}

/* Stamp a random 11 by 8 patch from two columns and eight rows at palette base 0x98. */
static void func_001DD880(SizeCE *destination, SizeCE *source, s32 left, s32 top)
{
    s32 source_x;
    s32 source_y;
    u8 *source_pixels;
    u8 *destination_pixels;
    s32 x;
    s32 y;

    source_x = (rand() % 2) * 11;
    source_pixels = (u8 *)(source + 1);
    destination_pixels = (u8 *)(destination + 1);
    source_y = (rand() % 8) * 8;
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 11; x++) {
            s32 color = (u8)indexed_pixel(source_pixels, source->unk0[3], source->w,
                                          x + source_x, y + source_y);
            if (color != 0) {
                set_indexed_pixel(destination_pixels, destination->unk0[3], destination->w,
                                  x + left, y + top, color + 0x98);
            }
        }
    }
}

#define FILL_GRID(image, source) { \
    u8 *from = first_palette(source); \
    bcopy(from, first_palette(image) + 0x130, 16); \
    for (y = 0; y < 10; y++) { \
        for (x = 0; x < 10; x++) { \
            func_001DD880(image, source, (x * 11) + 16, 16 + y * 8); \
        } \
    } \
}

/* Fill images 6 and 7 with separate 10 by 10 grids of patches starting at (16, 16). */
static void func_001DDAB4(void)
{
    SizeCE *source = campaign_load_indexed_resource(0x39A1B0, 16);
    SizeCE *image;
    s32 x, y;
    image = save_menu_create_image_from_template(0, 0);
    FILL_GRID(image, source);
    image_scene->grids[0] = image;
    if (image != 0) image_scene->images[6] = image;
    image = save_menu_create_image_from_template(0, 1);
    FILL_GRID(image, source);
    image_scene->grids[1] = image;
    if (image != 0) image_scene->images[7] = image;
    resource_free(source);
}

/* Store one corner index in a byte or in the nibble selected by column parity. */
static inline void write_palette_index(u8 *data, u8 size, u16 width, u32 x, u32 y, u32 index)
{
    u32 color = index;
    u8 *pixels = data;
    u32 row = campaign_image_row_bytes(size, width) * y;

    switch (size) {
    case 0: {
        u32 value = pixels[row + (x >> 1)];
        u32 nibble;
        if (x & 1) {
            value &= 0xF0;
            nibble = color & 15;
        } else {
            value &= 15;
            nibble = color << 4;
        }
        value |= nibble;
        pixels[row + (x >> 1)] = value;
        break;
    }
    case 1:
        pixels[row + x] = color;
        break;
    }
}

/* Reflect entry 10 into all four preview corners using palette base 0x88. */
void save_menu_stamp_preview_corners(Descriptor15ImageEntry *entry)
{
    s32 x;
    s32 y;
    s32 top;
    s32 bottom;
    s32 right;
    s32 left;
    SizeCE *source;
    SizeCE *image;
    u8 *input_pixels;
    u8 *pixels;
    u8 *palette;

    source = campaign_load_indexed_resource(0x39A1B0, 10);
    image = entry->image;
    input_pixels = (u8 *)(source + 1);
    pixels = (u8 *)(image + 1);
    top = entry->top;
    bottom = entry->bottom;
    left = entry->left;
    right = entry->right;
    for (y = 0; y < source->h; y++) {
        for (x = 0; x < source->w; x++) {
            s32 color = (u8)indexed_pixel(input_pixels, source->unk0[3], source->w, x, y);
            if (color != 0) {
                u8 index = color + 0x88;
                write_palette_index(pixels, image->unk0[3], image->w, x + left, y + top, index);
                write_palette_index(pixels, image->unk0[3], image->w, right - x, y + top, index);
                write_palette_index(pixels, image->unk0[3], image->w, x + left, bottom - y, index);
                write_palette_index(pixels, image->unk0[3], image->w, right - x, bottom - y, index);
            }
        }
    }
    palette = first_palette(source);
    bcopy(palette, first_palette(image) + 0x110, 16);
    palette = first_palette(source) + 16;
    bcopy(palette, second_palette(image) + 0x110, 16);
    resource_free(source);
}

/* Place image 11 + index above the summary and give it palette base 0x90. */
void save_menu_stamp_slot_header(Descriptor15ImageEntry *entry, s32 index)
{
    SizeCE *source;
    SizeCE *image;
    s32 left;
    s32 top;
    u8 *input_pixels;
    u8 *destination_pixels;
    s32 x;
    s32 y;
    u8 *palette;

    source = campaign_load_indexed_resource(0x39A1B0, index + 11);
    image = entry->image;
    input_pixels = (u8 *)(source + 1);
    destination_pixels = (u8 *)(image + 1);
    /* Use half the unused span, then shift two pixels left of that offset from x. */
    left = (entry->right - entry->left - source->w) / 2 + entry->x - 2;
    top = entry->y - 20;
    for (y = 0; y < source->h; y++) {
        for (x = 0; x < source->w; x++) {
            s32 color = (u8)indexed_pixel(input_pixels, source->unk0[3], source->w, x, y);
            if (color != 0) {
                set_indexed_pixel(destination_pixels, image->unk0[3], image->w,
                                  x + left, y + top, color + 0x90);
            }
        }
    }
    palette = first_palette(source);
    bcopy(palette, first_palette(image) + 0x120, 16);
    palette = first_palette(source) + 16;
    bcopy(palette, second_palette(image) + 0x120, 16);
    resource_free(source);
}

/* === Progress text and alternate previews === */

/* Stamp the nonzero samples of one 11 by 14 glyph into the preview. */
static void func_001DE484(SizeCE *image, s32 left, s32 top, u8 *glyph)
{
    s32 x;
    s32 y;
    u8 *destination_pixels = (u8 *)(image + 1);
    for (y = 0; y < 14; y++) {
        for (x = 0; x < 11; x++) {
            s32 color = (u8)indexed_pixel(glyph, 0, 11, x, y);
            if (color != 0) {
                set_indexed_pixel(destination_pixels, image->unk0[3], image->w,
                                  left + x, top + y, (u8)(color - 0x80));
            }
        }
    }
}

/* Advance by the glyph height plus the caller's interline spacing. */
static inline s32 next_line(s32 y, s32 spacing)
{
    s32 next_y = y + 14;
    return next_y + spacing;
}

/* Shift the clock six pixels right of the normal 116 pixel centering calculation. */
static inline s32 detail_left(u16 width, s32 x, s32 inset)
{
    u32 center = (116 - (s32)width) / 2;
    s32 origin = center + x;
    u32 margin = inset + 6;

    return origin + margin;
}

/* Clear the glyph buffer if the code is negative or has no source. Otherwise copy it. */
static inline void load_glyph(s16 code, u32 size, u8 *buffer)
{
    u8 *source;

    if (code >= 0) {
        source = func_000507e8(code);
        if (source != 0) {
            bcopy(source, buffer, size);
            return;
        }
    }
    bzero(buffer, size);
}

#define READ_TEXT_WIDTH(width, line_text) \
    do { \
        (width) = func_0004f3c8((s8 *)(line_text)); \
    } while (0)
#define LOAD_GLYPH(code, size, buffer) \
    do { \
        load_glyph((code), (size), (buffer)); \
    } while (0)

/* Measure each advance before decoding the character and stamping its glyph. */
static inline void draw_glyphs(SizeCE *image, u8 *cursor, s32 x, s32 top)
{
    u8 glyph[0x70];

    if (*cursor) {
        do {
            u32 advance;
            s16 code;

            advance = (u8)func_0004f2e4(*cursor, 0);
            code = (s16)func_00050620(&cursor);
            LOAD_GLYPH(code, sizeof(glyph), glyph);
            func_001DE484(image, x, top, glyph);
            x += advance;
        } while (*cursor);
    }
}

/* Center the single missing record label on the first line. */
static inline void draw_missing(s32 x, SizeCE *image, s32 inset, s32 y)
{
    u8 *cursor;
    s32 draw_x, draw_y;
    u16 width;

    do {
        draw_y = y;
    } while (0);
    width = func_0004f3c8((s8 *)D_801B8A3C);
    draw_x = (116 - (s32)width) / 2 + x + inset;
    cursor = (u8 *)D_801B8A3C;
    draw_glyphs(image, cursor, draw_x, draw_y);
}

/*
 * Draw the name, progress label, category and elapsed time from a preview. Center each
 * line in 116 pixels from x plus inset, starting at y with a pitch of 14 plus spacing.
 * A null source draws just the missing record label. This function leaves the saved
 * fields alone.
 */
void save_menu_draw_progress_summary(void *source, SizeCE *image, s32 x, s32 y, s32 inset, s32 spacing)
{
    char text[256];
    s32 draw_y, draw_x;
    u8 *line_text;
    u16 width;

    if (source != 0) {
        u8 kind, number;
        u16 value;
        ImageTextRecord *record;

        do {
            line_text = ((ImageTextRecord *)source)->text;
        } while (0);
        READ_TEXT_WIDTH(width, line_text);
        do {
            draw_y = y;
        } while (0);
        draw_x = (116 - (s32)width) / 2 + x + inset;
        draw_glyphs(image, line_text, draw_x, draw_y);

        record = source;
        /*
         * Category 0x35 advances the label index as a byte and suppresses the scene
         * number. Keep this adjustment consistent with selection_color and
         * scan_records.
         */
        if (record->category == 0x35) {
            kind = record->kind + 1;
            number = 0;
        } else {
            number = record->number;
            kind = record->kind;
        }
        line_text = (u8 *)D_801B8B1C[kind];
        /* A zero number also omits the Scene suffix for ordinary categories. */
        if (number) {
            sprintf(text, D_801B9B8C, (char *)line_text, number);
        } else {
            strcpy_0002c950((unsigned char *)text, (const unsigned char *)line_text);
        }
        line_text = (u8 *)text;
        READ_TEXT_WIDTH(width, line_text);
        draw_y = next_line(draw_y, spacing);
        draw_x = (116 - (s32)width) / 2 + x + inset;
        draw_glyphs(image, line_text, draw_x, draw_y);

        /* The category lookup still uses the original byte, including 0x35. */
        line_text = (u8 *)D_801B8A44[record->category];
        width = (u16)func_0004f3c8((s8 *)line_text);
        draw_y = next_line(draw_y, spacing);
        draw_x = (116 - (s32)width) / 2 + x + inset;
        draw_glyphs(image, line_text, draw_x, draw_y);

        value = record->value;
        /*
         * Cap only the printed time at 999:59:59. The next two bytes hold minutes and
         * seconds.
         */
        if (value >= 1000) {
            sprintf(text, D_801B9B98, value);
        } else {
            sprintf(text, D_801B9BA4, value, record->detail[0],
                    record->detail[1]);
        }
        line_text = (u8 *)text;
        width = (u16)func_0004f3c8((s8 *)line_text);
        draw_y = next_line(draw_y, spacing);
        draw_x = detail_left(width, x, inset);
        draw_glyphs(image, line_text, draw_x, draw_y);
    } else {
        draw_missing(x, image, inset, y);
    }
}

/*
 * Build entry index into image index + 8. Entries 0 to 2 get a summary with two pixels
 * between lines, corners and a header. Entries 3 to 5 combine base images 7 to 9 with
 * two common accents.
 */
static void func_001DEB10(s32 index)
{
    Descriptor15ImageEntry *entry = &image_scene->entries[index];
    entry->image = save_menu_create_image_from_template(index >= 3, index < 2);
    entry->x = D_801B8B30[index][0];
    entry->y = D_801B8B30[index][1];
    entry->top = entry->y - 12;
    entry->left = entry->x - 2;
    entry->right = entry->x + 113;
    entry->bottom = entry->y + 74;
    if ((u32)index < 3) {
        save_menu_draw_progress_summary(entry->source, entry->image, entry->x, entry->y, 0, 2);
        save_menu_stamp_preview_corners(entry);
        save_menu_stamp_slot_header(entry, index);
    } else {
        SizeCE *base = campaign_load_indexed_resource(0x39A1B0, index + 4);
        SizeCE *left = campaign_load_indexed_resource(0x39A1B0, 14);
        SizeCE *right = campaign_load_indexed_resource(0x39A1B0, 15);
        save_menu_blit_nontransparent_pixels(entry->image, base, entry->x, entry->y);
        save_menu_blit_nontransparent_pixels(entry->image, left, entry->x + 3, entry->y - 36);
        save_menu_blit_nontransparent_pixels(entry->image, right, entry->x + 56, entry->y - 4);
        resource_free(right);
        resource_free(left);
        resource_free(base);
    }
    if (entry->image != 0) {
        *scene_image_slot(index + 8) = entry->image;
    }
}

/* Return the scene entry at the supplied array index. */
static inline Descriptor15ImageEntry *entry_at(u32 slot)
{
    Descriptor15ImageScene *scene = image_scene;
    return &scene->entries[slot];
}

/*
 * Build overlays 16 to 18 with a different border and one pixel between lines. Entries
 * 6 to 8 borrow the three original preview pointers.
 */
static void func_001DECCC(void)
{
    u32 index;

    for (index = 0; index < 3; index++) {
        Descriptor15ImageEntry *entry = &image_scene->entries[index + 6];
        entry->image = func_001DD48C();
        entry->x = D_801B8B30[index][0];
        entry->y = D_801B8B30[index][1];
        entry->top = entry->y - 11;
        entry->bottom = entry->y + 68;
        entry->left = entry->x - 3;
        entry->right = entry->x + 114;
        entry->source = entry_at(index)->source;
        save_menu_draw_progress_summary(entry->source, entry->image, entry->x, entry->y, 0, 1);
        save_menu_stamp_preview_corners(entry);
        save_menu_stamp_slot_header(entry, index);
        if (entry->image != 0) {
            *scene_image_slot(index + 16) = entry->image;
        }
    }
}

/* Draw the three cropped overlays on frames 96 through 143, highlighting the selection. */
static void func_001DEE0C(void)
{
    SizeCE *image;

    if ((u32)(image_scene->animation.resources.frame - 96) < 48) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8C20);
        image = image_scene->images[16];
        if (image_scene->selection == 0) {
            DESCRIPTOR15_LOAD_PALETTE(second_palette(image));
        } else {
            DESCRIPTOR15_LOAD_PALETTE(first_palette(image));
        }
        campaign_draw_image_region(image, 15, 10, image->w - 20, image->h - 18, 174, 24);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        image = image_scene->images[17];
        if (image_scene->selection == 1) {
            DESCRIPTOR15_LOAD_PALETTE(second_palette(image));
        } else {
            DESCRIPTOR15_LOAD_PALETTE(first_palette(image));
        }
        campaign_draw_image_region(image, 15, 1, image->w - 20, image->h - 18, 174, 119);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        image = image_scene->images[18];
        if (image_scene->selection == 2) {
            DESCRIPTOR15_LOAD_PALETTE(second_palette(image));
        } else {
            DESCRIPTOR15_LOAD_PALETTE(first_palette(image));
        }
        campaign_draw_image_region(image, 9, 1, image->w - 25, image->h - 18, 28, 120);
    }
}

/* === Cursor movement and confirmation colors === */

/*
 * Try one move and return whether the selection changed. The first matching mask wins
 * even if its destination is missing. Values of -1 block entry. Positions 0 and 1 are
 * stacked on the right and position 2 is on the left.
 */
static s32 func_001DF2C0(void)
{
    u32 selection = image_scene->selection;
    /* Each direction accepts either bit of its mask. Vertical input links only 0 and 1. */
    if (D_800C4B28 & 0x808) {
        if (selection == 1 && image_scene->values[0] != -1) {
            image_scene->selection = 0;
        }
    } else if (D_800C4B28 & 0x404) {
        if (selection == 0 && image_scene->values[1] != -1) {
            image_scene->selection = 1;
        }
    } else if (D_800C4B28 & 0x101) {
        /*
         * Moving right from 2 retraces the last move left, with no search for an
         * alternative.
         */
        if (selection == 2 && image_scene->values[image_scene->previous] != -1) {
            image_scene->selection = image_scene->previous;
        }
    } else if (D_800C4B28 & 0x202) {
        if (selection < 2 && image_scene->values[2] != -1) {
            image_scene->previous = selection;
            image_scene->selection = 2;
        }
    }
    return selection != image_scene->selection;
}

/*
 * Update the selected overlay's eight corner colors. Steps 1 to 3 use consecutive
 * strips in the first palette. Step zero copies the current strip onto itself.
 */
static void func_001DF3AC(u32 palette, s32 index)
{
    if (palette < 4) {
        SizeCE *image = *scene_image_slot(index + 16);
        u8 *source;
        if (palette == 0) {
            source = second_palette(image) + 0x110;
        } else {
            source = first_palette(image) + (palette * 16 + 0x130);
        }
        bcopy(source, second_palette(image) + 0x110, 16);
    }
}

/* Set the perspective to 4:3 and build the current eye and target view. */
static void func_001DF494(void)
{
    Descriptor15ImageScene *scene = image_scene;
    u16 normalization;

    func_000228d0(D_801969B0, &normalization, scene->camera.fovy, 4.0f / 3.0f,
                  scene->camera.near_plane, scene->camera.far_plane, 1.0f);
    COMBAT_DRAW_PAIR(0xDB0E0000, normalization);
    func_000210c0(D_801969B0 + 1, scene->camera.eye[0], scene->camera.eye[1], scene->camera.eye[2],
                  scene->camera.at[0], scene->camera.at[1], scene->camera.at[2], 0.0f, 1.0f, 0.0f);
    guMtxIdent(D_801969B0 + 2);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380005, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
}

/* Return the preview pointer for this entry, which can be null. */
static inline ImageTextRecord *entry_source(s32 index)
{
    return entry_at(index)->source;
}

/* Map the adjusted progress kind to an image number. Only 3 and 4 override image 11. */
static inline s32 selection_color(ImageTextRecord *record)
{
    s32 color = 11;
    if (record != 0) {
        u8 kind = record->kind;
        if (record->category == 0x35) kind++;
        switch (kind) {
        case 0: case 1: case 2: color = 11; break;
        case 3: color = 12; break;
        case 4: color = 13; break;
        default: color = 11; break;
        }
    }
    return color;
}

/* === Save probes and initial selection === */

/*
 * Probe all three IDs for preview copies. Use the preferred source to choose the first
 * color image but leave the cursor unset until frame 96. A successful probe supplies an
 * image index from D_801B8C78 for navigation and highlighting.
 */
static void func_001DF5F4(void)
{
    u32 index;
    s32 active;

    for (index = 0; index < 3; index++) {
        void **destination = &image_scene->entries[index].source;
        /*
         * The builder returns a 0x1A byte copy only after record validation and a
         * nonzero presence marker. A null result disables this destination.
         */
        void *source = boot_resource_probe_dispatch_result_build(D_801B8BD0[index]);
        *destination = source;
        if (source != 0) image_scene->values[index] = D_801B8C78[index];
        else image_scene->values[index] = -1;
    }
    /*
     * Normalize the ordinary preference and try the other ordinary slot only once. Slot
     * 2 takes priority whenever its preview exists. There is no separate empty list
     * path if all three probes fail.
     */
    if (D_80187031 >= 2) D_80187031 = 0;
    if (entry_source(D_80187031) == 0) D_80187031 ^= 1;
    active = image_scene->entries[2].source ? 2 : D_80187031;
    image_scene->color = selection_color(entry_source(active));
    image_scene->previous = -1;
    image_scene->selection = -1;
}

/*
 * Allocate the scene, load the base images, and build templates, grids and animation.
 * Clear cancellation and the animation freeze before applying settings record 14.
 */
void save_menu_init_load_scene(void)
{
    s32 index;

    campaign_reset_scene_resource_arena();
    func_0004ef60();
    func_00051cc0();
    image_scene = resource_alloc(sizeof(*image_scene));
    bzero(image_scene, sizeof(*image_scene));
    for (index = 0; index < 6; index++) {
        SizeCE *image = campaign_load_indexed_resource(0x39A1B0, index);
        if (image != 0) {
            image_scene->images[index] = image;
        }
    }
    func_001DD5F0();
    func_001DDAB4();
    func_001DF5F4();
    func_001DCE74();
    D_801BA6F0 = 0;
    D_801BA6EC = 0;
    D_801BA6E1 = 0;
    D_801B8BEC = 0;
    /*
     * The initial color was chosen before loading settings. Frame 96 checks D_80187031
     * again for the actual cursor position.
     */
    boot_resource_probe_dispatch_apply(14);
    func_00003564(0, 2, 1, 0x200, 1, 0x80, 0x3700);
}

/*
 * For build steps 3, 4 and 5 test whether any preview needs an image for kind below 3,
 * equal to 3 or equal to 4 respectively. Higher kinds match none of these steps even
 * though selection_color defaults to image 11.
 */
static inline s32 scan_records(s32 previous)
{
    s32 found = 0;
    s32 slot = 0;

    do {
        ImageTextRecord *record;
        record = entry_at(slot)->source;
        if (record != 0) {
            u8 kind = record->kind;
            if (record->category == 0x35) kind++;
            switch (previous - 3) {
            case 0:
                if (kind < 3) found = 1;
                break;
            case 1:
                if (kind == 3) found = 1;
                break;
            case 2:
                if (kind == 4) found = 1;
                break;
            }
        }
        if (found) break;
        ++slot;
    } while (slot < 3);
    return found;
}

/* === Load scene phases and result routing === */

/*
 * Advance the scene and return one only when phase 16 observes a zero counter. Both
 * cancellation and confirmation use this exit. The caller can then apply the result.
 * While the animation is frozen, panel input and the phase counter still run.
 */
s32 save_menu_update_load_scene(void)
{
    Descriptor15ImageScene *scene = image_scene;
    s32 complete = 0;
    Curve **curves;
    Descriptor15CameraView *camera;
    float time;
    s32 i;

    if (D_801B8BEC != 1) {
        func_001CFE68(scene->animation.resources.frame, (CurveInput *)scene->animation.resources.set,
                     scene->animation.resources.transforms);
        campaign_compose_linked_transforms(scene, scene->animation.resources.set,
                      (MtxCE *)scene->animation.resources.transforms);
    }
    camera = &image_scene->camera;
    /*
     * Sample the three eye curves and three target curves at the motion frame divided
     * by 30. Phase tests below see the incremented frame when motion is enabled.
     */
    time = (float)scene->animation.resources.frame / 30.0f;
    curves = (Curve **)camera->data->groups[0];
    if (D_801B8BEC != 1) {
        for (i = 0; i < 3; i++) camera->eye[i] = func_001CFA60(curves[i], time);
        for (i = 0; i < 3; i++) camera->at[i] = func_001CFA60(curves[i + 3], time);
        if (D_801B8BEC != 1) scene->animation.resources.frame++;
    }
    switch (D_801BA6EC) {
    case 0:
        func_0003FC40(&g_bgm_sound_channel, 4, 10);
        D_801BA6EC = 1;
        break;
    case 1: {
        s32 previous = D_801BA6F0;
        s32 next = previous + 1;
        D_801BA6F0 = next;
        /*
         * Build one preview per update, then test one optional image per update. The
         * seventh call leaves this phase.
         */
        if (next < 4) {
            func_001DEB10(previous);
        } else if (next < 7) {
            s32 found = scan_records(previous);
            if (found) func_001DEB10(D_801BA6F0 - 1);
        } else {
            D_801BA6F0 = 0;
            D_801BA6EC = 2;
        }
        break;
    }
    case 2:
        /* The draw pass uses fade values through 20. The next increment ends the fade. */
        if (++D_801BA6F0 == 21) {
            D_801BA6F0 = 0;
            D_801BA6EC = 3;
        }
        break;
    case 3:
        /*
         * Build overlays one frame before the cursor appears. These are equality tests,
         * so changing the initial frame or setup delay can skip them.
         */
        if (scene->animation.resources.frame == 95) func_001DECCC();
        else if (scene->animation.resources.frame == 96) {
            s32 active;
            /*
             * Repeat the ordinary preference check after record 14. Remember the
             * ordinary slot even if slot 2 wins. This path leaves the earlier color
             * choice alone.
             */
            if (D_80187031 >= 2) D_80187031 = 0;
            if (!entry_source(D_80187031)) D_80187031 ^= 1;
            active = image_scene->entries[2].source ? 2 : D_80187031;
            image_scene->selection = active;
            image_scene->previous = active == 2 ? D_80187031 : active;
            D_801BA6EC = 4;
        }
        break;
    case 4:
        /*
         * The first call here has already advanced motion. Freeze subsequent calls and
         * accept input immediately.
         */
        D_801B8BEC = 1;
        /* Fall through. */
    case 5:
        if (func_001DF2C0()) {
            func_0003fb94(&D_800EB1F0, 2);
            image_scene->color = selection_color(entry_source(image_scene->selection));
        }
        /*
         * A new press of either bit confirms the destination after movement. Ordinary
         * slots proceed without another presence test. ID 15 requires its source and an
         * extra prompt.
         */
        if (D_800E8100 & 0x9000) {
            D_801BA6F0 = 0;
            if (D_801B8BD0[image_scene->selection] != 15) {
                D_801BA6EC = 10;
                func_0003fb94(&D_800EB290, 0);
            } else if (image_scene->entries[2].source != 0) {
                D_801BA6EC = 6;
                func_0003fb94(&D_800EB290, 9);
            }
        }
        break;
    case 6:
        /* The panel constructor combines kind 15 with 0x100 to make ID 0x10F. */
        func_00054d64(0x46079, 15, 56, 110, 270, 150);
        D_801BA6EC = 7;
        break;
    case 7:
        /*
         * Result 0 proceeds and 1 returns to selection. Wait for the panel to disappear
         * on either path. Other values stay here.
         */
        if (g_panel_list->fieldD4 == 0) D_801BA6EC = 8;
        else if (g_panel_list->fieldD4 == 1) D_801BA6EC = 9;
        break;
    case 8:
        if (!panel_find_by_id(0x10F)) D_801BA6EC = 10;
        break;
    case 9:
        if (!panel_find_by_id(0x10F)) D_801BA6EC = 4;
        break;
    case 10:
        /* Phases 10 and 11 pass palette steps 1, 2, 3, 2, 1, 0 in order. */
        if (++D_801BA6F0 != 0) {
            func_001DF3AC(D_801BA6F0, image_scene->selection);
            if (D_801BA6F0 == 3) {
                D_801BA6F0 = 3;
                D_801BA6EC = 11;
            }
        }
        break;
    case 11:
        if (--D_801BA6F0 != -1) {
            func_001DF3AC(D_801BA6F0, image_scene->selection);
            if (D_801BA6F0 == 0) {
                D_801BA6EC = 12;
                D_801B8BEC = 0;
                /*
                 * Resume at the first frame outside the strip suppression window.
                 * Overlays still draw through frame 143.
                 */
                scene->animation.resources.frame = 142;
            }
        }
        break;
    case 12: D_801BA6EC = 13; break;
    case 13:
        /* Begin the exit fade once the frame reaches or passes the set limit minus 50. */
        if (scene->animation.resources.frame >= *(s32 *)image_scene->animation.resources.set - 50) {
            D_801BA6F0 = 0;
            D_801BA6EC = 14;
        }
        break;
    case 14:
        /*
         * Once the old count reaches six, request a BGM stop over the rest of the 20
         * step fade. Both phases share the increment below.
         */
        if (D_801BA6F0 >= 6) {
            func_0003fd74(&g_bgm_sound_channel, 20 - D_801BA6F0);
            D_801BA6EC = 15;
        }
        /* Fall through. */
    case 15:
        if (++D_801BA6F0 == 21) D_801BA6EC = 16;
        break;
    case 16:
        /*
         * Count down from 21 under full cover. Completion occurs on the call after
         * reaching zero.
         */
        if (D_801BA6F0 == 0) {
            D_801BA6EC = 17;
            complete = 1;
        } else D_801BA6F0--;
        break;
    case 17: return 0;
    }
    func_001DC4D8();
    /*
     * Cancel only if the resulting phase is 2 through 5. A confirmation that already
     * entered 6 or 10 wins. In phase 2 reverse the fade counter before freezing motion.
     */
    if ((D_800E8100 & 0x4000) && (u32)(D_801BA6EC - 2) < 4) {
        if (D_801BA6EC < 3) D_801BA6F0 = 20 - D_801BA6F0;
        else if (D_801BA6EC >= 4) func_0003fb94(&D_800EB290, 1);
        D_801BA6EC = 14;
        D_801BA6E1 = 1;
        D_801B8BEC = 1;
    }
    return complete;
}

/*
 * Apply the chosen storage ID unless cancelled, then issue the boot state request. The
 * high bit requests replacement. Plain requests push a child after setting the current
 * slot's state at byte offset 4.
 */
void save_menu_apply_load_result(void)
{
    if (D_801BA6E1 == 0) {
        s32 selection;
        boot_resource_probe_dispatch_apply(D_801B8BD0[image_scene->selection]);
        selection = D_801B8BD0[image_scene->selection];
        /*
         * Remember ordinary IDs. ID 15 is already applied here. Finalize it only with a
         * preview present and ROM bit 0x80 clear.
         */
        if (selection != 15) {
            D_80187031 = selection;
        } else if (story_event_read_masked_rom_word(0x80) == 0 && image_scene->entries[2].source != 0) {
            boot_resource_probe_finalize(D_801B8BD0[2]);
        }
    }
    if (D_801BA6E1 != 0) {
        /*
         * Cancellation replaces the current state with 4 without applying the selected
         * save.
         */
        g_state_slot_status = 0x8004;
    } else if (image_scene->selection == 2) {
        /* Position 2 always takes child 3, even when the restored category equals 0x35. */
        g_state_slot_status = 3;
        D_800C4BBC[2] = 5;
    } else if (D_801936AA == 0x35) {
        /*
         * For an ordinary save use the live category after application. Run story
         * request 1 for 0x35, then request child 2 explicitly.
         */
        D_800C4BBC[2] = 5;
        story_event_reload_programs();
        func_0004813C(1);
        story_event_free_programs();
        g_state_slot_status = 2;
    } else {
        /* Other ordinary saves replace the current state with 5. */
        g_state_slot_status = 0x8005;
    }
}

/* === Drawing and cleanup === */

/* Cover the scene using the low byte of alpha. */
static inline void draw_fade(s32 alpha)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8C50);
    COMBAT_DRAW_PAIR(0xFA000000, (u8)alpha);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE44FC3BC, 0);
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Draw the animated strips and preview overlays into the supplied frame before the
 * fade. Setup and the final countdown use full cover. Entry and exit use opposite 20
 * step ramps with integer division.
 */
void save_menu_draw_load_scene(Descriptor15Frame *frame)
{
    D_801969B0 = frame->matrices + gCardMatrixCount;
    D_80197178 = frame->vertices + D_800E79E0;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDC080008, (u32)D_801B8CF0);
    func_001DF494();
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8C80);
    func_001DD0C8();
    func_001DEE0C();
    switch (D_801BA6EC) {
    case 0:
    case 1:
    case 16:
    case 17:
        draw_fade(255);
        break;
    case 2:
        draw_fade(255 - (s16)(D_801BA6F0 * 255 / 20));
        break;
    case 14:
    case 15:
        draw_fade(255 - (s16)(255 - D_801BA6F0 * 255 / 20));
        break;
    }
    COMBAT_DRAW_PAIR(0xD7000000, 0);
    gCardMatrixCount += D_801969B0 - (frame->matrices + gCardMatrixCount);
    D_800E79E0 += D_80197178 - (frame->vertices + D_800E79E0);
}

/* Free each loaded resource, then the slot array, transform storage and set. */
static inline void release_resources(Descriptor15Resources *resources)
{
    Descriptor15Slot **slots = resources->slots;
    u32 index;

    for (index = 0; index < resources->set->n; index++) {
        if (slots[index] != 0) {
            resource_free(slots[index]->resource);
            slots[index]->resource = 0;
        }
    }
    resource_free(D_801B8BE4);
    D_801B8BE4 = 0;
    resource_free(resources->allocation);
    resources->allocation = 0;
    resource_free(resources->set);
    resources->set = 0;
}

/*
 * Prepare settings record 14 even after cancellation. Release the animation, camera and
 * images, then free just the three original preview copies shared with the overlays.
 */
void save_menu_cleanup_load_scene(void)
{
    Descriptor15ImageScene *scene;
    s32 image_index;
    u32 entry_index;

    boot_resource_probe_dispatch_prepare(14);
    release_resources(&image_scene->animation.resources);
    scene = image_scene;
    resource_free(scene->camera.data);
    scene->camera.data = 0;
    for (image_index = 0; image_index < 19; image_index++) {
        if (image_scene->images[image_index] != 0) {
            resource_free(image_scene->images[image_index]);
            image_scene->images[image_index] = 0;
        }
    }
    for (entry_index = 0; entry_index < 3; entry_index++) {
        void **source = &image_scene->entries[entry_index].source;
        if (*source != 0) {
            resource_free(*source);
            *source = 0;
        }
    }
    resource_free(image_scene);
    image_scene = 0;
    func_00051e10();
    func_0004f1bc();
    func_001CF9C0();
}
