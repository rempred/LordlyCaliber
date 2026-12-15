/*
 * World map controller. D_80197AF8 points to the active Loader79730State. The map scrolls
 * by (x,y), the cursor sits at (offsetX,offsetY) on screen and the traveler follows
 * (referenceX,referenceY) in map coordinates. ROUTE_MODE reads and writes D_80196A9A. Route
 * node numbers start at one. pathIndex is a zero based highlight.
 *
 * To change navigation, pair the phase 3 motion rules with the radius in func_0007cc68. To
 * change travel time, inspect phase 7 and the route points in D_801A70B0. Command IDs come
 * from world_map_build_command_list. Paid battles use separate decisions for squad price in
 * func_0007cdd4 and opponent selection in phases 0xC and 0xD.
 */

#include "common/bcopy.h"
#include "game/story_roster_request.h"
#include "common/types.h"
#include "game/army_org_list_cursor.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/character_record.h"
#include "game/cold_boot_loader_79730.h"
#include "game/cold_boot_loader_options.h"
#include "game/cold_boot_loader_panels.h"
#include "game/panel_constructor.h"
#include "game/sound_channel.h"
#include "game/sound_channel_services.h"
#include "game/sound_channel_table.h"
#include "game/sprite_sequence.h"
#include "game/story_event_entry.h"

typedef struct {
    u16 year;
    u8 month, day;
} Date420;

typedef struct {
    u8 value;
} RouteModeByte;

extern SoundChannel g_bgm_sound_channel[];
extern u8 D_801936A7[];
extern u8 D_80196A9A;
extern u8 D_80196AA5;
extern u8 D_80196AEA;
extern u8 D_80196AEB;
extern u16 D_80196A9C[4];
extern Date420 g_calendar_date;

/* KMC schedules the purchase load early if this table is const. */
LoaderOptionValue D_801A7AE0[][6] = {
    { { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 } },
    { { 19, 15, 0 }, { 11, 17, 0 }, { 20, 18, 0 }, { 14, 16, 40 }, { 12, 17, 0 }, { 0, 99, 0 } },
    { { 25, 19, 10 }, { 65, 18, 0 }, { 185, 19, 40 }, { 186, 18, 0 }, { 64, 17, 40 }, { 0, 99, 0 } },
    { { 40, 17, 0 }, { 9, 17, 0 }, { 23, 17, 0 }, { 42, 17, 0 }, { 31, 16, 0 }, { 0, 99, 0 } },
    { { 40, 17, 0 }, { 9, 17, 0 }, { 23, 17, 0 }, { 42, 17, 0 }, { 31, 16, 0 }, { 0, 99, 0 } },
    { { 3, 15, 0 }, { 19, 16, 0 }, { 20, 16, 0 }, { 17, 16, 0 }, { 18, 16, 0 }, { 0, 99, 0 } },
    { { 1, 15, 0 }, { 2, 15, 0 }, { 4, 15, 0 }, { 5, 15, 0 }, { 7, 15, 0 }, { 0, 99, 0 } },
    { { 78, 20, 10 }, { 57, 21, 20 }, { 97, 20, 10 }, { 66, 19, 0 }, { 98, 19, 10 }, { 0, 99, 0 } },
    { { 88, 19, 0 }, { 54, 17, 0 }, { 58, 19, 0 }, { 46, 20, 10 }, { 487, 17, 0 }, { 0, 99, 0 } },
    { { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 } },
    { { 30, 17, 0 }, { 483, 18, 10 }, { 30, 17, 0 }, { 59, 18, 0 }, { 484, 16, 0 }, { 1000, 22, 0 } },
    { { 170, 24, 30 }, { 269, 29, 40 }, { 103, 28, 40 }, { 83, 25, 40 }, { 132, 28, 40 }, { 1001, 35, 0 } },
    { { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 } },
    { { 163, 28, 40 }, { 169, 32, 40 }, { 197, 30, 50 }, { 181, 23, 20 }, { 199, 27, 50 }, { 0, 99, 0 } },
    { { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 } },
    { { 172, 26, 40 }, { 174, 27, 50 }, { 194, 29, 40 }, { 198, 27, 50 }, { 175, 26, 40 }, { 0, 99, 0 } },
    { { 172, 26, 40 }, { 493, 29, 30 }, { 200, 34, 50 }, { 169, 26, 30 }, { 122, 21, 50 }, { 0, 99, 0 } },
    { { 152, 29, 50 }, { 132, 31, 40 }, { 155, 31, 50 }, { 219, 30, 40 }, { 348, 29, 50 }, { 0, 99, 0 } },
    { { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 } },
    { { 144, 25, 50 }, { 146, 31, 50 }, { 148, 32, 30 }, { 204, 31, 50 }, { 145, 26, 30 }, { 0, 99, 0 } },
    { { 492, 30, 20 }, { 183, 25, 60 }, { 491, 35, 60 }, { 360, 28, 40 }, { 204, 26, 60 }, { 0, 99, 0 } },
    { { 75, 19, 10 }, { 111, 21, 10 }, { 109, 22, 20 }, { 99, 21, 50 }, { 110, 21, 40 }, { 0, 99, 0 } },
    { { 106, 20, 20 }, { 133, 20, 20 }, { 107, 23, 30 }, { 201, 21, 20 }, { 79, 20, 30 }, { 0, 99, 0 } },
    { { 93, 20, 10 }, { 58, 19, 10 }, { 104, 21, 20 }, { 488, 23, 20 }, { 20, 18, 20 }, { 0, 99, 0 } },
    { { 162, 24, 20 }, { 112, 21, 20 }, { 160, 24, 20 }, { 85, 22, 20 }, { 144, 23, 20 }, { 1002, 30, 0 } },
    { { 133, 23, 20 }, { 138, 23, 20 }, { 79, 25, 30 }, { 170, 24, 20 }, { 122, 21, 30 }, { 0, 99, 0 } },
    { { 125, 23, 30 }, { 171, 25, 30 }, { 101, 27, 30 }, { 138, 25, 30 }, { 135, 24, 30 }, { 0, 99, 0 } },
    { { 227, 25, 20 }, { 172, 26, 30 }, { 169, 26, 20 }, { 134, 25, 30 }, { 356, 24, 20 }, { 0, 99, 0 } },
    { { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 } },
    { { 154, 31, 60 }, { 219, 39, 60 }, { 216, 33, 20 }, { 217, 30, 60 }, { 218, 33, 20 }, { 0, 99, 0 } },
    { { 164, 28, 60 }, { 494, 27, 60 }, { 179, 31, 60 }, { 229, 26, 40 }, { 203, 31, 60 }, { 0, 99, 0 } },
    { { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 } },
    { { 220, 24, 30 }, { 229, 25, 50 }, { 203, 33, 60 }, { 489, 25, 50 }, { 490, 24, 60 }, { 0, 99, 0 } },
    { { 225, 27, 60 }, { 224, 28, 60 }, { 227, 27, 60 }, { 476, 43, 60 }, { 193, 28, 60 }, { 0, 99, 0 } },
    { { 214, 33, 80 }, { 555, 34, 80 }, { 212, 35, 60 }, { 213, 34, 60 }, { 215, 35, 60 }, { 0, 99, 0 } },
    { { 475, 32, 80 }, { 175, 30, 80 }, { 471, 50, 50 }, { 173, 28, 80 }, { 169, 27, 50 }, { 0, 99, 0 } },
    { { 556, 32, 60 }, { 257, 35, 60 }, { 256, 37, 50 }, { 206, 32, 50 }, { 220, 33, 50 }, { 0, 99, 0 } },
    { { 383, 35, 60 }, { 206, 26, 60 }, { 352, 34, 80 }, { 149, 36, 50 }, { 473, 45, 80 }, { 0, 99, 0 } },
    { { 357, 28, 50 }, { 494, 31, 40 }, { 405, 44, 40 }, { 495, 28, 30 }, { 168, 33, 40 }, { 0, 99, 0 } },
    { { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 } },
    { { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 } },
    { { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 }, { 0, 99, 0 } },
    { { 125, 23, 30 }, { 171, 25, 30 }, { 101, 27, 30 }, { 138, 25, 30 }, { 135, 24, 30 }, { 0, 99, 0 } },
    { { 78, 20, 10 }, { 57, 21, 20 }, { 97, 20, 10 }, { 66, 19, 0 }, { 98, 19, 10 }, { 0, 99, 0 } },
    { { 227, 25, 20 }, { 172, 26, 30 }, { 169, 26, 20 }, { 134, 25, 30 }, { 356, 24, 20 }, { 0, 99, 0 } },
    { { 475, 32, 80 }, { 175, 30, 80 }, { 471, 50, 50 }, { 173, 28, 80 }, { 169, 27, 50 }, { 0, 99, 0 } },
    { { 125, 23, 30 }, { 171, 25, 30 }, { 101, 27, 30 }, { 138, 25, 30 }, { 135, 24, 30 }, { 0, 99, 0 } },
    { { 357, 28, 50 }, { 494, 31, 40 }, { 405, 44, 40 }, { 495, 28, 30 }, { 168, 33, 40 }, { 0, 99, 0 } },
};

extern u16 D_801A70B0[][14];
extern const u16 D_801A69BC[];
extern const u16 D_801A69A4[12];
extern u8 D_801939D7[];
extern u8 D_80196AA6;
extern u8 D_801936AA[];
extern u8 D_80193A90[];
extern s8 *D_800C47F0;
extern u16 D_800C4B28;
extern u16 D_800E9BE4;
extern u8 D_80187031;
extern u8 D_8018F481;
extern u8 D_80193670;
extern u8 D_80193671[];
extern s32 D_801939DC[];
extern u32 g_player_goth[];
extern const SpriteCommand D_8019A544[];
extern const SpriteCommand D_8019A554[];
extern u8 D_80193672;
extern s8 D_801936A8;
extern SoundChannel D_800EB240;
extern SoundChannel D_800EB290;

void *resource_alloc(u32 size);
void *resource_free(void *allocation);
void *resource_load_decompressed(u32 resource);
u32 resource_read_header_size(u32 resource);
void *resource_dma_read(void *destination, u32 resource);
void story_event_reload_programs(void);
void world_map_build_command_list(void);
void army_clear_scenario_records(void);
void func_00051cc0(void);
void world_map_init_formation_preview(void);
void func_000225d0(void *matrix, float, float, float, float, float, float, float);
void func_000210c0(void *matrix, float, float, float, float, float, float, float, float, float);
void guMtxIdent(void *matrix);
void func_0007e2e4(void);
void world_map_free_formation_preview(void);
void story_event_free_programs(void);
void func_00019e10(void);
void boot_resource_probe_dispatch_prepare(s32);
void boot_resource_probe_dispatch_apply(s32);
void *boot_resource_probe_dispatch_result_build(s32);
u8 *strcpy_0002c950(u8 *, const u8 *);
void func_0003fd74(SoundChannel *channel, s32 gain);
s32 calendar_increment_day(Date420 *date);
s32 event_flag_test(s16);
s32 func_0004813C(s32);
void story_event_reset_context(void);
void story_event_set_context_halfword_08(s16);
void panel_destroy_all(void);
void func_00052284(Panel *panel);
void world_map_open_confirmation_panel(s32, u16);
void world_map_open_help_panel(s32, u16);
void world_map_open_wide_message_panel(s32, u16);
void world_map_open_message_with_sound(s32, u16);
void world_map_set_option_help(u32);
void world_map_find_weighted_route(u8, u8, u8 *);
void world_map_update_traveler_direction(s32, s32);
void world_map_write_path_visibility(u8, u8);
s8 world_map_read_path_command(void);
void *world_map_copy_exit_frame(void);
void world_map_blend_exit_rings(s16, s16);
void world_map_build_formation_masks(s32 useSourcePositions, const SquadRecord *record);
int world_map_get_node_kind(int number);
float __builtin_sqrtf(float);

static void func_0007ca04(void);
static void func_0007cb38(void);
static s16 func_0007cc68(void);
static void func_0007cdd4(void);
static void func_0007d064(s32 request);

#define NULL ((void *)0)
#define CURSOR_ABS(value) ((value) >= 0 ? (value) : -(value))
/* The field access keeps KMC using a base register for the route updates. */
#define ROUTE_MODE (((RouteModeByte *)&D_80196A9A)->value)

/* === Map lifetime === */

/*
 * Allocate and clear the map state, prepare the traveler and command strip, then position
 * the traveler from the selector and normalize the army. The saved map and cursor
 * coordinates survive overlay changes.
 */
void world_map_init(void)
{
    u32 modeValue;
    Loader79730State *state;
    u8 reset = 0;
    s32 i, j;
    u32 *directory, *output;
    u32 colorKey, alphaKey;
    u8 *colorImage, *alphaImage, *alpha;
    u16 *palette;
    u8 *row, *indices;
    volatile u8 *mode;

    if (g_bgm_sound_channel[0].saved[0] != 7) {
        func_0003FC40(g_bgm_sound_channel, 6, 10);
    }
    bzero(&g_battle_clash_descriptor, 0x1C);
    D_80197AF8 = resource_alloc(0x470);
    bzero(D_80197AF8, 0x470);
    D_80197AF8->depth = D_80197AF8->phase = D_80197AF8->radiusScale = D_80197AF8->field1C8 = 0;
    D_80197AF8->buffer00 = resource_load_decompressed(0x01D91CF6);
    D_80197AF8->buffer04 = resource_load_decompressed(0x01DD2486);
    D_80197AF8->buffer28 = resource_load_decompressed(0x01DC2EE8);
    D_80197AF8->buffer0C = resource_load_decompressed(0x01DC873E);
    D_80197AF8->buffer10 = resource_load_decompressed(0x01DCB92C);
    D_80197AF8->buffer38 = resource_load_decompressed(0x01DDBDBE);
    D_80197AF8->palette = resource_load_decompressed(0x01DD375A);
    D_80197AF8->buffer2C = resource_load_decompressed(0x01DDDB12);
    D_80197AF8->buffer24 = resource_load_decompressed(0x01DF98EA);
    /* Each command art directory supplies a palette at entry 0 and an image at entry 9. */
    directory = resource_alloc(resource_read_header_size(0x01DEA00A));
    resource_dma_read(directory, 0x01DEA00A);
    D_80197AF8->buffer18 = resource_load_decompressed(directory[0]);
    D_80197AF8->buffer14 = resource_load_decompressed(directory[9]);
    resource_free(directory);
    directory = resource_alloc(resource_read_header_size(0x01DEC07C));
    resource_dma_read(directory, 0x01DEC07C);
    D_80197AF8->buffer20 = resource_load_decompressed(directory[0]);
    D_80197AF8->buffer1C = resource_load_decompressed(directory[9]);
    resource_free(directory);

    /* Character 1 in primary class 0x53 selects a separate pair of traveler resources. */
    D_80197AF8->buffer34 = resource_alloc(0x18000);
    if (g_player_character_records[1].record.primary_class_id == 0x53) {
        colorKey = 0x01DD7E60;
        alphaKey = 0x01DDA29E;
    } else {
        colorKey = 0x01DD40CA;
        alphaKey = 0x01DD640E;
    }
    output = D_80197AF8->buffer34;
    colorImage = resource_load_decompressed(colorKey);
    indices = (u8 *)((u16 *)colorImage + 256);
    palette = (u16 *)colorImage;
    alphaImage = resource_load_decompressed(alphaKey);
    alpha = alphaImage;

    /*
     * Expand 24 images of 32 by 32 pixels. Each five bit color occupies the high bits of a
     * byte and the separate alpha stream supplies the low byte.
     */
    for (i = 0, row = indices; i < 0x300; i++, row += 32) {
        for (j = 0; j < 32; j++) {
            u16 color = palette[row[j]];
            u32 opacity = *alpha++;
            *output++ = ((u32)(color & 0xF800) << 16) | ((color & 0x7C0) << 13) |
                        ((color & 0x3E) << 10) | opacity;
        }
    }
    resource_free(alphaImage);
    resource_free(colorImage);
    story_event_run_entry_with_saved_context(0x43, 3);
    D_80197AF8->fade = 1;
    D_80197AF8->alpha = 0;
    {
        Loader79730State *pathState = D_80197AF8;
        D_80197AF8->direction = 0;
        pathState->field1D8 = 0;
        pathState->pathIndex = -1;
        D_80197AF8->field50 = 1;
    }
    /* Persistent order is map x, map y, cursor x, cursor y. */
    D_80197AF8->offsetX = D_80196A9C[2];
    D_80197AF8->offsetY = D_80196A9C[3];
    D_80197AF8->x = D_80196A9C[0];
    D_80197AF8->y = D_80196A9C[1];
    {
        float *values = (float *)D_80197AF8->padF0;
        s32 *words = (s32 *)&D_80197AF8->padF0[12];

        values[0] = 0.0f;
        values[1] = -100.0f;
        values[2] = 25.0f;
        words[0] = 0;
        words[1] = 0;
        words[2] = 0;
    }
    D_80197AF8->selection = 0;
    story_event_reload_programs();
    world_map_build_command_list();
    /*
     * One override changes help, label and save lookups. Travel still indexes physical
     * nodes.
     */
    for (i = 0; i < 40; i++) {
        D_80197AF8->nodes[i] = i;
    }
    D_80197AF8->nodes[D_80196AEA] = D_80196AEB;
    /*
     * Seed a zero selector with 0xA4 just long enough to use node 0x24 and set the high bit
     * latch. Only a previously nonzero high bit selector clears scenario records here.
     */
    if (D_80196A9A == 0) {
        D_801936A7[0] = 0xFF;
        D_80196A9A = 0xA4;
        reset++;
    } else if (D_80196A9A & 0x80) {
        army_clear_scenario_records();
    }
    mode = &D_80196A9A;
    D_80197AF8->fieldE6 = 0;
    if (*mode & 0x80) {
        D_80196AA5 = 1;
    }
    /*
     * fieldE6 carries the prompt condition until the first movement update clears both
     * bytes.
     */
    if (D_80196AA5) {
        D_80197AF8->fieldE6++;
    }
    func_0007dc00(*mode >> 7);
    /* Keep the low six bits in fieldA0 and use them for the initial reference point. */
    *mode = modeValue = *mode & 63;
    state = D_80197AF8;
    *((u8 *)state + 0xA0) = modeValue;
    D_80197AF8->referenceX = D_801A7510[*mode - 1].x;
    D_80197AF8->referenceY = D_801A7510[*mode - 1].y;
    if (reset) {
        *mode = 0;
    }
    func_00051cc0();
    world_map_init_formation_preview();
    func_000225d0((u8 *)D_80197AF8 + 0x208, -160, 160, -120, 120, -10, 100, 1);
    func_000210c0((u8 *)D_80197AF8 + 0x248, 0, 0, -10, 0, 0, 0, 0, 1, 0);
    guMtxIdent((u8 *)D_80197AF8 + 0x288);
    /* Apply roster recovery, soldier HP scaling and the equipped count refresh on entry. */
    func_0007e2e4();
}

/*
 * Save the four view coordinates and release the preview, scripts, frame and map resources.
 * The terminal update copies the result before this clears D_80197AF8.
 */
static void func_00079d18(void)
{
    world_map_free_formation_preview();
    story_event_free_programs();
    D_80196A9C[0] = D_80197AF8->x;
    D_80196A9C[1] = D_80197AF8->y;
    D_80196A9C[2] = D_80197AF8->offsetX;
    D_80196A9C[3] = D_80197AF8->offsetY;
    func_00019e10();
    resource_free(D_80197AF8->buffer3C);
    resource_free(D_80197AF8->buffer34);
    resource_free(D_80197AF8->buffer18);
    resource_free(D_80197AF8->buffer14);
    resource_free(D_80197AF8->buffer20);
    resource_free(D_80197AF8->buffer1C);
    resource_free(D_80197AF8->buffer24);
    resource_free(D_80197AF8->buffer2C);
    resource_free(D_80197AF8->palette);
    resource_free(D_80197AF8->buffer38);
    resource_free(D_80197AF8->buffer0C);
    resource_free(D_80197AF8->buffer10);
    resource_free(D_80197AF8->buffer28);
    resource_free(D_80197AF8->buffer04);
    resource_free(D_80197AF8->buffer00);
    resource_free(D_80197AF8);
    D_80197AF8 = 0;
}

/*
 * Bias the displacement by half a pixel in the direction of travel. The caller truncates
 * only after adding the segment origin.
 */
static inline float route_displacement(float step, float frame)
{
    if (step < 0.0f)
        return step * frame - 0.5f;
    return step * frame + 0.5f;
}

/* === World map state machine === */

/*
 * Process the current phase. Return zero while active and the saved result after the exit
 * fade. history holds the phase to resume after a wait. radiusScale serves as a substage or
 * frame counter according to the phase.
 */
s32 world_map_update(void)
{
    Loader79730State *state;
    s16 routeIndex;
    s32 optionIndex, skipped;
    LoaderOption *listRow;
    Loader79730State *motion, *phaseMap;
    s32 squadIndex, memberIndex;
    s32 mapOriginX;
    s32 mapOriginY;
    s32 targetX;
    s32 targetY;
    CharacterRecord56 *offeredMember;
    CharacterRecord56 *squadMember;
    Loader79730Path *path;
    LoaderOption *optionRow;
    float segmentEndY;
    float segmentEndX;
    float segmentStartX;
    float segmentStartY;
    s16 initialNode;
    s16 originalCursorX;
    s16 pathStage;
    s16 cursorYBeforeSnap;
    s32 previousOption;
    s16 nextSquadPhase;
    s16 cursorXBeforeSnap;
    s16 highlightedNode;
    s16 offerIndex;
    s16 poppedDepth;
    s16 fadeFrame;
    s16 finalFrame;
    s16 cursorBeforeUp;
    s16 cursorBeforeDown;
    s16 nodeIndex;
    s16 selectedIndex;
    s32 nodeOffset;
    s16 saveStage;
    s16 routeStage;
    s16 phase;
    s16 squadStage;
    s16 restoreDepth;
    s16 panelDepth;
    s16 nextMenuPhase;
    s16 menuPhase;
    s32 scrollStepY;
    s32 cursorDeltaX;
    s32 nodeDeltaX;
    s32 panelLeft;
    s32 pixelStep;
    s32 selectedRegion;
    s32 offerRegion;
    s32 nodeDeltaY;
    s32 cursorDeltaY;
    s32 panelTop;
    s32 panelRight;
    s32 mapX;
    s32 mapY;
    s32 saveInput;
    s32 savePromptResult;
    s32 mapLeft;
    s32 mapRight;
    s32 mapUp;
    s32 mapDown;
    s32 optionInput;
    s32 squadInput;
    s32 squadPromptResult;
    s32 panelBottom;
    s32 pathPromptResult;
    s32 panelAnswer;
    s32 boundedRight;
    s32 boundedBottom;
    s32 optionSound;
    s32 centerDeltaX;
    s32 stepChanged;
    s32 skippedRows;
    s32 pointCount;
    s8 scrollY;
    s32 centerDeltaY;
    s8 pathResult;
    s32 signedEdge;
    s8 scrollX;
    struct LoaderSaveRowTag *selectedSaveRow;
    struct LoaderSaveRowTag *firstSaveRow;
    struct LoaderSaveRowTag *secondSaveRow;
    const u16 *regionValues;
    const u16 *offerValues;
    s32 regionValue;
    s32 offeredItem;

    u16 previousCursorX;
    u16 previousCursorY;
    u16 animationFrame;
    s32 result;
    u16 savePhase;
    u16 previousDepth;
    u16 historyDepth;
    s32 priorPanelDepth;
    u32 optionRowIndex;
    u8 offeredSquad;
    u8 savedByte;
    u8 oneBasedNode;
    u8 savedOption;
    u8 routeIndexBeforeStep;
    u8 pointIndex;
    u8 choice;
    u32 itemIndex;
    u8 previousValue;
    s32 itemSlot;
    Panel *currentPanel;
    void *panelStatus;

    phase = D_80197AF8->phase;
    result = 0;
    switch (phase) {
        /* === Entry fade and scripted destination === */
        case 0x0:
            D_80197AF8->history[D_80197AF8->depth].phase = ++D_80197AF8->phase;
            D_80197AF8->phase = 0x4D;
            D_80197AF8->depth++;
            break;
        /* Run pending path commands before consuming the requested destination in phase 2. */
        case 0x1:
            if (D_80193A8C == NULL) {
                D_80197AF8->phase++;
                break;
            }
            D_80197AF8->history[D_80197AF8->depth].phase = ++D_80197AF8->phase;
            D_80197AF8->phase = 0x1E;
            D_80197AF8->depth++;
            break;
        case 0x2:
            D_80197AF8->speed = 1.0f;
            D_80197AF8->saveRows[0] = NULL;
            D_80197AF8->saveRows[1] = NULL;
            D_80197AF8->radiusScale = 0;
            /*
             * Consume the request even if no route exists. Failure leaves phase 2 to reset
             * the highlight on the next update.
             */
            if (D_801939D7[0] != 0) {
                ROUTE_MODE &= 0x7F;
                D_80197AF8->pathIndex = D_801939D7[0] - 1;
                world_map_find_weighted_route(ROUTE_MODE, D_801939D7[0], D_80197AF8->route);
                if (D_80197AF8->route[0] != 0) {
                    D_80197AF8->phase = 7;
                }
                D_801939D7[0] = 0;
                break;
            }
            D_80197AF8->pathIndex = -1;
            D_80197AF8->phase = (u16)D_80197AF8->phase + 1;
            break;
        /* === Cursor movement and node actions === */
        case 0x3:
            if (D_80197AF8->field50 == 0) {
                D_80197AF8->field50 = 1;
            }
            /*
             * Convert the cursor to map coordinates for facing. Drawing uses the opposite
             * 32 pixel translation.
             */
            world_map_update_traveler_direction((D_80197AF8->x + D_80197AF8->offsetX) - 0x20,
                          (D_80197AF8->y + D_80197AF8->offsetY) - 0x20);
            /*
             * Priority is help, confirm, scroll mode, then the command strip. Help and
             * confirm consume the press even with no highlighted node.
             */
            if (D_800E8100 & 0x1000) {
                initialNode = D_80197AF8->pathIndex;
                if (initialNode < 0) {
                    break;
                }
                world_map_open_help_panel((D_80197AF8->nodes[initialNode + 1] - 1) | 0x3B000, 0U);
                D_80197AF8->history[D_80197AF8->depth].phase = D_80197AF8->phase;
                D_80197AF8->phase = 0x50;
                D_80197AF8->depth++;
                break;
            }
            if (D_800E8100 & 0x8000) {
                highlightedNode = D_80197AF8->pathIndex;
                if (highlightedNode < 0) {
                    break;
                }
                /*
                 * Search only for a different destination. An empty route leaves the cursor
                 * active.
                 */
                if (ROUTE_MODE != (highlightedNode + 1)) {
                    world_map_find_weighted_route(ROUTE_MODE, (highlightedNode + 1) & 0xFF, D_80197AF8->route);
                    if (D_80197AF8->route[0] == 0) {
                        break;
                    }
                    D_80197AF8->phase = 7;
                    D_80197AF8->radiusScale = 0;
                    break;
                }
                /*
                 * On the current node, a nonzero script result can request entry directly
                 * or through the first confirmation prompt.
                 */
                story_event_set_context_halfword_08(1);
                if (func_0004813C(1) == 0) {
                    return result;
                }
                if (D_80197AF8->fieldE6 != 0) {
                    world_map_open_confirmation_panel(0x10002, 0U);
                    D_80197AF8->history[D_80197AF8->depth].phase = D_80197AF8->phase;
                    D_80197AF8->phase = 0x4E;
                    D_80197AF8->depth++;
                    break;
                }
                ROUTE_MODE |= 0x80;
                D_80197AF8->result = 0xA;
                D_80197AF8->phase = 0x63;
                break;
            }
            /*
             * Start one scroll indicator sequence per axis. Phase 9 uses the held input
             * word.
             */
            if (D_800E8100 & 2) {
                SpriteSequence *sequence;
                sequence = &D_80197AF8->frames[0];
                sequence->flags = 0x80;
                sequence->commands = D_8019A544;
                sequence = &D_80197AF8->frames[1];
                sequence->flags = 0x80;
                sequence->commands = D_8019A554;
                D_80197AF8->alphaStep = 0x10;
                D_80197AF8->alpha += (u8)D_80197AF8->alphaStep;
                D_80197AF8->phase = 9;
                break;
            }
            scrollY = 0;
            if (D_800E8100 & 0x10) {
                func_0007d064(6);
                D_80197AF8->selection = 0;
                world_map_build_command_list();
                /*
                 * Center the strip using the 18 pixel icon pitch. Option byte b4 shifts it
                 * vertically.
                 */
                panelLeft = 0xA0 - (D_80197AF8->count * 9);
                panelTop = 0x78 - (D_800E9C0A.b4 * 0x10);
                panelBottom = panelTop + 0x1A;
                panelRight = panelLeft + 0x80;
                func_00051eb0(0x800U, 3U, world_map_draw_command_strip, (s16)panelLeft, (s16)panelTop, (s16)panelRight,
                              (s16)panelBottom, (s16)panelLeft, (s16)panelTop, (s16)panelRight,
                              (s16)panelBottom);
                D_80197AF8->field50 = 0;
                D_80197AF8->phase++;
                break;
            }
            previousCursorX = (u16)D_80197AF8->offsetX;
            previousCursorY = (u16)D_80197AF8->offsetY;
            /*
             * Round speed before accelerating. Digital bounds are tested before applying
             * the whole step, with left and up winning opposing inputs.
             */
            pixelStep = (s32)(D_80197AF8->speed + 0.5f);
            scrollX = 0;
            if (D_800E79B0 & 0x200) {
                scrollX++;
                if ((s16)previousCursorX >= 0x29) {
                    D_80197AF8->offsetX = previousCursorX - pixelStep;
                }
            } else if (D_800E79B0 & 0x100) {
                if ((s16)previousCursorX < 0x110) {
                    D_80197AF8->offsetX = previousCursorX + pixelStep;
                }
                scrollX--;
            }
            if (D_800E79B0 & 0x800) {
                cursorBeforeUp = D_80197AF8->offsetY;
                scrollY++;
                if (cursorBeforeUp >= 0x29) {
                    D_80197AF8->offsetY = cursorBeforeUp - pixelStep;
                }
            } else if (D_800E79B0 & 0x400) {
                cursorBeforeDown = D_80197AF8->offsetY;
                if (cursorBeforeDown < 0xC0) {
                    D_80197AF8->offsetY = cursorBeforeDown + pixelStep;
                }
                scrollY--;
            }
            /*
             * Use the signed stick only with no digital motion. Division truncates toward
             * zero and screen y runs opposite stick y.
             */
            if ((scrollX == 0) & (scrollY == 0)) {
                s16 stickX = D_800C47F0[2];
                s16 stickY = D_800C47F0[3];
                s16 nextX = D_80197AF8->offsetX + stickX / 8;
                s16 nextY = D_80197AF8->offsetY - stickY / 8;
                if (nextX < 40)
                    nextX = 40;
                else if (nextX > 272)
                    nextX = 272;
                if (nextY < 40)
                    nextY = 40;
                else if (nextY > 192)
                    nextY = 192;
                D_80197AF8->offsetX = nextX;
                D_80197AF8->offsetY = nextY;
                if (stickX / 8 < 0)
                    scrollX++;
                else if (stickX / 8 > 0)
                    scrollX--;
                if (stickY / 8 > 0)
                    scrollY++;
                else if (stickY / 8 < 0)
                    scrollY--;
            }
            /*
             * The test precedes multiplication, so speed can exceed 8 for one update. Idle
             * resets it.
             */
            if ((scrollX != 0) | (scrollY != 0)) {
                if (D_80197AF8->speed < 8.0f)
                    D_80197AF8->speed *= 1.5f;
                else
                    D_80197AF8->speed = 8.0f;
            } else {
                D_80197AF8->speed = 1.0f;
            }
            /*
             * If an axis has input but its cursor position stayed fixed, pan the map on
             * that axis.
             */
            if (scrollX != 0 && D_80197AF8->offsetX == (s16)previousCursorX) {
                D_80197AF8->x -= pixelStep * scrollX;
            }
            scrollStepY = scrollY;
            if (scrollStepY != 0 && D_80197AF8->offsetY == (s16)previousCursorY) {
                D_80197AF8->y -= pixelStep * scrollStepY;
            }
            /*
             * The map origin ranges from (0,0) to (256,124), independently of the cursor
             * bounds.
             */
            mapX = D_80197AF8->x;
            if (mapX < 0) {
                D_80197AF8->x = 0;
            } else if (mapX >= 0x100) {
                D_80197AF8->x = 0x100;
            }
            mapY = D_80197AF8->y;
            if (mapY < 0) {
                D_80197AF8->y = 0;
            } else if (mapY >= 0x7C) {
                D_80197AF8->y = 0x7C;
            }
            nodeIndex = func_0007cc68();
            D_80197AF8->pathIndex = nodeIndex;
            selectedIndex = nodeIndex;
            if (selectedIndex < 0) {
                break;
            }
            /*
             * Each physical node occupies eight bytes. Measure its screen displacement from
             * the new cursor position.
             */
            nodeOffset = selectedIndex * 8;
            cursorXBeforeSnap = D_80197AF8->offsetX;
            mapOriginX = D_80197AF8->x - 32;
            nodeDeltaX = (((Loader79730Node *)((u8 *)D_801A7510 + nodeOffset))->x - mapOriginX) -
                         cursorXBeforeSnap;
            cursorYBeforeSnap = D_80197AF8->offsetY;
            mapOriginY = D_80197AF8->y - 32;
            nodeDeltaY = (((Loader79730Node *)((u8 *)D_801A7510 + nodeOffset))->y - mapOriginY) -
                         cursorYBeforeSnap;
            /*
             * cursorDelta points back to the previous cursor. Matching signs extend motion
             * by half its step when the step is at least two pixels. Otherwise use a
             * quarter of the node gap or a one pixel correction on each axis.
             */
            cursorDeltaX = (s16)previousCursorX - cursorXBeforeSnap;
            cursorDeltaY = (s16)previousCursorY - cursorYBeforeSnap;
            if (((cursorDeltaX > 0) & (nodeDeltaX > 0)) || ((cursorDeltaX < 0) & (nodeDeltaX < 0))) {
                if (CURSOR_ABS(cursorDeltaX) >= 2)
                    D_80197AF8->offsetX = D_80197AF8->offsetX - cursorDeltaX / 2;
            } else if (cursorDeltaX == 0 ||
                       CURSOR_ABS(cursorDeltaX) > CURSOR_ABS(nodeDeltaX / 4)) {
                D_80197AF8->offsetX += nodeDeltaX / 4;
            } else if (((CURSOR_ABS(cursorDeltaX) >= 2) & (nodeDeltaX != 0))) {
                D_80197AF8->offsetX = cursorXBeforeSnap + (nodeDeltaX > 0 ? 1 : -1);
            }
            if (((cursorDeltaY > 0) & (nodeDeltaY > 0)) || ((cursorDeltaY < 0) & (nodeDeltaY < 0))) {
                if (CURSOR_ABS(cursorDeltaY) >= 2)
                    D_80197AF8->offsetY = D_80197AF8->offsetY - cursorDeltaY / 2;
            } else if (cursorDeltaY == 0 ||
                       CURSOR_ABS(cursorDeltaY) > CURSOR_ABS(nodeDeltaY / 4)) {
                D_80197AF8->offsetY += nodeDeltaY / 4;
            } else if (((CURSOR_ABS(cursorDeltaY) >= 2) & (nodeDeltaY != 0))) {
                D_80197AF8->offsetY += nodeDeltaY > 0 ? 1 : -1;
            }
            /* This second clamp runs only when a node was found. */
            if (D_80197AF8->offsetX < 40)
                D_80197AF8->offsetX = 40;
            else if (D_80197AF8->offsetX > 272)
                D_80197AF8->offsetX = 272;
            if (D_80197AF8->offsetY < 40)
                D_80197AF8->offsetY = 40;
            else if (D_80197AF8->offsetY > 192)
                D_80197AF8->offsetY = 192;
            break;
        /* === Command strip === */
        case 0x4:
            if (D_800E8100 & 0x8000) {
                func_0007d064(6);
                D_80197AF8->result = 0;
                /*
                 * selection indexes the visible strip. Dispatch the command ID stored at that
                 * position.
                 */
                choice = D_80197AF8->choices[D_80197AF8->selection];
                switch (choice) {
                    case 0:
                        D_8018F320.kind = 0;
                        D_80197AF8->result = 2;
                        break;
                    case 1:
                        world_map_set_option_help(0x5C000U);
                        func_00051eb0(0x400U, 0U, world_map_draw_options, 0xA0, 0x2C, 0xA0, 0x30, 0x28, 0x2C,
                                      0x11A, 0x96);
                        D_80197AF8->visibleRows = 6;
                        D_80197AF8->first = 0;
                        D_80197AF8->cursor = 0;
                        /*
                         * totalRows is the last selectable index, including the reset command.
                         * Test 3 gates physical option 5.
                         */
                        D_80197AF8->totalRows = 0xC;
                        if (event_flag_test(3)) {
                            D_801A76B8[5].enabled = 1;
                            D_80197AF8->totalRows++;
                        } else {
                            D_801A76B8[5].enabled = 0;
                        }
                        func_0007ca04();
                        D_80197AF8->phase = 10;
                        break;
                    case 2:
                        /*
                         * Compute the ordered squad list and its prices before opening either
                         * battle panel.
                         */
                        func_0007cdd4();
                        if (D_80197AF8->squadCount == 0) {
                            break;
                        }
                        func_00051eb0(0x400U, 0U, world_map_draw_squad_list, 0x98, 0x6A, 0xA8, 0x7A, 0x60, 0x3C, 0xE0,
                                      0x98);
                        func_00051eb0(5U, 0U, world_map_draw_goth_panel, 0xEE, 0x22, 0xF6, 0x32, 0xC8, 0x20, 0x124,
                                      0x34);
                        world_map_build_formation_masks(0, &g_squad_records[D_80197AF8->squads[0].squad]);
                        D_80197AF8->phase = 0xB;
                        break;
                    case 3:
                        D_80197AF8->result = 3;
                        break;
                    case 4:
                        D_80197AF8->saveVisible = 2;
                        D_80197AF8->saveLast = 1;
                        D_80197AF8->saveFirst = 0;
                        /*
                         * Read the remembered slot via record 14. Fall back to the first row
                         * for indices outside the two slot menu.
                         */
                        boot_resource_probe_dispatch_apply(0xE);
                        D_80197AF8->saveRowIndex = (s16)D_80187031;
                        if (D_80197AF8->saveRowIndex >= 2) {
                            D_80197AF8->saveRowIndex = 0;
                        }
                        D_80197AF8->saveRows[0] = boot_resource_probe_dispatch_result_build(0);
                        D_80197AF8->saveRows[1] = boot_resource_probe_dispatch_result_build(1);
                        func_00051eb0(0x400U, 0U, world_map_draw_save_slots, 0xA0, 0x14, 0xA0, 0x14, 0x30, 0x50,
                                      0x110, 0xAC);
                        D_80197AF8->history[D_80197AF8->depth].phase = ++D_80197AF8->phase;
                        D_80197AF8->phase = 0x51;
                        D_80197AF8->depth++;
                        break;
                    case 6:
                        /*
                         * Request mask 0x40 and copy the remapped location text for prompt
                         * 0x1000D.
                         */
                        func_0004813C(0x40);
                        strcpy_0002c950(D_80193A90,
                                      D_801A7510[(D_80197AF8->nodes[ROUTE_MODE] - 1)].text);
                        world_map_open_confirmation_panel(0x1000D, 0U);
                        D_80197AF8->phase = 3;
                        D_80197AF8->history[D_80197AF8->depth].phase = 3;
                        historyDepth = (u16)D_80197AF8->depth;
                        menuPhase = 0x28;
                        D_80197AF8->phase = menuPhase;
                        D_80197AF8->depth = historyDepth + 1;
                    case 5:
                    case 7:
                    default:
                        break;
                }
                if (D_80197AF8->result != 0) {
                    D_80197AF8->phase = 0x62;
                }
                if (D_80197AF8->phase == 4) {
                    return result;
                }
                panel_destroy(panel_find_by_id(0x800U));
                return result;
            }
            if (D_800E8100 & 0x4000) {
                panel_destroy(panel_find_by_id(0x800U));
                func_0007d064(8);
                D_80197AF8->field50 = 1;
                D_80197AF8->phase = (u16)D_80197AF8->phase - 1;
                break;
            }
            /*
             * Left and right wrap within the visible command count. Help uses the selected
             * ID.
             */
            if (D_800E8700 & 0x200) {
                func_0007d064(2);
                if (D_80197AF8->selection)
                    D_80197AF8->selection--;
                else
                    D_80197AF8->selection = D_80197AF8->count - 1;
                break;
            }
            if (D_800E8700 & 0x100) {
                func_0007d064(2);
                D_80197AF8->selection =
                    D_80197AF8->selection == D_80197AF8->count - 1 ? 0 : D_80197AF8->selection + 1;
                break;
            }
            if (!(D_800E8100 & 0x1000)) {
                break;
            }
            world_map_open_help_panel((D_80197AF8->choices[D_80197AF8->selection] + 0x28) | 0x31000, 0U);
            D_80197AF8->history[D_80197AF8->depth].phase = D_80197AF8->phase;
            D_80197AF8->phase = 0x50;
            D_80197AF8->depth++;
            break;
        /* === Internal save selection and confirmation === */
        case 0x5:
            saveInput = world_map_update_list_selection((LoaderSelection *)&D_80197AF8->saveRowIndex) & 0xFFFF;
            switch (saveInput) {
                case 1:
                    /* Both empty and occupied slots use the same confirmation key. */
                    func_0007d064(9);
                    func_00054e24(0x46048, 0x100U, 0x98, 0xAC, 0xA8, 0xBC, 0x24, 0xA0, 0x11C, 0xC8);
                    savePhase = (u16)D_80197AF8->phase;
                    D_80197AF8->radiusScale = 0;
                    D_80197AF8->phase = savePhase + 1;
                    break;
                case 2:
                    func_0007d064(8);
                    D_80197AF8->radiusScale = 2;
                    D_80197AF8->phase = (u16)D_80197AF8->phase + 1;
                    break;
                default:
                    return result;
            }
            break;
        case 0x6:
            /*
             * Stage 0 reads the answer, 1 writes, 2 closes the panel and 3 releases both
             * previews. Cancel enters at stage 2.
             */
            saveStage = D_80197AF8->radiusScale;
            switch (saveStage) {
                case 0:
                    /*
                     * Negative one is pending. Zero schedules the write after the panel wait. Other
                     * answers return to selection.
                     */
                    savePromptResult = (s32)g_panel_list->fieldD4;
                    if (savePromptResult == -1) {
                        break;
                    }
                    if (savePromptResult == 0) {
                        D_80197AF8->radiusScale = saveStage + 1;
                    } else {
                        D_80197AF8->phase = (u16)D_80197AF8->phase - 1;
                    }
                    D_80197AF8->history[D_80197AF8->depth].phase = D_80197AF8->phase;
                    D_80197AF8->phase = 0x51;
                    D_80197AF8->depth++;
                    break;
                case 1:
                    /*
                     * Expose the remapped location only during the slot write. Record 14 then
                     * remembers the selected row independently.
                     */
                    savedByte = D_801936AA[0];
                    D_801936AA[0] = D_80197AF8->nodes[ROUTE_MODE];
                    boot_resource_probe_dispatch_prepare((s32)D_80197AF8->saveRowIndex);
                    D_801936AA[0] = savedByte;
                    D_80187031 = (u8)(u16)D_80197AF8->saveRowIndex;
                    boot_resource_probe_dispatch_prepare(0xE);
                    func_0007d064(0);
                    /*
                     * Refresh just the selected summary. Neither write has a return status test
                     * here.
                     */
                    selectedSaveRow = D_80197AF8->saveRows[D_80197AF8->saveRowIndex];
                    if (selectedSaveRow != NULL) {
                        resource_free(selectedSaveRow);
                    }
                    D_80197AF8->saveRows[D_80197AF8->saveRowIndex] =
                        boot_resource_probe_dispatch_result_build((s32)D_80197AF8->saveRowIndex);
                    D_80197AF8->radiusScale = (u16)D_80197AF8->radiusScale + 1;
                case 2:
                    func_00052284(panel_find_by_id(0x400U));
                    D_80197AF8->radiusScale = (u16)D_80197AF8->radiusScale + 1;
                    D_80197AF8->history[D_80197AF8->depth].phase = D_80197AF8->phase;
                    D_80197AF8->phase = 0x51;
                    D_80197AF8->depth++;
                    break;
                case 3:
                    firstSaveRow = D_80197AF8->saveRows[0];
                    if (firstSaveRow != NULL) {
                        resource_free(firstSaveRow);
                    }
                    secondSaveRow = D_80197AF8->saveRows[1];
                    if (secondSaveRow != NULL) {
                        resource_free(secondSaveRow);
                    }
                    D_80197AF8->phase = 3;
                    break;
                default:
                    return result;
            }
            break;
        /* === Route edges and calendar time === */
        case 0x7:
            routeStage = D_80197AF8->radiusScale;
            switch (routeStage) {
                case 0:
                    /*
                     * fieldE2 is the route edge, fieldE1 its signed path ID stored in a
                     * byte, fieldE4 the point index and fieldE3 the motion frame.
                     */
                    D_80197AF8->fieldE2 = 0;
                    D_80197AF8->radiusScale = (u16)D_80197AF8->radiusScale + 1;
                case 1:
                    routeIndexBeforeStep = D_80197AF8->fieldE2;
                    D_80197AF8->fieldE1 = world_map_find_signed_path(D_80197AF8->route[routeIndexBeforeStep],
                                                        D_80197AF8->route[routeIndexBeforeStep + 1]);
                    D_80197AF8->fieldE4 = 0;
                    /*
                     * Install the edge source as the current node. After the first edge,
                     * check arrival before the next departure. Either check can request
                     * exit 10.
                     */
                    ROUTE_MODE = D_80197AF8->route[D_80197AF8->fieldE2];
                    if (D_80197AF8->fieldE2 != 0) {
                        story_event_set_context_halfword_08(-1);
                        if (func_0004813C(1) != 0) {
                            D_80197AF8->result = 0xA;
                            D_80197AF8->phase = 0x63;
                        }
                    }
                    if (D_80197AF8->result != 0xA) {
                        story_event_set_context_halfword_08(1);
                        if (func_0004813C(1) != 0) {
                            /*
                             * Only the first departure can open the prompt. Setup below still runs
                             * this update even when the next phase has changed.
                             */
                            if (D_80197AF8->fieldE2 == 0 && D_80197AF8->fieldE6 != 0) {
                                world_map_open_confirmation_panel(0x10002, 0U);
                                D_80197AF8->phase = 3;
                                D_80197AF8->history[D_80197AF8->depth].phase = 3;
                                D_80197AF8->phase = 0x4E;
                                D_80197AF8->depth = (u16)D_80197AF8->depth + 1;
                            } else {
                                D_80197AF8->result = 0xA;
                                D_80197AF8->phase = 0x63;
                                ROUTE_MODE |= 0x80;
                            }
                        }
                    }
                    D_80197AF8->radiusScale = (u16)D_80197AF8->radiusScale + 1;
                case 2:
                    pointCount = 1;
                    if (D_80197AF8->fieldE4 == 0) {
                        /*
                         * Build each edge once as source, nonzero x waypoints, destination and
                         * a zero sentinel.
                         */
                        D_80197AF8->pathX[0] =
                            (s16)(u16)D_801A7510[D_80197AF8->route[D_80197AF8->fieldE2] - 1].x;
                        signedEdge = (s8)D_80197AF8->fieldE1;
                        D_80197AF8->pathY[0] =
                            (s16)D_801A7510[(D_80197AF8->route[D_80197AF8->fieldE2] - 1)].y;
                        {
                            s32 i;
                            s16 edge;
                            s16 px, py;
                            /*
                             * For a negative ID its complement is the magnitude minus one. Read
                             * the seven x,y pairs in reverse order, skipping holes.
                             */
                            if (signedEdge < 0) {
                                edge = (~signedEdge);
                                for (i = 6; i >= 0; i--) {
                                    px = ((u16 *)D_801A70B0)[edge * 14 + i * 2];
                                    py = ((u16 *)D_801A70B0)[edge * 14 + i * 2 + 1];
                                    if (((s16 *)D_801A70B0)[edge * 14 + i * 2]) {
                                        D_80197AF8->pathX[pointCount] = px;
                                        D_80197AF8->pathY[pointCount] = py;
                                        pointCount++;
                                    }
                                }
                                {
                                    Loader79730State *const map = D_80197AF8;
                                    map->pathX[pointCount] =
                                        D_801A7510[map->route[map->fieldE2 + 1] - 1].x;
                                    py = D_801A7510[map->route[map->fieldE2 + 1] - 1].y;
                                    map->pathY[pointCount++] = py;
                                }
                            } else {
                                /*
                                 * Forward IDs start at one. Each table row has fourteen
                                 * halfwords, two per point.
                                 */
                                edge = signedEdge - 1;
                                for (i = 0; i < 7; i++) {
                                    px = ((u16 *)D_801A70B0)[edge * 14 + i * 2];
                                    py = ((u16 *)D_801A70B0)[edge * 14 + i * 2 + 1];
                                    if (((s16 *)D_801A70B0)[edge * 14 + i * 2]) {
                                        D_80197AF8->pathX[pointCount] = px;
                                        D_80197AF8->pathY[pointCount] = py;
                                        pointCount++;
                                    }
                                }
                                {
                                    Loader79730State *const map = D_80197AF8;
                                    map->pathX[pointCount] =
                                        D_801A7510[map->route[map->fieldE2 + 1] - 1].x;
                                    py = D_801A7510[map->route[map->fieldE2 + 1] - 1].y;
                                    map->pathY[pointCount++] = py;
                                }
                            }
                            {
                                Loader79730State *const sentinel = D_80197AF8;
                                sentinel->pathX[pointCount] = 0;
                                sentinel->pathY[pointCount] = 0;
                            }
                        }
                    }
                    {
                        s16 startX, startY;
                        s32 endX, endY;
                        /*
                         * Advance fieldE4 to the segment end. The motion pass uses fieldE4
                         * minus one as its origin on every update.
                         */
                        pointIndex = D_80197AF8->fieldE4;
                        segmentStartX = (float)D_80197AF8->pathX[pointIndex];
                        segmentStartY = (float)D_80197AF8->pathY[pointIndex];
                        segmentEndX = (float)D_80197AF8->pathX[pointIndex + 1];
                        segmentEndY = (float)D_80197AF8->pathY[pointIndex + 1];
                        D_80197AF8->fieldE4 = pointIndex + 1;
                        startX = (s32)segmentStartX;
                        startY = (s32)segmentStartY;
                        endX = (s32)segmentEndX;
                        endY = (s32)segmentEndY;
                        D_80197AF8->referenceX = startX;
                        D_80197AF8->referenceY = startY;
                        world_map_update_traveler_direction(endX, endY);
                        motion = D_80197AF8;
                        motion->fieldE3 = 0;
                        phaseMap = D_80197AF8;
                        /*
                         * Keep both divisors and the frame 6 test together when changing travel
                         * speed.
                         */
                        motion->stepX = (segmentEndX - segmentStartX) / 6.0f;
                        motion->stepY = (segmentEndY - segmentStartY) / 6.0f;
                    }
                    phaseMap->radiusScale++;
                    break;
                case 3:
                    /*
                     * Movement consumes the entry prompt latch, even before the first
                     * segment finishes.
                     */
                    D_80197AF8->fieldE6 = 0;
                    D_80196AA5 = 0;
                    D_80197AF8->fieldE3 += 1;
                    {
                        float delta;
                        float frame;

                        frame = D_80197AF8->fieldE3;
                        delta = route_displacement(D_80197AF8->stepX, frame);
                        D_80197AF8->referenceX =
                            (s32)(D_80197AF8->pathX[D_80197AF8->fieldE4 - 1] + delta);
                        delta = route_displacement(D_80197AF8->stepY, frame);
                        D_80197AF8->referenceY =
                            (s32)(D_80197AF8->pathY[D_80197AF8->fieldE4 - 1] + delta);
                    }
                    if (D_80197AF8->fieldE3 != 6) {
                        return result;
                    }
                    /*
                     * Request one calendar day and run the daily entry before testing for
                     * another point. With k intermediate points, a complete edge makes k +
                     * 1 such calls to each routine over 6 * (k + 1) motion updates. The
                     * story call still runs if the calendar stops at its terminal date.
                     */
                    calendar_increment_day(&g_calendar_date);
                    story_event_run_entry_with_saved_context(0x43, 3);
                    if (D_80197AF8->pathX[D_80197AF8->fieldE4 + 1] != 0) {
                        D_80197AF8->radiusScale -= 1;
                        break;
                    }
                    /*
                     * A further node restarts edge setup. Only edge boundaries request
                     * sound 0x18.
                     */
                    if (D_80197AF8->route[D_80197AF8->fieldE2 + 2] != 0) {
                        func_0007d064(0x18);
                        D_80197AF8->fieldE2 += 1;
                        D_80197AF8->radiusScale = 1;
                        break;
                    }
                    func_0007d064(0x18);
                    phaseMap = D_80197AF8;
                    phaseMap->radiusScale++;
                    break;
                case 4: {
                    s16 nodeY;
                    Loader79730State *state = D_80197AF8;
                    /*
                     * Snap to the highlighted destination and restore free navigation
                     * unless a script requests an exit.
                     */
                    oneBasedNode = (u8)state->pathIndex + 1;
                    ROUTE_MODE = oneBasedNode;
                    state->referenceX = D_801A7510[(u8)oneBasedNode - 1].x;
                    nodeY = D_801A7510[ROUTE_MODE - 1].y;
                    state->phase = 3;
                    state->referenceY = nodeY;
                    story_event_set_context_halfword_08(-1);
                }
                    /*
                     * These are two separate calls with mask 1. Either can select result
                     * 10. The second also controls the selector high bit and the copy into
                     * D_8018F481.
                     */
                    if (func_0004813C(1) != 0) {
                        D_80197AF8->result = 0xA;
                        D_80197AF8->phase = 0x63;
                    }
                    if (func_0004813C(1) == 0) {
                        break;
                    }
                    if (D_801936A7[0] == 0xFF) {
                        D_801936A7[0] = 0;
                        D_8018F481 = 0;
                    }
                    D_8018F481 = D_801936A7[0];
                    ROUTE_MODE |= 0x80;
                    D_80197AF8->result = 0xA;
                    D_80197AF8->phase = 0x63;
                    break;
                default:
                    break;
            }
            break;
        /* === Held map scrolling === */
        case 0x9:
            if (D_800E9BE4 & 2) {
                /*
                 * Pan four pixels per update within the normal map bounds. This mode leaves
                 * travel and the calendar alone.
                 */
                if (D_800E9BE4 & 0x200) {
                    mapLeft = D_80197AF8->x - 4;
                    D_80197AF8->x = mapLeft & ((s32)~mapLeft >> 0x1F);
                } else if (D_800E9BE4 & 0x100) {
                    mapRight = D_80197AF8->x + 4;
                    boundedRight = 0x100;
                    if (mapRight < 0x101) {
                        boundedRight = mapRight;
                    }
                    D_80197AF8->x = boundedRight;
                }
                if (D_800E9BE4 & 0x800) {
                    mapUp = D_80197AF8->y - 4;
                    D_80197AF8->y = mapUp & ((s32)~mapUp >> 0x1F);
                } else if (D_800E9BE4 & 0x400) {
                    mapDown = D_80197AF8->y + 4;
                    boundedBottom = 0x7C;
                    if (mapDown < 0x7D) {
                        boundedBottom = mapDown;
                    }
                    D_80197AF8->y = boundedBottom;
                }
            } else {
                D_80197AF8->alphaStep = -0x10;
                D_80197AF8->phase = 3;
            }
            /*
             * Move one eighth of the remaining distance to (160,120), including on release.
             * Adding seven before shifting negative deltas rounds toward zero.
             */
            originalCursorX = D_80197AF8->offsetX;
            centerDeltaX = 0xA0 - originalCursorX;
            centerDeltaY = 0x78 - D_80197AF8->offsetY;
            if (centerDeltaX < 0) {
                centerDeltaX += 7;
            }
            D_80197AF8->offsetX = originalCursorX + (centerDeltaX >> 3);
            if (centerDeltaY < 0) {
                centerDeltaY += 7;
            }
            D_80197AF8->offsetY = (u16)D_80197AF8->offsetY + (centerDeltaY >> 3);
            break;
        /* === Live options === */
        case 0xA:
            skipped = 0;
            optionIndex = 0;
            if (D_80197AF8->cursor >= 0) {
                listRow = D_801A76B8;
                do {
                    skipped += !listRow[optionIndex].enabled;
                    optionIndex++;
                } while (optionIndex <= D_80197AF8->cursor);
            }
            /*
             * Add disabled entries through the cursor to get the physical row. Reset can
             * produce index 13 even though the header declares just 13 descriptors. Check
             * the terminal selection separately when adding options.
             */
            optionRowIndex = D_80197AF8->cursor + skipped;
            previousOption = D_80197AF8->cursor;
            optionRow = &D_801A76B8[optionRowIndex];
            previousValue = optionRow->saved;
            optionInput = world_map_update_list_selection((LoaderSelection *)&D_80197AF8->cursor) & 0xFFFF;
            switch (optionInput) {
                case 1:
                    if (!(optionRow->flags & 0x80)) {
                        optionSound = 0;
                        if (D_80197AF8->cursor != D_80197AF8->totalRows) {
                            goto playOptionSound;
                        }
                    }
                    optionSound = 0x1B;
                playOptionSound:
                    func_0007d064(optionSound);
                    /*
                     * Confirm cycles even a slider. On the last selection it restores all defaults
                     * instead.
                     */
                    if (D_80197AF8->cursor == D_80197AF8->totalRows) {
                        func_0007cb38();
                    } else {
                        optionRow->saved =
                            optionRow->saved + 1 > optionRow->last ? optionRow->first : optionRow->saved + 1;
                    }
                    break;
                case 2:
                    /*
                     * Cancel closes both panels and retains changes already written to the live
                     * fields.
                     */
                    func_00052284(panel_find_by_id(0x400U));
                    func_00052284(panel_find_by_id(5U));
                    D_80197AF8->phase = 3;
                    break;
                default:
                    if (previousOption != D_80197AF8->cursor) {
                        skipped = 0;
                        optionIndex = 0;
                        if (D_80197AF8->cursor >= 0) {
                            listRow = D_801A76B8;
                            do {
                                skipped += !listRow[optionIndex].enabled;
                                optionIndex++;
                            } while (optionIndex <= D_80197AF8->cursor);
                        }
                        skippedRows = skipped;
                        /*
                         * Moving the cursor refreshes the value and help key, but the write switch
                         * below still uses the index captured before input.
                         */
                        optionRow = &D_801A76B8[D_80197AF8->cursor + skippedRows];
                        previousValue = optionRow->saved;
                        world_map_set_option_help(optionRow->pad0D[0] | 0x5C000);
                    }
                    if (D_80197AF8->cursor != D_80197AF8->totalRows) {
                        /*
                         * Left and right wrap ordinary values. Sliders marked by bit 7 stop at their
                         * endpoints.
                         */
                        if (!(optionRow->flags & 0x80)) {
                            if (D_800C4B28 & 0x200) {
                                if (optionRow->saved > optionRow->first)
                                    optionRow->saved--;
                                else
                                    optionRow->saved = optionRow->last;
                            } else if (D_800C4B28 & 0x100) {
                                if (optionRow->saved < optionRow->last)
                                    optionRow->saved++;
                                else
                                    optionRow->saved = optionRow->first;
                            }
                        } else {
                            if (D_800C4B28 & 0x200) {
                                if (optionRow->saved > optionRow->first)
                                    optionRow->saved--;
                            } else if (D_800C4B28 & 0x100) {
                                if (optionRow->saved < optionRow->last)
                                    optionRow->saved++;
                            }
                        }
                        if (optionRow->saved == previousValue) {
                            return result;
                        }
                        if (optionRow->flags & 0x80)
                            func_0007d064(27);
                        else
                            func_0007d064(0);
                    }
            }
            if (optionRow->saved == previousValue) {
                break;
            }
            /*
             * Row 0 uses a table for edits. Row 1 reverses the selection in steps of 128
             * from a base of 0x100. Subsequent rows copy bytes.
             */
            switch (optionRowIndex) {
                case 0:
                    D_800E9C0A.h2 = D_801A69BC[optionRow->saved];
                    break;
                case 1:
                    D_800E9C0A.h0 = ((4 - optionRow->saved) << 7) + 0x100;
                    break;
                case 2:
                    D_800E9C0A.b6 = optionRow->saved;
                    break;
                case 3:
                    D_800E9C0A.b4 = optionRow->saved;
                    break;
                case 4:
                    D_800E9C0A.b9 = optionRow->saved;
                    break;
                case 5:
                    D_800E9C0A.bA = optionRow->saved;
                    break;
                case 6:
                    D_800E9C0A.bB = optionRow->saved;
                    break;
                case 7:
                    D_800E9C0A.bC = optionRow->saved;
                    break;
                case 8:
                    D_800E9C0A.b5 = optionRow->saved;
                    break;
                case 9:
                    D_800E9C0A.b8 = optionRow->saved;
                    break;
                case 10:
                    D_800E9C0A.bD = optionRow->saved;
                    break;
                case 11:
                    D_800E9C0A.bE = optionRow->saved;
                    break;
                case 12:
                    savedOption = optionRow->saved;
                    D_800E9C0A.b7 = savedOption;
                    func_0003FE5C(savedOption == 0);
                    break;
                default:
                    return result;
            }
            return result;
        /* === Paid squad selection and confirmation === */
        case 0xB:
            nextSquadPhase = (u16)D_80197AF8->phase + 1;
            D_80197AF8->phase = nextSquadPhase;
            /*
             * Option b6 adds message 0x17083 before selection. Otherwise wait only for
             * panel motion.
             */
            if (D_800E9C0A.b6 != 0) {
                world_map_open_wide_message_panel(0x17083, 0U);
                D_80197AF8->history[D_80197AF8->depth].phase = D_80197AF8->phase;
                D_80197AF8->phase = 0x50;
                D_80197AF8->depth++;
                break;
            }
            D_80197AF8->history[D_80197AF8->depth].phase = nextSquadPhase;
            D_80197AF8->phase = 0x51;
            D_80197AF8->depth++;
            break;
        case 0xC:
            squadInput = world_map_update_list_selection((LoaderSelection *)&D_80197AF8->field31A) & 0xFFFF;
            switch (squadInput) {
                case 1:
                    squadIndex = D_80197AF8->squads[D_80197AF8->field31A].squad;
                    selectedRegion = (ROUTE_MODE & 63) - 1;
                    /*
                     * Slot zero supplies the leader. Zero leader HP blocks confirmation even if
                     * other members contributed to the price.
                     */
                    memberIndex = g_squad_records[squadIndex].members[0];
                    squadMember = &g_player_character_records[memberIndex];
                    if (squadMember->record.hp == 0) {
                        world_map_open_message_with_sound(0x46050, 0U);
                        D_80197AF8->history[D_80197AF8->depth].phase = (s16)(u16)D_80197AF8->phase;
                        D_80197AF8->phase = 0x50;
                        D_80197AF8->depth = (u16)D_80197AF8->depth + 1;
                    } else {
                        func_0007d064(6);
                        /*
                         * Only rotation 4 with leader class 0x51 through 0x53 can mark an alternate
                         * opponent.
                         */
                        if (D_80196AA6 == 4 && (u32)(squadMember->record.primary_class_id - 0x51) < 3U) {
                            regionValues = &D_801A7AE0[selectedRegion][5].value;
                            regionValue = *regionValues;
                            /*
                             * Require at least 1000 and use the remainder to select a four entry group. The
                             * leader's element picks the tested value inside that group.
                             */
                            if (regionValue != 0) {
                                if (regionValue >= 0x3E8 &&
                                    event_flag_test(
                                        (s16)(D_801A69A4[((regionValue % 1000) * 4) + squadMember->record.element - 1] -
                                              0x1D8)) == 0) {
                                    /*
                                     * This flag can be set before consent. The purchase path rebuilds the
                                     * descriptor flags.
                                     */
                                    g_battle_clash_descriptor.flags |= 0x80;
                                }
                            }
                        }
                        /* Expose the cached price for the prompt. No goth changes hands at selection. */
                        D_801939DC[0] = D_80197AF8->squads[D_80197AF8->field31A].value;
                        D_80197AF8->radiusScale = 0;
                        D_80197AF8->phase = (u16)D_80197AF8->phase + 1;
                    }
                    break;
                case 2:
                    func_0007d064(8);
                    func_00052284(panel_find_by_id(0x400U));
                    func_00052284(panel_find_by_id(5U));
                    nextMenuPhase = 3;
                    D_80197AF8->phase = nextMenuPhase;
                    break;
            }
            world_map_build_formation_masks(0, &g_squad_records[D_80197AF8->squads[D_80197AF8->field31A].squad]);
            return result;
        case 0xD:
            squadStage = D_80197AF8->radiusScale;
            switch (squadStage) {
                case 0:
                    world_map_open_confirmation_panel(0x1000C, 0U);
                    phaseMap = D_80197AF8;
                    phaseMap->radiusScale++;
                    break;
                case 1:
                    /*
                     * A zero answer advances to the funds check. Declining returns to the list
                     * after the panel wait.
                     */
                    squadPromptResult = (s32)g_panel_list->fieldD4;
                    if (squadPromptResult == -1) {
                        break;
                    }
                    if (squadPromptResult == 0) {
                        D_80197AF8->radiusScale = squadStage + 1;
                    } else {
                        D_80197AF8->phase = (u16)D_80197AF8->phase - 1;
                    }
                    D_80197AF8->history[D_80197AF8->depth].phase = D_80197AF8->phase;
                    D_80197AF8->phase = 0x51;
                    D_80197AF8->depth++;
                    break;
                case 2:
                    offerIndex = D_80197AF8->field31A;
                    /*
                     * Unsigned comparison accepts exact funds. Failure leaves both the balance and
                     * rotation intact.
                     */
                    if ((u32)D_80197AF8->squads[offerIndex].value > (u32)g_player_goth[0]) {
                        world_map_open_message_with_sound(0x4604E, 0U);
                        D_80197AF8->phase = 0xC;
                        D_80197AF8->history[D_80197AF8->depth].phase = 0xC;
                        D_80197AF8->phase = 0x50;
                        D_80197AF8->depth++;
                        break;
                    }
                    {
                        s32 squadOffset, value, member;
                        itemSlot = D_80196AA6;
                        offeredSquad = D_80197AF8->squads[offerIndex].squad;
                        /*
                         * Start with flag 8 and the chosen player squad on side zero. The first member
                         * byte is at offset 2 of each 25 byte squad.
                         */
                        g_battle_clash_descriptor.flags = 8;
                        g_battle_side1_source.squad_index = 0;
                        g_battle_side0_source.squad_index = offeredSquad;
                        squadOffset = (u8)offeredSquad * 25;
                        offerRegion = (ROUTE_MODE & 63) - 1;
                        value = D_801A7AE0[offerRegion][itemSlot].value;
                        member = ((u8 *)g_squad_records)[squadOffset + 2];
                        /*
                         * Ordinary regional template numbers are one based. The downstream index starts
                         * at zero.
                         */
                        itemIndex = value - 1;
                        offeredMember = &g_player_character_records[member];
                    }
                    /*
                     * Repeat the alternate opponent test after confirmation. This lookup uses the
                     * leader's element while the price gate in func_0007cdd4 uses the raw regional
                     * halfword.
                     */
                    if (itemSlot == 4 && (u32)(offeredMember->record.primary_class_id - 0x51) < 3U) {
                        offerValues = &D_801A7AE0[offerRegion][5].value;
                        offeredItem = *offerValues;
                        if (offeredItem != 0) {
                            if (offeredItem >= 0x3E8) {
                                offeredItem = D_801A69A4[((offeredItem % 1000) * 4) + offeredMember->record.element - 1];
                                if (event_flag_test((s16)(offeredItem - 0x1D8)) == 0) {
                                    /* The alternate uses the mapped template and takes field3 from slot 5. */
                                    itemSlot = 5;
                                    itemIndex = offeredItem - 1;
                                    g_battle_clash_descriptor.flags |= 0x80;
                                }
                            }
                        }
                    }
                    /*
                     * Split the template index high byte first. Debit once and advance the normal
                     * rotation through slots 0 to 4 even when slot 5 supplied the alternate.
                     */
                    D_80193670 = (u8)(itemIndex >> 8);
                    g_player_goth[0] -= D_80197AF8->squads[D_80197AF8->field31A].value;
                    D_80196AA6 = (D_80196AA6 + 1) % 5;
                    D_80193671[0] = itemIndex;
                    D_80193672 = D_801A7AE0[offerRegion][itemSlot].field3;
                    story_event_free_programs();
                    /*
                     * Select 0x44 and request mask 8 before handing result 11 to the exit sequence.
                     */
                    D_801936A8 = 0x44;
                    story_event_reload_programs();
                    func_0004813C(8);
                    D_80197AF8->result = 0xB;
                    D_80197AF8->phase = 0x62;
                    break;
                default:
                    return result;
            }
            break;
        /* === Node centering and scripted path animation === */
        case 0x14:
            /*
             * Result 10 first pans toward the physical node less (128,62). Compute the
             * fixed increments once for 16 movement updates.
             */
            targetX = D_801A7510[(ROUTE_MODE & 0x3F) - 1].x - 0x80;
            D_80197AF8->dx = (float)(D_80197AF8->x - targetX) / 16.0f;
            targetY = D_801A7510[(ROUTE_MODE & 0x3F) - 1].y - 0x3E;
            D_80197AF8->dy = (float)(D_80197AF8->y - targetY) / 16.0f;
            D_80197AF8->pathIndex = (ROUTE_MODE & 0x3F) - 1;
            D_80197AF8->radiusScale = 0;
            D_80197AF8->phase = (u16)D_80197AF8->phase + 1;
            break;
        case 0x15:
            animationFrame = (u16)D_80197AF8->radiusScale;
            D_80197AF8->radiusScale = animationFrame + 1;
            if ((s16)animationFrame < 0x10) {
                {
                    Loader79730State *map, *cursorMap;
                    s32 negative;
                    s32 nx, x, y, originX, originY, dx, dy, index;
                    s16 cursorX, cursorY;
                    map = D_80197AF8;
                    x = (s32)(map->x - map->dx);
                    y = (s32)(map->y - map->dy);
                    if (x < 0)
                        x = 0;
                    else if (x >= 256)
                        x = 256;
                    if (y < 0)
                        y = 0;
                    else if (y >= 124)
                        y = 124;
                    map = *(Loader79730State *const *)&D_80197AF8;
                    map->x = x;
                    map->y = y;
                    index = (ROUTE_MODE & 63) - 1;
                    nx = D_801A7510[index].x;
                    originX = map->x - 32;
                    cursorX = map->offsetX;
                    dx = nx - originX - cursorX;
                    originY = y - 32;
                    cursorY = map->offsetY;
                    dy = D_801A7510[index].y - originY - cursorY;
                    /*
                     * Move a quarter of the remaining screen error toward the node,
                     * truncating toward zero.
                     */
                    if (dx < 0)
                        dx += 3;
                    negative = dy < 0;
                    y = dy;
                    cursorMap = D_80197AF8;
                    map->offsetX = cursorX + (dx >> 2);
                    if (negative) {
                        y = 3;
                        y += dy;
                    }
                    cursorMap->offsetY += y >> 2;
                }
                break;
            }
            previousDepth = (u16)D_80197AF8->depth;
            D_80197AF8->radiusScale = 0;
            poppedDepth = previousDepth - 1;
            D_80197AF8->depth = poppedDepth;
            D_80197AF8->phase = D_80197AF8->history[poppedDepth].phase;
            break;
        case 0x1E:
            state = D_80197AF8;
            pathStage = state->radiusScale;
            if (pathStage != 0) {
                stepChanged = 0;
                if (pathStage != 1) {
                    return result;
                }
            } else {
                /*
                 * A negative result ends the stream. Zero waits and reads again. A positive
                 * result schedules a seven slot reveal or hide after the wait.
                 */
                pathResult = world_map_read_path_command();
                if (pathResult < 0) {
                    goto restorePanelPhase;
                }
                if (pathResult == 0) {
                    D_80197AF8->timer = 5;
                    D_80197AF8->history[D_80197AF8->depth].phase = D_80197AF8->phase;
                    D_80197AF8->phase = 0x4C;
                    D_80197AF8->depth++;
                    break;
                }
                D_80197AF8->timer = 5;
                D_80197AF8->radiusScale = (u16)D_80197AF8->radiusScale + 1;
                D_80197AF8->history[D_80197AF8->depth].phase = D_80197AF8->phase;
                D_80197AF8->phase = 0x4C;
                D_80197AF8->depth++;
                break;
            }
            path = &state->path;
            /*
             * Advance toward slot 0 in reverse or 6 forward. world_map_draw_paths can also
             * advance step across empty point slots.
             */
            if (state->path.reverse) {
                routeIndex = state->path.step;
                if (routeIndex != 0) {
                    state->path.step--;
                    stepChanged = 1;
                }
            } else {
                routeIndex = state->path.step;
                if (routeIndex < 6) {
                    state->path.step++;
                    stepChanged = 1;
                }
            }
            if (stepChanged & 0xFF) {
                func_0007d064(0x2D8);
                path->active = 1;
                D_80197AF8->timer = 5;
                D_80197AF8->history[D_80197AF8->depth].phase = D_80197AF8->phase;
                D_80197AF8->phase = 0x4C;
                D_80197AF8->depth++;
                break;
            }
            /*
             * Commit the visibility bit only when no further step remains. Resume command
             * parsing at substage zero.
             */
            world_map_write_path_visibility((u8)path->pair, path->visible);
            path->active = 0;
            path->pair = 0;
            D_80197AF8->radiusScale -= 1;
            break;
        /* === Scripted command response and shared waits === */
        case 0x28:
            /*
             * Command 6 returns result 9 for answer zero. Other completed answers restore
             * navigation after the panel wait.
             */
            pathPromptResult = (s32)g_panel_list->fieldD4;
            if (pathPromptResult == -1) {
                break;
            }
            if (pathPromptResult == 0) {
                D_80197AF8->result = 9;
                D_80197AF8->phase = 0x63;
                break;
            }
            story_event_free_programs();
            story_event_reset_context();
            story_event_reload_programs();
            D_80197AF8->depth--;
            D_80197AF8->phase = D_80197AF8->history[D_80197AF8->depth].phase;
            D_80197AF8->field50 = 1;
            D_80197AF8->history[D_80197AF8->depth].phase = D_80197AF8->phase;
            D_80197AF8->phase = 0x51;
            D_80197AF8->depth++;
            break;
        case 0x4C:
            /* The draw routine func_0007FFAC decrements this timer. */
            if (D_80197AF8->timer != 0) {
                return result;
            }
            previousDepth = (u16)D_80197AF8->depth;
            poppedDepth = previousDepth - 1;
            D_80197AF8->depth = poppedDepth;
            D_80197AF8->phase = D_80197AF8->history[poppedDepth].phase;
            break;
        case 0x4D:
            /* The entry fade releases the stacked phase on update 21. */
            fadeFrame = (u16)D_80197AF8->radiusScale + 1;
            D_80197AF8->radiusScale = fadeFrame;
            if (fadeFrame != 0x15) {
                return result;
            }
            D_80197AF8->fade = 0;
            priorPanelDepth = (u16)D_80197AF8->depth;
            D_80197AF8->radiusScale = 0;
            panelDepth = priorPanelDepth - 1;
            D_80197AF8->depth = panelDepth;
            D_80197AF8->phase = D_80197AF8->history[panelDepth].phase;
            goto returnResult;
        case 0x4E:
            /*
             * Prompt 0x10002 sets the high bit on acceptance. Declining clears both bytes
             * below and pops the saved phase.
             */
            panelAnswer = (s32)g_panel_list->fieldD4;
            if (panelAnswer == -1) {
                break;
            }
            if (panelAnswer == 0) {
                ROUTE_MODE |= 0x80;
                D_80197AF8->result = 0xA;
                D_80197AF8->phase = 0x63;
                break;
            }
            D_801936A7[0] = 0;
            D_801936AA[0] = 0;
            restoreDepth = (u16)D_80197AF8->depth - 1;
            D_80197AF8->depth = restoreDepth;
            D_80197AF8->phase = (s16)(u16)D_80197AF8->history[restoreDepth].phase;
            break;
        case 0x50:
            /*
             * Phase 0x50 waits for panel 0x100 to disappear. Phase 0x51 checks the tail
             * panel's low field28 halfword instead.
             */
            panelStatus = panel_find_by_id(0x100U);
            goto checkPanelStatus;
        case 0x51:
            currentPanel = panel_list_get_tail();
            if (currentPanel == NULL) {
                goto restorePanelPhase;
            }
            panelStatus = (void *)(u32)(u16)currentPanel->field28;
        checkPanelStatus:
            if (panelStatus != NULL) {
                return result;
            }
        restorePanelPhase:
            priorPanelDepth = (u16)D_80197AF8->depth;
            panelDepth = priorPanelDepth - 1;
            D_80197AF8->depth = panelDepth;
            D_80197AF8->phase = D_80197AF8->history[panelDepth].phase;
            goto returnResult;
        /* === Exit and release === */
        case 0x62:
            D_80197AF8->phase++;
            break;
        case 0x63:
            if (D_80197AF8->result != 2) {
                func_0003fd74(g_bgm_sound_channel, 0x3C);
            }
            panel_destroy_all();
            D_80197AF8->radiusScale = 0;
            /*
             * Only result 10 takes the centering pass, captures afterward and blends rings.
             * Other results capture immediately.
             */
            if (D_80197AF8->result == 0xA) {
                func_0007d064(0x285);
                D_80197AF8->history[D_80197AF8->depth].phase = ++D_80197AF8->phase;
                D_80197AF8->phase = 0x14;
                D_80197AF8->depth++;
                break;
            }
            D_80197AF8->buffer3C = world_map_copy_exit_frame();
            D_80197AF8->phase = 0x66;
            break;
        case 0x64:
            D_80197AF8->buffer3C = world_map_copy_exit_frame();
            D_80197AF8->phase = (u16)D_80197AF8->phase + 1;
            break;
        case 0x65:
            D_80197AF8->fade = 1;
            world_map_blend_exit_rings(0xA0, 0x78);
            goto advanceExitFade;
        case 0x66:
            D_80197AF8->fade = 1;
        advanceExitFade:
            /*
             * Both fade paths reach teardown after 21 increments. Return the saved result
             * on the following update.
             */
            finalFrame = (u16)D_80197AF8->radiusScale + 1;
            D_80197AF8->radiusScale = finalFrame;
            if (finalFrame < 0x15) {
                return result;
            }
            D_80197AF8->phase = 0x6E;
            break;
        case 0x6E:
            result = D_80197AF8->result;
            func_00079d18();
        default:
            break;
    }
    return result;
returnResult:
    return result;
}

/*
 * Load thirteen editable settings from D_800E9C0A. Map h2 values 0x100 and 0x200 to
 * selections 0 and 1 and all other values to 2. Refresh the switch controlled by b7.
 */
static void func_0007ca04(void) {
    LoaderOption *option = D_801A76B8;
    if (D_800E9C0A.h2 == 0x100) {
        D_801A76B8[0].saved = 0;
    } else if (D_800E9C0A.h2 == 0x200) {
        D_801A76B8[0].saved = 1;
    } else {
        D_801A76B8[0].saved = 2;
    }
    /* Invert the step of 128 used by the row 1 writer. */
    (++option)->saved = 4 - (D_800E9C0A.h0 - 0x100) / 128;
    (++option)->saved = D_800E9C0A.b6;
    (++option)->saved = D_800E9C0A.b4;
    (++option)->saved = D_800E9C0A.b9;
    (++option)->saved = D_800E9C0A.bA;
    (++option)->saved = D_800E9C0A.bB;
    (++option)->saved = D_800E9C0A.bC;
    (++option)->saved = D_800E9C0A.b5;
    (++option)->saved = D_800E9C0A.b8;
    (++option)->saved = D_800E9C0A.bD;
    (++option)->saved = D_800E9C0A.bE;
    option[1].saved = D_800E9C0A.b7;
    func_0003FE5C(D_800E9C0A.b7 == 0);
}

/*
 * Copy each descriptor's default value into saved, update the live settings and call the
 * same b7 switch used for edits.
 */
static void func_0007cb38(void) {
    s32 index;
    LoaderOption *option = D_801A76B8;
    for (index = 0; index < 13; index++) {
        option[index].saved = option[index].value;
    }
    /* Reset computes h2 directly with a reversed scale. Individual edits use D_801A69BC. */
    D_800E9C0A.h2 = ((2 - D_801A76B8[0].saved) * 256) + 0x100;
    D_800E9C0A.h0 = ((4 - D_801A76B8[1].saved) * 128) + 0x100;
    D_800E9C0A.b6 = D_801A76B8[2].saved;
    D_800E9C0A.b4 = D_801A76B8[3].saved;
    D_800E9C0A.b9 = D_801A76B8[4].saved;
    D_800E9C0A.bA = D_801A76B8[5].saved;
    D_800E9C0A.bB = D_801A76B8[6].saved;
    D_800E9C0A.bC = D_801A76B8[7].saved;
    D_800E9C0A.b5 = D_801A76B8[8].saved;
    D_800E9C0A.b8 = D_801A76B8[9].saved;
    D_800E9C0A.bD = D_801A76B8[10].saved;
    D_800E9C0A.bE = D_801A76B8[11].saved;
    D_800E9C0A.b7 = D_801A76B8[12].saved;
    func_0003FE5C(D_801A76B8[12].saved == 0);
}

/* === Node selection and regional battle prices === */

/*
 * Return the nearest eligible physical index strictly within 18 pixels of the cursor, or
 * negative one. Equal distances retain the earlier row. Markers and label remaps do not
 * enter this test.
 */
static s16 func_0007cc68(void)
{
    float nearest = 9999.0f;
    s16 selected = -1;
    s32 index;

    for (index = 0; index < 40; index++) {
        if (D_801A7510[index].x && (u8)world_map_get_node_kind((u8)(index + 1))) {
            /*
             * Screen point equals physical point plus 32 minus the map scroll on each axis.
             */
            s32 originX = D_80197AF8->x - 32;
            s32 pointX = D_801A7510[index].x;
            float dx = pointX - originX - D_80197AF8->offsetX;
            s32 originY = D_80197AF8->y - 32;
            s32 pointY = D_801A7510[index].y;
            float dy = pointY - originY - D_80197AF8->offsetY;
            float distance = __builtin_sqrtf(dx * dx + dy * dy);

            if ((distance < 18.0f) & (distance < nearest)) {
                selected = index;
                nearest = distance;
            }
        }
    }
    return selected;
}

/*
 * Build a five row window over eligible squads in army order. Cache each price from the
 * highest level L among living player characters and the regional factor F. Soldiers, empty
 * slots and characters at zero HP contribute nothing.
 */
static void func_0007cdd4(void)
{
    s32 order, i, level, score;
    CharacterRecord56 *characters;
    s32 table = (D_80196A9A & 63) - 1;
    D_80197AF8->squadCount = 0;
    D_80197AF8->field31E = 5;
    D_80197AF8->field31A = D_80197AF8->field31C = 0;
    order = 0;
    characters = g_player_character_records;
    for (; order < 30; order++) {
        int selected = -1;
        u8 id;
        SquadRecord *squad;
        s32 variant, factor;
        /*
         * Use the first squad with this order value. Missing orders leave no gap in the
         * list.
         */
        for (i = 0; i < 30; i++) {
            if (g_army_squad_order[i] == order) { selected = i; break; }
        }
        if (selected < 0) continue;
        id = selected;
        if (id >= 30) continue;
        squad = &g_squad_records[id];
        /* Require bit 0 set and bit 7 clear. Ignore the other flag bits. */
        if ((squad->flags & 0x81) != 1) continue;
        D_80197AF8->squads[D_80197AF8->squadCount].squad = id;
        {
            CharacterRecord *leader = (CharacterRecord *)((u32)(squad->members[0] * sizeof(*characters)) + (u32)characters);
            variant = D_80196AA6;
            /*
             * The fifth price may use variant 5 for these leader classes. Test the raw
             * nonzero regional value minus 0x1D8 here, without the opponent's 1000
             * threshold or element lookup.
             */
            if (variant == 4 && (u32)(leader->primary_class_id - 0x51) < 3 &&
                D_801A7AE0[table][5].value && !event_flag_test(D_801A7AE0[table][5].value - 0x1D8)) {
                variant = 5;
            }
        }
        /* A squad without a qualifying member retains level zero. */
        level = 0;
        for (i = 0; i < 5; i++) {
            u8 member = squad->members[i];
            CharacterRecord *character;
            s32 memberLevel;
            if (!member) continue;
            if ((u32)(u8)member >= 100u) continue;
            character = (CharacterRecord *)((u32)(member * sizeof(*characters)) + (u32)characters);
            if (!character->hp) continue;
            memberLevel = character->level;
            if (level < memberLevel) level = memberLevel;
        }
        {
            factor = D_801A7AE0[table][variant].field2;
        }
        /*
         * The multipliers of F at levels 20, 21, 40 and 41 are 40, 41, 60 and 63
         * respectively.
         */
        if (level < 21) score = level * factor * 2;
        else if (level < 41) score = (level + 20) * factor;
        else score = (level - 20) * factor * 3;
        D_80197AF8->squads[D_80197AF8->squadCount].value = score;
        D_80197AF8->squadCount++;
    }
    D_80197AF8->lastSquad = D_80197AF8->squadCount ? D_80197AF8->squadCount - 1 : 0;
}

/* === Menu sound and list input === */

/* Send request zero to D_800EB290 and all other requests to D_800EB240. */
static void func_0007d064(s32 request)
{
    if (request == 0) {
        func_0003fb94(&D_800EB290, 0);
    } else {
        func_0003fb94(&D_800EB240, request);
    }
}

/*
 * Update a vertical selection and its first visible row without wrapping. In priority order
 * return 3 for help, 1 for confirm, 2 for cancel or 0 for movement and idle. last is
 * inclusive.
 */
s32 world_map_update_list_selection(LoaderSelection *list)
{
    u32 previous = (u16)list->selection;
    u16 next;
    s32 action = 0;

    if (D_800E8100 & 0x1000) {
        action = 3;
    } else if (D_800E8100 & 0x8000) {
        action = 1;
    } else if (D_800E8100 & 0x4000) {
        func_0003fb94(&D_800EB240, 1);
        action = 2;
    } else if (D_800E8700 & 0x800) {
        next = previous ? previous - 1 : 0;
        list->selection = next;
    } else if (D_800E8700 & 0x400) {
        next = ((s16)previous < list->last) + previous;
        list->selection = next;
    }

    /* Scroll by one row at the bottom. Only an actual selection change plays sound 2. */
    if (list->selection < list->first && list->selection >= 0) {
        list->first = list->selection;
    } else if (list->selection >= list->first + list->visible) {
        list->first++;
    }
    if (list->selection != (s16)previous) {
        func_0003fb94(&D_800EB240, 2);
    }
    return action;
}
