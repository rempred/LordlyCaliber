/*
 * Campaign intro. Two still images precede an animated sequence. D_801BA6EC selects the
 * phase and D_801BA6F0 counts updates within timed phases. The image state at
 * D_801B848C has its own texture blend counter. D_801B8490 holds the animation set,
 * transforms and frame used for motion and music.
 *
 * For timing changes, edit the holds and skip test in campaign_intro_update. Keep the
 * draw flags and fade phases in campaign_intro_draw in sync. The animation cue uses the
 * incremented motion frame, independent of both the still image holds and texture
 * blend.
 */

#include "common/bcopy.h"
#include "common/reflect_light.h"
#include "common/types.h"
#include "game/boot_archive_record.h"
#include "game/boot_display_frame_buffers.h"
#include "game/boot_euler_matrix.h"
#include "game/boot_mode_message_fields.h"
#include "game/combat_draw_commands.h"
#include "game/descriptor_15_animation.h"
#include "game/ovl03_curve.h"
#include "game/descriptor_15_frame.h"
#include "game/descriptor_15_image_scene.h"
#include "game/descriptor_15_image_state.h"
#include "game/descriptor_15_load_palette.h"
#include "game/dispatch_view.h"
#include "game/sound_channel_services.h"

/* Fixed low-RAM scratch space below the game's 0x80070C00 load base. */
#define CAMPAIGN_INTRO_LOW_RAM_ARENA_BASE 0x80025C00U
#define CAMPAIGN_INTRO_LOW_RAM_SLOT_BASE (CAMPAIGN_INTRO_LOW_RAM_ARENA_BASE + 0x1000U)

CombatDrawCommand D_801B8430[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFDF6FB },
    { 0xE200001C, 0x005041C8 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801B8458[] = {
    { 0x028001E0, 0x01FF0004 },
    { 0x028001E0, 0x01FF0004 },
};
static u8 s_pad_801B8468[8] = { 0 };
static u8 s_ambient_801B8470[] = { 0x80, 0x80, 0x80, 0x00, 0x80, 0x80, 0x80, 0x00 };
static u8 s_light_801B8478[] = {
    0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0xFF, 0xFF, 0x00,
    0x00, 0x00, 0x7F, 0x00, 0x00, 0x00, 0x00, 0x00,
};

/* The cleared arena ends at the resident load base. Twelve 4 KiB planes precede the image state. */
extern void boot_entry_clear_bss_and_jump(void);
enum { INTRO_ARENA_BYTES = 0x70800, INTRO_PLANE_BYTES = 12 * 0x1000 };
u8 *D_801B8488 = (u8 *)boot_entry_clear_bss_and_jump - INTRO_ARENA_BYTES;
Descriptor15ImageState *D_801B848C =
    (Descriptor15ImageState *)((u8 *)boot_entry_clear_bss_and_jump - INTRO_ARENA_BYTES + INTRO_PLANE_BYTES);
Descriptor15Animation *D_801B8490 = 0;
static u8 s_pad_801B8494[4] = { 0 };
static CombatDrawCommand D_801B8498[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xFA000000, 0xFAFAFAFF },
    { 0xFCFFFFFF, 0xFFFDF6FB },
    { 0xE200001C, 0x0F0A4000 },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_801B84E0[] = {
    { 0xE7000000, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFDF6FB },
    { 0xE200001C, 0x00504240 },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_801B8500[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFCF87C },
    { 0xE200001C, 0x0F0A4000 },
    { 0xE3001201, 0x00000000 },
    { 0xDF000000, 0x00000000 },
    { 0xD7000002, 0x80008000 },
};
static CombatDrawCommand D_801B8538[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFCF87C },
    { 0xE200001C, 0x0F0A4000 },
    { 0xE3001201, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_801B8568[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFCF87C },
    { 0xE200001C, 0x0F0A4000 },
    { 0xE3001201, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_801B8598[] = {
    { 0xE7000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200405 },
    { 0xD9FFFFFF, 0x00020000 },
    { 0xDB020000, 0x00000018 },
    { 0xDC08060A, (u32)s_light_801B8478 },
    { 0xDC08090A, (u32)s_ambient_801B8470 },
    { 0xFC121824, 0xFF33FFFF },
    { 0xE200001C, 0x00552078 },
    { 0xE3001801, 0x00000040 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE3000F00, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xD7000002, 0xFFFFFFFF },
    { 0xDF000000, 0x00000000 },
};

extern ResourceArchiveTemplate D_801B9B30;

u8 D_801BA6E0;
ReflectLight *D_801BA6F4;
u8 D_801BA70C;

extern s32 D_801BA6F0;
extern s32 D_801BA6EC;
extern u8 D_801BA6E1;
extern u16 D_800E8100;
extern SoundChannel g_bgm_sound_channel;
extern u16 D_800C4C48;
extern const CombatDrawCommand D_80186610[];

u32 resource_read_header_size(u32 key);
void *resource_dma_read(void *destination, u32 key);
void *resource_load_decompressed(u32 key);
void func_00022428(void *matrix, ReflectLight light[2], float x, float y, float z,
                   float at_x, float at_y, float at_z, float up_x, float up_y, float up_z);
void func_000225d0(void *matrix, float left, float right, float bottom, float top,
                   float near_plane, float far_plane, float scale);
void guTranslate(void *matrix, float x, float y, float z);
void guMtxF2L(float matrix[4][4], void *fixed);
void *campaign_load_indexed_resource_with_size(s32 archive, s32 index, s32 *size);
void campaign_relocate_animation_set(void *set);
void campaign_reset_scene_resource_arena(void);
void campaign_init_double_framebuffers_with_aux_buffer(void);
void *campaign_load_resource(s32 archive);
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

void func_001CFE68(s32 frame, CurveInput *set, Descriptor15Transform *transforms);
void campaign_compose_linked_transforms(void *animation, SkelCE *set, MtxCE *matrix);
void func_001CF9C0(void);
void func_0003fd74(SoundChannel *ch, s32 duration);
s32 story_event_read_masked_rom_word(s32 flags);
void campaign_restore_triple_framebuffers(void);
void guScaleF(float matrix[4][4], float x, float y, float z);
void guMtxCatF(float a[4][4], float b[4][4], float out[4][4]);
void campaign_prepare_aux_buffer_and_clear(void);
void func_001CFA18(void);

/* === Still images and camera setup === */

/*
 * Only the archive signature at bytes 2 through 4 enters the decode and copy path. The
 * project bcopy takes its source first.
 */
#define LOAD_ARCHIVE_IMAGE(index, destination, input_copy, output_copy) { \
    u32 *directory = resource_alloc(resource_read_header_size(0x32BB3E)); \
    u32 key, size; \
    u8 *source; \
    resource_dma_read(directory, 0x32BB3E); \
    key = directory[index]; \
    resource_free(directory); \
    size = resource_read_header_size(key); \
    source = resource_alloc(size); \
    resource_dma_read(source, key); \
    if (source[2] == '-' && source[3] == 'l' && source[4] == 'h') { \
        input_copy = D_801B9B30; \
        output_copy = D_801B9B30; \
        input_copy.input.buffer = source; \
        input_copy.input.size = size; \
        boot_resource_archive_load_many(&input_copy.input, &output_copy.request, 1); \
        bcopy(output_copy.request.buffer, (destination), output_copy.request.size); \
        resource_free(output_copy.request.buffer); \
        resource_free(input_copy.input.buffer); \
    } \
}

/*
 * Load two images into the state prefix and keep the two opening stills in separate
 * allocations. The still at index 1 appears first.
 */
static void func_001D8850(void)
{
    ResourceArchiveTemplate first_input, first_output;
    ResourceArchiveTemplate second_input, second_output;
    u8 *base = D_801B848C->prefix;

    LOAD_ARCHIVE_IMAGE(5, base, first_input, first_output);
    LOAD_ARCHIVE_IMAGE(6, base + 0x1000, second_input, second_output);
    D_801B848C->images[0] = resource_load_decompressed(0x1A90644);
    D_801B848C->images[1] = resource_load_decompressed(0x1A933C4);
}

/* Draw the two prefix images with palettes following their pixel data. */
static void func_001D8ACC(void)
{
    Descriptor15ImageState *state = D_801B848C;
    SizeCE *image = (SizeCE *)state->prefix;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8500);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    DESCRIPTOR15_LOAD_PALETTE((u8 *)image + (campaign_image_pixel_bytes(1, image->w, image->h) + 8));
    campaign_draw_image(image, 160 - (image->w >> 1), 160);
    image = (SizeCE *)(state->prefix + 0x1000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)image + (campaign_image_pixel_bytes(0, image->w, image->h) + 8)));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    campaign_draw_image(image, 205, 147);
    COMBAT_DRAW_PAIR(0xD7000000, 0);
}

/* Draw the second still from images[0] at the screen origin. */
static void func_001D8D30(void)
{
    SizeCE *image = D_801B848C->images[0];

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8538);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    DESCRIPTOR15_LOAD_PALETTE((u8 *)image + (campaign_image_pixel_bytes(image->unk0[3], image->w, image->h) + 8));
    campaign_draw_image(image, 0, 0);
    COMBAT_DRAW_PAIR(0xD7000000, 0);
}

/* Draw the first still from images[1] at the screen origin. */
void campaign_intro_draw_first_image(void)
{
    SizeCE *image = D_801B848C->images[1];

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8568);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    DESCRIPTOR15_LOAD_PALETTE((u8 *)image + (campaign_image_pixel_bytes(image->unk0[3], image->w, image->h) + 8));
    campaign_draw_image(image, 0, 0);
    COMBAT_DRAW_PAIR(0xD7000000, 0);
}

/* Set up the orthographic view with two reflection light records. */
static void func_001D9000(void)
{
    Descriptor15ImageState *scene = D_801B848C;

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000225d0(D_801969B0, -160.0f, 160.0f, -120.0f, 120.0f, 1.0f, 2000.0f, 1.0f);
    func_00022428(D_801969B0 + 1, D_801BA6F4,
                 scene->eye[0], scene->eye[1], scene->eye[2], 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
    COMBAT_DRAW_PAIR(0xDC08000A, (u32)D_801BA6F4);
    COMBAT_DRAW_PAIR(0xDC08030A, (u32)(D_801BA6F4 + 1));
    D_801BA6F4 += 2;
    guTranslate(D_801969B0 + 2, 0.0f, 20.0f, 0.0f);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380005, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
}

/* Use the same projection and translation without emitting the light pair. */
static void func_001D91CC(void)
{
    Descriptor15ImageState *scene = D_801B848C;

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000225d0(D_801969B0, -160.0f, 160.0f, -120.0f, 120.0f, 1.0f, 2000.0f, 1.0f);
    func_000210c0(D_801969B0 + 1,
                 scene->eye[0], scene->eye[1], scene->eye[2], 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
    guTranslate(D_801969B0 + 2, 0.0f, 20.0f, 0.0f);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380005, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
}

/* === Texture blending and animation slots === */

/*
 * Blend three 32 by 32 outputs at D_801B8488. For plane p the first eight steps go from
 * p + 6 toward p + 3, then eight from p + 3 toward p + 9. Each interval uses steps 0
 * through 7. At frame 16 and above only the counter advances.
 */
static void func_001D9338(void)
{
    u8 *from = 0;
    u8 *to = 0;
    s32 *frame = &D_801B848C->frame;
    s32 plane;

    for (plane = 0; plane < 3; plane++) {
        u8 *out;
        s32 step;
        u8 *pixels;
        s32 index;

        pixels = D_801B8488;
        out = pixels + plane * 0x1000;
        if (*frame < 8) {
            from = pixels + (plane + 6) * 0x1000;
            to = pixels + (plane + 3) * 0x1000;
            step = *frame;
        } else if (*frame < 16) {
            /* The second interval also switches the view and stops texture scrolling. */
            D_801B848C->field110C = 1;
            from = pixels + (plane + 3) * 0x1000;
            to = pixels + (plane + 9) * 0x1000;
            step = *frame - 8;
        } else {
            step = -1;
        }
        if (step >= 0) {
            /*
             * Each plane holds 1024 four byte pixels. Signed division truncates the
             * channel delta toward zero. Leave byte four unchanged.
             */
            for (index = 0; index < 0x400; index++) {
                *out = (*to - *from) * step / 8 + *from;
                out++;
                from++;
                to++;
                *out = (*to - *from) * step / 8 + *from;
                out++;
                from++;
                to++;
                *out = (*to - *from) * step / 8 + *from;
                out += 2;
                from += 2;
                to += 2;
            }
        }
    }
    (*frame)++;
}

/* Expand one directory entry into a new 32 bit image and release its source. */
static inline SizeCE *expand_image(s32 index)
{
    SizeCE *source = campaign_load_indexed_resource(0x32BB3E, index);
    SizeCE *expanded = resource_alloc(campaign_image_pixel_bytes(3, 32, 32) + sizeof(*expanded));
    u16 *src = (u16 *)(source + 1);
    u32 *dst = (u32 *)(expanded + 1);
    s32 pixel;

    expanded->unk0[0] = '6';
    expanded->unk0[1] = '4';
    expanded->unk0[3] = 3;
    expanded->unk0[2] = 0;
    expanded->w = 32;
    expanded->h = 32;
    for (pixel = 0; pixel < 1024; pixel++) {
        u32 color = *src;
        /*
         * Put each five bit component in the high bits of its byte. Bit zero sets full
         * alpha.
         */
        u32 rgba = ((color & 0xF800) << 16) | ((color & 0x7C0) << 13) | ((color & 0x3E) << 10);
        if (color & 1) {
            rgba |= 255;
        }
        *dst++ = rgba;
        src++;
    }
    resource_free(source);
    return expanded;
}

/*
 * Seed the texture planes. Entry 4 supplies planes 6 to 8, entries 1 to 3 supply 9 to
 * 11, and entry 0 supplies 3 to 5. Each copy skips the image header.
 */
static void func_001D94A8(void)
{
    u32 bytes = campaign_image_pixel_bytes(3, 32, 32);
    SizeCE *image;
    s32 plane;

    image = expand_image(4);
    bcopy(image + 1, D_801B8488 + 0x6000, bytes);
    bcopy(image + 1, D_801B8488 + 0x7000, bytes);
    bcopy(image + 1, D_801B8488 + 0x8000, bytes);
    resource_free(image);
    image = expand_image(1);
    bcopy(image + 1, D_801B8488 + 0x9000, bytes);
    resource_free(image);
    image = expand_image(2);
    bcopy(image + 1, D_801B8488 + 0xA000, bytes);
    resource_free(image);
    image = expand_image(3);
    bcopy(image + 1, D_801B8488 + 0xB000, bytes);
    resource_free(image);
    image = expand_image(0);
    bcopy(image + 1, D_801B8488 + 0x3000, bytes);
    bcopy(image + 1, D_801B8488 + 0x4000, bytes);
    bcopy(image + 1, D_801B8488 + 0x5000, bytes);
    resource_free(image);
    /* Start outputs 0 to 2 as copies of 6 to 8, including their alpha bytes. */
    for (plane = 0; plane < 3; plane++) {
        bcopy(D_801B8488 + (plane + 6) * 0x1000, D_801B8488 + plane * 0x1000, bytes);
    }
}

/* Draw a slot at nonzero scale using its indexed texture plane. Return zero. */
s32 campaign_intro_draw_animation_slot(Descriptor15Slot *slot)
{
    if (slot->transform->scale != 0.0f) {
        guMtxF2L(slot->transform->matrix, D_801969B0);
        COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0);
        COMBAT_DRAW_PAIR(0xE3001001, 0);
        if (D_801B848C->field110C == 0) {
            COMBAT_DRAW_PAIR(0xFD180000, (u32)(D_801B8488 + slot->index * 0x1000));
            COMBAT_DRAW_PAIR(0xF5180000, 0x07014050);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x073FF080);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5181000, 0x00014050);
            COMBAT_DRAW_PAIR(0xF2000000, 0x0007C07C);
            COMBAT_DRAW_PAIR(0xF2000000 | COMBAT_DRAW_FIELD(slot->left * 4, 12, 12)
                             | COMBAT_DRAW_FIELD(slot->top * 4, 0, 12),
                             COMBAT_DRAW_FIELD(slot->right * 4, 12, 12)
                             | COMBAT_DRAW_FIELD(slot->bottom * 4, 0, 12));
            /*
             * Advance both origins modulo 32 per draw, keeping inclusive bounds 32
             * texels wide.
             */
            slot->top = (slot->top + 1) & 31;
            slot->bottom = slot->top + 31;
            slot->left = (slot->left + 1) & 31;
            slot->right = slot->left + 31;
        } else {
            COMBAT_DRAW_PAIR(0xFD180000, (u32)(D_801B8488 + slot->index * 0x1000));
            COMBAT_DRAW_PAIR(0xF5180000, 0x07094250);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x073FF080);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5181000, 0x00094250);
            COMBAT_DRAW_PAIR(0xF2000000, 0x0007C07C);
        }
        if (slot->resource != 0) {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xDB060038, (u32)slot->resource - 0x80000000u);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xDE000000, 0x0E000000);
        }
        COMBAT_DRAW_PAIR(0xD8380002, 0x40);
        D_801969B0++;
    }
    return 0;
}

/*
 * Bind each allocated slot to its transform and draw callback. A nonzero h6 selects an
 * entry in directory 0x32CA42. Only loaded entries consume resource space.
 */
void campaign_intro_init_animation_slots(SkelCE *set, Descriptor15Transform *transforms,
                   Descriptor15Slot **slots)
{
    u32 index;
    u32 resource_count = 0;
    s32 size;

    for (index = 0; index < set->n; index++) {
        RecCE *record;
        if (slots[index] != 0) {
            bzero(slots[index], sizeof(*slots[index]));
            slots[index]->draw = campaign_intro_draw_animation_slot;
            record = &set->recs[index];
            if (record->h6 != 0) {
                void *source;
                slots[index]->transform = &transforms[index];
                source = campaign_load_indexed_resource_with_size(0x32CA42, record->h6, &size);
                /*
                 * Successive destinations are 0x960 bytes apart. The copy uses the
                 * decoded size without limiting it to that stride.
                 */
                slots[index]->resource = (void *)(CAMPAIGN_INTRO_LOW_RAM_SLOT_BASE + resource_count * 0x960);
                bcopy(source, slots[index]->resource, size);
                resource_free(source);
                /*
                 * The halfword at offset 2 selects the texture plane independently of
                 * h6.
                 */
                slots[index]->index = *(u16 *)(record->unk0 + 2);
                slots[index]->field0C = *(u16 *)(record->unk0 + 4);
                slots[index]->left = 0;
                slots[index]->right = slots[index]->left + 31;
                slots[index]->top = 0;
                slots[index]->bottom = slots[index]->top + 31;
                resource_count++;
            }
        }
    }
}

/* === Scene lifetime and timing === */

/*
 * Set up double buffers with an auxiliary buffer, load the image and animation
 * resources, and start with all three draw passes disabled. The eye starts at (0, 0,
 * 500) and the root gets a uniform factor of two during sampling.
 */
void campaign_intro_init(void)
{
    Descriptor15Animation *animation;
    Descriptor15Resources *resources;
    u32 bytes;

    campaign_reset_scene_resource_arena();
    campaign_init_double_framebuffers_with_aux_buffer();
    bzero(D_801B8488, INTRO_ARENA_BYTES);
    D_801B848C->eye[0] = 0.0f;
    D_801B848C->eye[1] = 0.0f;
    D_801B848C->eye[2] = 500.0f;
    func_001D8850();
    func_001D94A8();
    D_801B8490 = resource_alloc(sizeof(Descriptor15Animation));
    bzero(D_801B8490, sizeof(Descriptor15Animation));
    animation = D_801B8490;
    resources = &animation->resources;
    resources->set = campaign_load_resource(0x32B48A);
    campaign_relocate_animation_set(resources->set);
    /*
     * Round the combined transform and slot pointer area up to 64 bytes. Its fixed base
     * is 0x1000 bytes below the first slot resource.
     */
    bytes = resources->set->n * sizeof(Descriptor15Transform) + resources->set->n * sizeof(Descriptor15Slot *);
    if (bytes & 63) {
        bytes = (bytes & ~63u) + 64;
    }
    resources->allocation = (u8 *)CAMPAIGN_INTRO_LOW_RAM_ARENA_BASE;
    bzero(resources->allocation, bytes);
    resources->transforms = (Descriptor15Transform *)resources->allocation;
    resources->slots = (Descriptor15Slot **)(resources->allocation + resources->set->n * sizeof(Descriptor15Transform));
    campaign_alloc_animation_slots(resources->set, (void **)resources->slots);
    campaign_intro_init_animation_slots(resources->set, resources->transforms, resources->slots);
    guMtxIdentF(animation->root.matrix);
    /*
     * Reset only the motion frame here. The blend counter and texture switch belong to
     * D_801B848C and have no explicit field assignments in this initializer.
     */
    resources->frame = 0;
    animation->root.scale = 1.0f;
    D_801BA6F0 = 0;
    D_801BA6EC = 0;
    D_801BA6E1 = 0;
    D_801BA70C = 0;
    D_801BA6E0 = 0;
    D_801B848C->field1114 = 0;
    D_801B848C->field1116 = 0;
    D_801B848C->field1118 = 2.0f;
    func_00003564(0, 2, 1, 0x10, 1, 1, 0x1000);
}

/*
 * Release individual slots, the set, the animation and the two stills. The transform
 * and slot pointer arrays occupy fixed storage.
 */
void campaign_intro_cleanup(void)
{
    Descriptor15Resources *list;
    Descriptor15Slot **slot;
    u32 index;

    bzero(D_801B8488, INTRO_ARENA_BYTES);
    list = &D_801B8490->resources;
    slot = list->slots;
    for (index = 0; index < list->set->n; index++) {
        if (slot[index] != 0) {
            resource_free(slot[index]);
            slot[index] = 0;
        }
    }
    resource_free(list->set);
    resource_free(D_801B8490);
    D_801B8490 = 0;
    resource_free(D_801B848C->images[0]);
    D_801B848C->images[0] = 0;
    resource_free(D_801B848C->images[1]);
    D_801B848C->images[1] = 0;
    func_001CF9C0();
}

/* Subtract one fade step from the still or exit opacity and clamp at zero. */
static inline void reduce_opacity(void)
{
    Descriptor15ImageState *scene = D_801B848C;
    scene->field1114 -= 32;
    if (scene->field1114 < 0) scene->field1114 = 0;
}

/* Sample the motion frame and compose linked transforms under the scaled root. */
static inline void draw_animation(Descriptor15Animation *animation)
{
    float matrix[4][4];
    func_001CFE68(animation->resources.frame, (CurveInput *)animation->resources.set, animation->resources.transforms);
    guScaleF(matrix, D_801B848C->field1118, D_801B848C->field1118, D_801B848C->field1118);
    guMtxCatF(matrix, animation->root.matrix, matrix);
    campaign_compose_linked_transforms(matrix, animation->resources.set, (MtxCE *)animation->resources.transforms);
}

/*
 * Advance one intro update. Phases 0 through 4 show images[1], 5 through 9 show
 * images[0], and 10 enables the animation. Both normal completion and a permitted skip
 * enter phase 14. Return one on the fourth call in phase 16 and zero otherwise.
 */
s32 campaign_intro_update(void)
{
    Descriptor15ImageState *scene;
    Descriptor15Animation *current;
    s32 last;
    switch (D_801BA6EC) {
    case 0:
        D_801BA6E0 = 1;
        D_801BA6F0 = 0;
        D_801BA6EC++;
        break;
    case 2:
        /* Hold for 91 updates. Phase 3 takes one more update before the fade. */
        if (++D_801BA6F0 == 91) {
            D_801BA6F0 = 0;
            D_801BA6EC++;
        }
        break;
    case 3:
        D_801BA6EC++;
        break;
    case 4:
        /* Reaching zero and disabling the pass take separate calls. */
        if (D_801B848C->field1114 == 0) {
            D_801BA6E0 = 0;
            D_801BA6F0 = 0;
            D_801B848C->field1114 = 0;
            D_801BA6EC++;
        }
        reduce_opacity();
        break;
    case 5:
        D_801BA70C = 1;
        D_801BA6F0 = 0;
        D_801BA6EC++;
        break;
    case 1:
    case 6:
        scene = D_801B848C;
        /* From zero, eight additions reach 255. The next update advances to the hold. */
        if (scene->field1114 == 255) {
            D_801BA6F0 = 0;
            D_801BA6EC++;
        }
        scene->field1114 += 32;
        if (scene->field1114 > 255) scene->field1114 = 255;
        break;
    case 7:
        /* Hold for 181 updates, then spend one more update in phase 8. */
        if (++D_801BA6F0 == 181) {
            D_801BA6F0 = 0;
            D_801BA6EC++;
        }
        break;
    case 8:
        D_801BA6EC++;
        break;
    case 9:
        if (D_801B848C->field1114 == 0) {
            D_801BA70C = 0;
            D_801BA6F0 = 0;
            /*
             * The subtraction below still runs on this path, leaving 223 for the later
             * exit fade.
             */
            D_801B848C->field1114 = 255;
            D_801BA6EC++;
        }
        reduce_opacity();
        break;
    case 10:
        D_801BA6E1 = 1;
        D_801BA6EC++;
        break;
    case 11:
        draw_animation(D_801B8490);
        current = D_801B8490;
        /* Sample frame 49 before requesting BGM 52 at the transition to frame 50. */
        if (++current->resources.frame == 50) func_0003fb94(&g_bgm_sound_channel, 52);
        {
            s32 frame;
            SkelCE *set;
            set = D_801B8490->resources.set;
            frame = current->resources.frame;
            /* The first signed word in the set limits the incremented frame. */
            last = *(s32 *)set;
            if (frame >= last) {
                current->resources.frame = last;
                D_801BA6EC++;
            }
        }
        break;
    case 12:
        /* Hold the last sampled pose for nine updates before the blend. */
        if (++D_801BA6F0 == 9) {
            D_801BA6F0 = 0;
            D_801BA6EC++;
        }
        break;
    case 13:
        /*
         * The phase lasts 65 updates. The blend counter and the prefix image opacity
         * advance independently of the motion frame.
         */
        func_001D9338();
        if (++D_801BA6F0 == 65) D_801BA6EC++;
        {
            Descriptor15ImageState *state = D_801B848C;
            state->field1116 = (u16)D_801B848C->field1116 + 32;
            if (state->field1116 > 255) state->field1116 = 255;
        }
        break;
    case 14:
        if (D_801B848C->field1114 == 0) {
            D_801BA6F0 = 0;
            D_801BA6EC++;
        }
        reduce_opacity();
        break;
    case 15:
        /* On the second update restore three buffers and stop drawing the animation. */
        if (++D_801BA6F0 != 1) {
            campaign_restore_triple_framebuffers();
            D_801BA6E1 = 0;
            D_801BA6F0 = 0;
            D_801BA6EC++;
        }
        break;
    case 16:
        if (++D_801BA6F0 == 4) return 1;
        break;
    }
    /*
     * Test the resulting phase. With ROM bit 0x02 set, any new press can skip in phases
     * 11 through 13, including the update that enters 11. The skip requests a BGM stop
     * over ten frames and joins the normal fade. Neither still accepts it.
     */
    if (story_event_read_masked_rom_word(2) && (u32)(D_801BA6EC - 11) < 3 && D_800E8100) {
        func_0003fd74(&g_bgm_sound_channel, 10);
        D_801BA6EC = 14;
    }
    return 0;
}

/* === Frame composition === */

/* Use the low byte of the opacity deficit as the fade value, omitting a zero deficit. */
static inline void emit_fade(s32 opacity, s32 full)
{
    if (opacity != full) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B84E0);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFF & (full - opacity));
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80186610);
    }
}

/* Draw populated slots in animation record order. */
static inline void draw_slots(Descriptor15Animation *animation)
{
    u32 i;

    for (i = 0; i < animation->resources.set->n; i++) {
        Descriptor15Slot *slot = animation->resources.slots[i];
        if (slot != 0) {
            slot->draw(slot);
        }
    }
}

/* Start at the current matrix, vertex and reflection light offsets. */
static inline void begin_frame(u32 vertex_index)
{
    BootFrameBuffers *frame = g_active_frame_buffers;
    Loader244Vertex *vertices = frame->slot4;

    D_801969B0 = (DispatchMatrix *)frame->matrix_slots + gCardMatrixCount;
    D_80197178 = vertices + vertex_index;
    D_801BA6F4 = frame->lookat[D_800C4C48];
}

/*
 * Prepare the auxiliary buffer and draw one active pass. Animation takes precedence
 * over the second still, then the first. Publish the space consumed in the frame
 * buffers.
 */
void campaign_intro_draw(void)
{
    BootFrameBuffers *frame;

    begin_frame(D_800E79E0);
    campaign_prepare_aux_buffer_and_clear();
    if (D_801BA6E1) {
        func_001CFA18();
        /* A nonzero field1116 enables both prefix images beneath the animated slots. */
        if (D_801B848C->field1116) {
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8498);
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80186610);
            func_001D8ACC();
        }
        /*
         * Before phase 14 fade the background first. During exit apply field1114 after
         * the slots so that the fade covers the whole pass.
         */
        if (D_801BA6EC < 14) emit_fade(D_801B848C->field1116, 255);
        if (D_801B848C->field110C == 0) func_001D9000();
        else func_001D91CC();
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8598);
        if (D_801B848C->field110C == 0) {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xD9FFFFFF, 0x40000);
            COMBAT_DRAW_PAIR(0xD7000002, 0x07C007C0);
            COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF87C);
        }
        draw_slots(D_801B8490);
        COMBAT_DRAW_PAIR(0xD7000000, 0);
        if (D_801BA6EC >= 14) emit_fade(D_801B848C->field1114, 255);
    } else if (D_801BA70C) {
        func_001CFA18();
        func_001D8D30();
        if ((D_801BA6EC == 6) | (D_801BA6EC == 9)) emit_fade(D_801B848C->field1114, 255);
    } else if (D_801BA6E0) {
        func_001CFA18();
        campaign_intro_draw_first_image();
        if ((D_801BA6EC == 1) | (D_801BA6EC == 4)) emit_fade(D_801B848C->field1114, 255);
    }
    frame = g_active_frame_buffers;
    gCardMatrixCount += D_801969B0 - ((DispatchMatrix *)frame->matrix_slots + gCardMatrixCount);
    D_800E79E0 += D_80197178 - ((Loader244Vertex *)frame->slot4 + D_800E79E0);
    D_800C4C48 += (ReflectLight (*)[2])D_801BA6F4 - &frame->lookat[D_800C4C48];
}
