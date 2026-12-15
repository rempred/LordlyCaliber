/*
 * Scenario results, reward counters and changes to fallen characters.
 * func_001390F0 supplies the item code D_8021C740, Goth target D_8021C744 and
 * soldier target D_8021C748. It applies the grants and caps there. The counters here
 * animate the targets, so the soldier display can exceed the space left in the pool.
 *
 * D_8021C9D4 is the results clock and D_8021C960 is its deadline. Panel 0 holds the
 * banner and panel 1 the rewards. Stage 0x36 skips the reward panel and
 * transformation scan but still runs undead recovery.
 *
 * For class changes, keep the preparation count and scan predicates aligned. Adjust
 * the Angel Knight requirements and Zombie roll below together with the equipment
 * and class writes in the commit phase. The display effects and class
 * rolls both call rand().
 */

#include "common/bcopy.h"
#include "game/stage_map_camera_pointer.h"
#include "common/matrix_float.h"
#include "game/army_records.h"
#include "game/boot_display_frame_buffers.h"
#include "game/character_equipment_preview.h"
#include "game/character_record.h"
#include "game/class_sprite.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/indexed_record_lookup.h"
#include "game/map_unit.h"
#include "game/ovl09_draw.h"
#include "game/panel_constructor.h"
#include "game/scenario_1b_resources.h"
#include "game/scenario_1b_rewards.h"
#include "game/scenario_1b_scene.h"
#include "game/scenario_loader_draw.h"
#include "game/sound_channel_services.h"
#include "game/unit_record_lookup.h"

typedef float Matrix[4][4];

typedef struct {
    u8 v[17];
} Order1B2;

extern u8 D_8021C7CC;
extern const double D_8021C820;
extern const double D_8021C828;
extern const double D_8021C830;
extern const double D_8021C838;
extern u8 D_8021C7CD;
extern const double D_8021C860;
extern Panel *D_8021CA00[2];
extern u8 D_8018F481;
extern u8 D_8021C7F8;
extern u8 D_8021C9B0;
extern u8 D_8021C9D0;

s32 D_8021C964;
s32 D_8021C968;
s32 D_8021C96C;
s32 D_8021C970;
s32 D_8021C974;
s32 D_8021C978;
s32 D_8021C97C;
s32 D_8021C984;
u8 g_scenario_end_transform_timer;
u8 g_scenario_end_transform_phase;
u8 g_scenario_end_transform_eligible_count;
u8 g_scenario_end_transform_portrait_alpha;
u8 g_scenario_end_transform_is_angel_knight;
u8 *g_scenario_end_class_flags;
u8 D_8021C9D1;
u8 D_8021C9D2;
u8 D_8021C9D3;
s32 D_8021C9D4;
u8 D_8021C9DC;
u8 D_8021C9DD;
u8 D_8021C9DE;
ParticleNode *D_8021CB28;
Panel *g_scenario_end_transform_panel;

extern s32 D_8021C9D8;
extern s32 D_8021C960;
extern s32 D_8021C7D0[][2];
extern u16 *D_801F0CA0;
extern u16 *D_800C4BDC;
extern const double D_8021C868;
extern const double D_8021C870;
extern const double D_8021C878;
extern const double D_8021C880;
extern const double D_8021C888;
extern const double D_8021C890;
extern const double D_8021C898;
extern const double D_8021C8A0;
extern const double D_8021C8A8;
extern const double D_8021C8B0;
extern const double D_8021C8B8;
extern const double D_8021C8C0;
extern const double D_8021C8C8;
extern const double D_8021C8D0;
extern const double D_8021C8D8;
extern const double D_8021C8E0;
extern const double D_8021C8E8;
extern const double D_8021C8F0;
extern const double D_8021C8F8;
extern const double D_8021C900;
extern const double D_8021C908;
extern const double D_8021C910;
extern SoundChannel D_800EB1F0;
extern SoundChannel D_800EB240;
extern SoundChannel D_800EB290;
extern u16 D_800C4BE4;
extern u8 D_8021C790[][12];

extern const CombatDrawCommand D_801869C8[];

static CombatDrawCommand D_8021C230[13] = {
    { 0xE7000000, 0x00000000 },
    { 0xDE000000, (u32)D_801869C8 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200405 },
    { 0xE200001C, 0x00504240 },
    { 0xFCFFFFFF, 0xFFFE773B },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawVertex D_8021C298[9][5] = {
    {
        { 0, 0, 2, 0, 1024, 1024, { 255, 255, 255, 255 } },
        { 0, 1, 2, 0, 1024, 1024, { 180, 180, 0, 255 } },
        { -1, 0, 2, 0, 1024, 1024, { 180, 180, 0, 255 } },
        { 0, -1, 2, 0, 1024, 1024, { 180, 180, 0, 255 } },
        { 1, 0, 2, 0, 1024, 1024, { 180, 180, 0, 255 } },
    },
    {
        { 0, 0, 2, 0, 1024, 1024, { 255, 255, 255, 255 } },
        { 0, 1, 2, 0, 1024, 1024, { 200, 100, 0, 255 } },
        { -1, 0, 2, 0, 1024, 1024, { 200, 100, 0, 255 } },
        { 0, -1, 2, 0, 1024, 1024, { 200, 100, 0, 255 } },
        { 1, 0, 2, 0, 1024, 1024, { 200, 100, 0, 255 } },
    },
    {
        { 0, 0, 2, 0, 1024, 1024, { 255, 255, 255, 255 } },
        { 0, 1, 2, 0, 1024, 1024, { 180, 0, 0, 255 } },
        { -1, 0, 2, 0, 1024, 1024, { 180, 0, 0, 255 } },
        { 0, -1, 2, 0, 1024, 1024, { 180, 0, 0, 255 } },
        { 1, 0, 2, 0, 1024, 1024, { 180, 0, 0, 255 } },
    },
    {
        { 0, 0, 2, 0, 1024, 1024, { 255, 255, 255, 255 } },
        { 0, 1, 2, 0, 1024, 1024, { 200, 0, 100, 255 } },
        { -1, 0, 2, 0, 1024, 1024, { 200, 0, 100, 255 } },
        { 0, -1, 2, 0, 1024, 1024, { 200, 0, 100, 255 } },
        { 1, 0, 2, 0, 1024, 1024, { 200, 0, 100, 255 } },
    },
    {
        { 0, 0, 2, 0, 1024, 1024, { 255, 255, 255, 255 } },
        { 0, 1, 2, 0, 1024, 1024, { 0, 180, 0, 255 } },
        { -1, 0, 2, 0, 1024, 1024, { 0, 180, 0, 255 } },
        { 0, -1, 2, 0, 1024, 1024, { 0, 180, 0, 255 } },
        { 1, 0, 2, 0, 1024, 1024, { 0, 180, 0, 255 } },
    },
    {
        { 0, 0, 2, 0, 1024, 1024, { 255, 255, 255, 255 } },
        { 0, 1, 2, 0, 1024, 1024, { 50, 200, 50, 255 } },
        { -1, 0, 2, 0, 1024, 1024, { 50, 200, 50, 255 } },
        { 0, -1, 2, 0, 1024, 1024, { 50, 200, 50, 255 } },
        { 1, 0, 2, 0, 1024, 1024, { 50, 200, 50, 255 } },
    },
    {
        { 0, 0, 2, 0, 1024, 1024, { 255, 255, 255, 255 } },
        { 0, 1, 2, 0, 1024, 1024, { 0, 0, 180, 255 } },
        { -1, 0, 2, 0, 1024, 1024, { 0, 0, 180, 255 } },
        { 0, -1, 2, 0, 1024, 1024, { 0, 0, 180, 255 } },
        { 1, 0, 2, 0, 1024, 1024, { 0, 0, 180, 255 } },
    },
    {
        { 0, 0, 2, 0, 1024, 1024, { 255, 255, 255, 255 } },
        { 0, 1, 2, 0, 1024, 1024, { 0, 170, 170, 255 } },
        { -1, 0, 2, 0, 1024, 1024, { 0, 170, 170, 255 } },
        { 0, -1, 2, 0, 1024, 1024, { 0, 170, 170, 255 } },
        { 1, 0, 2, 0, 1024, 1024, { 0, 170, 170, 255 } },
    },
    {
        { 0, 0, 2, 0, 1024, 1024, { 255, 255, 255, 255 } },
        { 0, 1, 2, 0, 1024, 1024, { 180, 180, 180, 255 } },
        { -1, 0, 2, 0, 1024, 1024, { 180, 180, 180, 255 } },
        { 0, -1, 2, 0, 1024, 1024, { 180, 180, 180, 255 } },
        { 1, 0, 2, 0, 1024, 1024, { 180, 180, 180, 255 } },
    },
};

static CombatDrawCommand D_8021C568[4] = {
    { 0x06000204, 0x00000406 },
    { 0x06000608, 0x00000802 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawVertex sBurstVertices[17] = {
    { 0, 0, 0, 0, 1024, 1024, { 255, 255, 255, 255 } },
    { -3, 9, 0, 0, 1024, 1024, { 100, 100, 0, 255 } },
    { -9, 3, 0, 0, 1024, 1024, { 100, 100, 0, 255 } },
    { -9, -3, 0, 0, 1024, 1024, { 100, 100, 0, 255 } },
    { -3, -9, 0, 0, 1024, 1024, { 100, 100, 0, 255 } },
    { 3, -9, 0, 0, 1024, 1024, { 100, 100, 0, 255 } },
    { 9, -3, 0, 0, 1024, 1024, { 100, 100, 0, 255 } },
    { 9, 3, 0, 0, 1024, 1024, { 100, 100, 0, 255 } },
    { 3, 9, 0, 0, 1024, 1024, { 100, 100, 0, 255 } },
    { 0, 2, 1, 0, 1024, 1024, { 255, 255, 255, 255 } },
    { -2, 0, 1, 0, 1024, 1024, { 255, 255, 255, 255 } },
    { 0, -2, 1, 0, 1024, 1024, { 255, 255, 255, 255 } },
    { 2, 0, 1, 0, 1024, 1024, { 255, 255, 255, 255 } },
    { 0, 24, 1, 0, 1024, 1024, { 120, 120, 0, 255 } },
    { -24, 0, 1, 0, 1024, 1024, { 120, 120, 0, 255 } },
    { 0, -24, 1, 0, 1024, 1024, { 120, 120, 0, 255 } },
    { 24, 0, 1, 0, 1024, 1024, { 120, 120, 0, 255 } },
};

static CombatDrawCommand D_8021C698[9] = {
    { 0x01011022, (u32)sBurstVertices },
    { 0x06000204, 0x00000406 },
    { 0x06000608, 0x0000080A },
    { 0x06000A0C, 0x00000C0E },
    { 0x06000E10, 0x00001002 },
    { 0x0614181A, 0x00121C16 },
    { 0x06141E18, 0x00121620 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand D_8021C6E0[12] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3001001, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xFC119623, 0xFF2FFFFF },
    { 0xE200001C, 0x00504240 },
    { 0xE2001E01, 0x00000001 },
    { 0xE3001201, 0x00000000 },
    { 0xFA000000, 0xFFFFFFFF },
    { 0xDF000000, 0x00000000 },
};

u16 D_8021C740 = 0x8001;
s32 D_8021C744 = 5000;
ScenarioSoldierTarget D_8021C748 = { 5, { 0 } };
u8 D_8021C74C = 0;
u8 g_scenario_end_active = 0;

static float D_8021C750[] = {
    0.08f, 0.12f, 0.16f, 0.20f, 0.24f, 0.28f, 0.32f, 0.36f,
    0.40f, 0.44f, 0.48f, 0.52f, 0.56f, 0.58f, 0.59f, 0.60f,
};

extern const double D_8021C918;
extern const double D_8021C920;
extern Order1B2 D_8021C928;
extern u8 D_8018F550;
extern u8 D_8018F551;
extern u8 D_8018F552;
extern s32 D_8018F54C;
extern s32 D_8018F548;
extern u8 D_8018F553;
extern u8 D_8018F554;
extern u8 D_8018F555;
extern u8 D_8018F556;
extern s32 D_8021C980;
extern u8 D_8021C7F9;
extern u8 D_8021C7FA;
extern u8 *D_801F3614;
extern u8 D_80213648[];
extern const u16 D_80211558[];
extern s32 D_8021C994;
extern s32 D_8021C998;
extern s32 D_8021C99C;
extern s32 D_8021C9A0;
extern void *D_8021C9A4;
extern void *D_8021C9A8;
extern s32 D_8021C9AC;
extern char g_scenario_end_name_format[]; /* "%s" */
#include "game/stage_map_message_table.h"

void *resource_alloc(u32);
s32 rand(void);
float func_0002d3e0(float, float);
float func_00020bf0(float);
float sinf(float);
void func_00052284(Panel *);
void **scenario_end_load_soldier_sprite_sets(void);
void scenario_end_free_soldier_sprite_sets(u8 **);
void func_0015DF10(u32);
void *resource_free(void *);
void func_000225d0(void *, float, float, float, float, float, float, float);
void guTranslateF(Matrix, float, float, float);
void guScaleF(Matrix, float, float, float);
void guMtxCatF(Matrix, Matrix, Matrix);
void guMtxF2L(Matrix, void *);
void stage_map_load_palette_256(u32 palette);
s8 *equipment_get_name(s32);
void *resource_load_decompressed(unsigned int key);
void *boot_command_stream_dispatch(unsigned int resourceKey, ...);
void boot_command_stream_resource_node_dispatch(unsigned int, ...);
int sprintf(char *, const char *, ...);
u8 equipment_get_rank(s32);
int stage_squad_get_movement_type(u8 *);
u8 stage_legion_get_movement_type(u8 *);
u32 resource_read_header_size(u32);
void *resource_dma_read(void *, u32);
s32 map_unit_squad_has_item(void *, s32);

static void func_001B45CC(u8 *src);
static void func_001B5D48(void);
static void func_001B5EC4(void);

/* === Burst and soldier setup === */

/*
 * Append a ParticleNode with 56 parts. Its starting count is 24 and its travel timer
 * starts at 36 through 45, with eight more ticks for group 1.
 */
void scenario_end_spawn_particle_burst(void)
{
    ParticleNode *tail = 0;
    ParticleNode *node = D_8021CB28;
    u8 group, pair;
    s32 i;
    while (node) {
        tail = node;
        node = node->next;
    }
    node = resource_alloc(sizeof(*node));
    if (tail)
        tail->next = node;
    else
        D_8021CB28 = node;
    node->previous = tail;
    node->next = 0;
    node->active = 1;
    node->field01 = 0;
    node->field02 = 0;
    node->duration = rand() % 10 + 36;
    node->count = 24;
    group = rand() % 3;
    /* Only group 1 may repeat immediately. Advance a repeated 0 or 2 modulo three. */
    if ((group == D_8021C7CC) & (group != 1))
        group = group + 1 >= 3 ? 0 : group + 1;
    D_8021C7CC = group;
    if (group == 1)
        node->duration += 8;
    node->x = D_8021C830 - (rand() % 21) * D_8021C820 - group * D_8021C828;
    if (*((float *)D_8018F58C) < D_8021C838)
        node->y = 10.0f;
    else
        node->y = 3.0f;
    pair = rand() % 4;
    for (i = 0; i < 0x38; i++) {
        s32 first_low = pair * 2 + rand() % 2;
        s32 first_high = (rand() % 8) * 16;
        u8 second_low;
        s32 second_high;
        /*
         * Every fourth part uses radius index 13 through 15. The
         * others use 0 through 12.
         */
        if (i & 3)
            second_low = rand() % 13;
        else
            second_low = rand() % 3 + 13;
        second_high = (rand() % 8) * 16;
        node->first[i] = first_low | first_high;
        node->second[i] = second_low | second_high;
    }
}

/*
 * Fill the first inactive MovingSlot. The caller limits the count to three, so a
 * slot must be free. Orientation and mirroring depend on the
 * starting edge and position.
 */
void scenario_end_spawn_incoming_soldier_sprite(void)
{
    s32 index, x, y, orientation, side;
    float angle;
    for (index = 0; index < 3; index++) {
        if (!D_8021CAB0[index].active)
            break;
    }
    /* Advance by two through six modulo eight. Each case covers half a screen edge. */
    D_8021C7CD = (D_8021C7CD + rand() % 5 + 2) & 7;
    switch (D_8021C7CD) {
    case 0:
        x = rand() % 160 + 160;
        y = 0;
        orientation = 1;
        side = 1;
        break;
    case 1:
        x = rand() % 160;
        y = 0;
        orientation = 1;
        side = x >= 86;
        break;
    case 2:
        x = 0;
        y = rand() % 120;
        orientation = 1;
        side = 0;
        break;
    case 3:
        x = 0;
        y = rand() % 120 + 120;
        if (y < 136) {
            orientation = 1;
            side = 0;
        } else {
            orientation = 0;
            side = 1;
        }
        break;
    case 4:
        x = rand() % 160;
        y = 240;
        orientation = 0;
        side = x < 86;
        break;
    case 5:
        x = rand() % 160 + 160;
        y = 240;
        orientation = 0;
        side = 0;
        break;
    case 6:
        x = 320;
        y = rand() % 120 + 120;
        if (y < 136) {
            orientation = 1;
            side = 1;
        } else {
            orientation = 0;
            side = 0;
        }
        break;
    case 7:
        x = 320;
        y = rand() % 120;
        orientation = 1;
        side = 1;
        break;
    default:
        x = y = orientation = side = 0;
        break;
    }
    D_8021CAB0[index].list = 0;
    D_8021CAB0[index].slot = 0;
    D_8021CAB0[index].primary = orientation;
    D_8021CAB0[index].mirror = side;
    D_8021CAB0[index].x = x;
    D_8021CAB0[index].y = y;
    D_8021CAB0[index].active = 1;
    D_8021CAB0[index].timer = 0;
    /* Aim relative to (86, 136). The update adds vx to X and subtracts vy from Y. */
    angle = func_0002d3e0(86 - x, 136 - y) + D_8021C860;
    D_8021CAB0[index].vx = func_00020bf0(angle) * 2.0;
    D_8021CAB0[index].vy = sinf(angle) * 2.0;
}

/* === Results clock and input === */

#define TARGET_COUNT D_8021C748.count

/* Orchestrates the scenario-end victory banner, rewards display, undead unit
 * revival, and post-battle Angel Knight / Zombie transformation sequence. */
void scenario_end_update_sequence(void)
{
    s32 i, phase;
    ParticleNode *node;
    if (D_8021C74C && !g_scenario_end_active) {
        if (D_8018F481 == 0x36) {
            /* Enter at the banner trigger with the soldier target already satisfied. */
            D_8021C9D4 = 64;
            D_8021CB28 = 0;
            D_8021CA00[0] = 0;
            D_8021CA00[1] = 0;
            D_8021C9B0 = 1;
            g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_IDLE;
            D_8021C9D0 = 0;
            D_8021C9D2 = 0;
            D_8021C9D1 = 0;
            D_8021C9D8 = 0;
            D_8021C9DE = 0;
            D_8021C9DC = 0;
            D_8021C9DD = 0;
            D_8021C74C = 0;
            D_8021C9DD = TARGET_COUNT;
        } else {
            D_8021CB28 = 0;
            D_8021CA00[0] = 0;
            D_8021CA00[1] = 0;
            scenario_end_spawn_particle_burst();
            func_0003fb94(&D_800EB290, 0x286);
            /* Reset the burst countdown to a value from 32 through 55. */
            D_8021C9D3 = rand() % 24 + 32;
            D_8021C9B0 = 1;
            D_8021C9D0 = 1;
            D_8021C9D4 = 0;
            g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_IDLE;
            D_8021C9D2 = 0;
            D_8021C9D1 = 0;
            D_8021C9D8 = 0;
            D_8021C9DE = 0;
            D_8021C9DC = 0;
            D_8021C9DD = 0;
        }
        func_001B5D48();
        g_scenario_end_active = 1;
        /* This initial deadline can be replaced when both counters finish. */
        D_8021C960 = 900;
        return;
    }
    if (!g_scenario_end_active)
        return;
    if ((*D_800C4BDC & D_801F0CA0[0]) || (*D_800C4BDC & D_801F0CA0[1])) {
        /*
         * From tick 237, input can skip the hold when all soldiers have arrived and
         * the Goth flag is clear. This flag also starts clear before tick 252.
         */
        if (D_8021C9D4 >= 237 && !D_8021C9D1 && D_8021C9DD == TARGET_COUNT)
            D_8021C9D2 = 1;
        /*
         * From tick 269, an unlatched press fills in both displays and starts a 300
         * tick hold. A later press can skip that hold.
         */
        if (D_8021C9D4 >= 269 && !D_8021C9D2 && D_8018F481 != 0x36) {
            D_8021C9D2 = 1;
            D_8021C960 = D_8021C9D4 + 300;
            D_8021C9DC = 0;
            D_8021C9DE = 0x80;
            D_8021C9DD = TARGET_COUNT;
            for (i = 0; i < 3; i++)
                D_8021CAB0[i].active = 0;
            for (i = 0; i < 5 && i < D_8021C9DD; i++) {
                D_8021CA10[i].primary = 1;
                D_8021CA10[i].mirror = 1;
                D_8021CA10[i].list = 1;
                D_8021CA10[i].x = D_8021C7D0[i][0];
                D_8021CA10[i].y = D_8021C7D0[i][1];
            }
            D_8021C9D8 = D_8021C744;
        } else if (D_8021C9D2)
            D_8021C9D4 = D_8021C960;
    }
    /*
     * These triggers compare for equality before the clock advances. Keep them
     * reachable when changing the clock step.
     */
    if (D_8021C9D4 == 64 && !D_8021CA00[0]) {
        D_8021CA00[0] = func_00051eb0(0, 0, scenario_end_draw_victory_banner, 40, 20, 280, 220, 0, 0, 320, 240);
        D_8021CA00[0]->flags |= 3;
    } else if (D_8021C9D4 == 236 && !D_8021CA00[1] && D_8018F481 != 0x36) {
        D_8021CA00[1] = func_00051eb0(0, 0, scenario_end_draw_rewards_panel, 156, 156, 164, 164, 64, 110, 256, 210);
        D_8021CA08 = (SprSet **)scenario_end_load_soldier_sprite_sets();
        D_8021CA10[0].list = 1;
        D_8021CA10[0].primary = 1;
        D_8021CA10[0].mirror = 1;
        D_8021CA10[0].x = 86;
        D_8021CA10[0].slot = 0;
        D_8021CA10[0].y = 136;
        D_8021CA10[0].timer = 0;
        for (i = 4; i >= 0; i--)
            D_8021CA10[i].active = 0;
        D_8021C9DE = 0x80;
    } else if (D_8021C9D4 == 252 && D_8018F481 != 0x36)
        D_8021C9D1 = 1;
    /* Stage 0x36 advances by two until the clock reaches 237 or more, then by six. */
    if (D_8018F481 == 0x36)
        D_8021C9D4 += D_8021C9D4 >= 237 ? 6 : 2;
    else
        D_8021C9D4++;
    if (D_8021C9D4 >= 0xFFFF)
        D_8021C9D4 = 0xFFFF;
    /*
     * Closing needs a banner, both counters finished and a clock
     * strictly past the deadline.
     */
    if (D_8021C9D4 > D_8021C960 && D_8021C9DD == TARGET_COUNT && !D_8021C9D1 && D_8021CA00[0])
        D_8021C9B0 = 3;
    if (D_8021C9DE & 0x80) {
        /*
         * Bit 7 enables movement. Count soldiers already in
         * flight against the target.
         */
        if (D_8021C9DD + D_8021C9DC < TARGET_COUNT && D_8021C9DC < 3) {
            scenario_end_spawn_incoming_soldier_sprite();
            D_8021C9DC++;
        }
        if (D_8021C9DC)
            for (i = 0; i < 3; i++) {
                if (D_8021CAB0[i].active) {
                    D_8021CAB0[i].x += D_8021CAB0[i].vx;
                    D_8021CAB0[i].y -= D_8021CAB0[i].vy;
                    /* Crossing exactly onto a boundary does not count as arrival. */
                    if (D_8021CAB0[i].x > D_8021C868 && D_8021CAB0[i].x < D_8021C870 &&
                        D_8021CAB0[i].y > D_8021C878 && D_8021CAB0[i].y < D_8021C880) {
                        D_8021CAB0[i].active = 0;
                        D_8021C9DC--;
                        if (D_8021C9DD)
                            D_8021C9DE = 0x81;
                        D_8021C9DD++;
                        if (!D_8021C9D1 && D_8021C9DD == TARGET_COUNT)
                            D_8021C960 = D_8021C9D4 + 300;
                    }
                    if (D_8021CAB0[i].timer <= 0) {
                        if (++D_8021CAB0[i].slot >= (u32)D_8021CA08[0]->l[0].n)
                            D_8021CAB0[i].slot = 0;
                        D_8021CAB0[i].timer = D_8021CA08[0]->l[0].v[D_8021CAB0[i].slot];
                    }
                    D_8021CAB0[i].timer--;
                }
            }
        /*
         * The low seven bits count steps 1 through 7. Offset the preceding position
         * by (3 * step, -step), then settle at the new table entry.
         */
        if (D_8021C9DE & 127) {
            phase = D_8021C9DE & 127;
            for (i = 1; i < 5 && i < D_8021C9DD; i++) {
                D_8021CA10[i].primary = 0;
                D_8021CA10[i].mirror = 1;
                D_8021CA10[i].list = 0;
                D_8021CA10[i].x = D_8021C7D0[i - 1][0] + phase * 3;
                D_8021CA10[i].y = D_8021C7D0[i - 1][1] - phase;
            }
            if (D_8021C9DE == 0x81) {
                func_0003fb94(&D_800EB240, 0x1B0);
                func_0003fb94(&D_800EB240, 0x1AF);
            }
            if (++D_8021C9DE == 0x88) {
                D_8021C9DE = 0x80;
                for (i = 1; i < 5 && i < D_8021C9DD; i++) {
                    D_8021CA10[i].primary = 1;
                    D_8021CA10[i].mirror = 1;
                    D_8021CA10[i].list = 1;
                    D_8021CA10[i].x = D_8021C7D0[i][0];
                    D_8021CA10[i].y = D_8021C7D0[i][1];
                }
            }
        }
        /* Animate up to five arrivals even when the displayed total is larger. */
        if (D_8021C9DD)
            for (i = 0; i < 5 && i < D_8021C9DD; i++) {
                if (D_8021CA10[i].timer <= 0) {
                    if (!D_8021CA10[i].list) {
                        if (++D_8021CA10[i].slot >= D_8021CA08[0]->l[0].n)
                            D_8021CA10[i].slot = 0;
                        D_8021CA10[i].timer = D_8021CA08[0]->l[0].v[D_8021CA10[i].slot];
                    } else {
                        if (++D_8021CA10[i].slot >= D_8021CA08[0]->l[1].n)
                            D_8021CA10[i].slot = 0;
                        D_8021CA10[i].timer = D_8021CA08[0]->l[1].v[D_8021CA10[i].slot];
                    }
                }
                D_8021CA10[i].timer--;
            }
    }
    if (D_8021C9D1) {
        /*
         * Add 25 through 34 displayed Goth, then clamp. The last counter
         * to finish sets the hold.
         */
        D_8021C9D8 += rand() % 10 + 25;
        func_0015DF10(0x12);
        if (D_8021C9D8 >= D_8021C744) {
            D_8021C9D8 = D_8021C744;
            D_8021C9D1 = 0;
            if (D_8021C9DD == TARGET_COUNT)
                D_8021C960 = D_8021C9D4 + 300;
        }
    }
    if (!D_8021C9D3 && D_8021C74C) {
        scenario_end_spawn_particle_burst();
        func_0003fb94(&D_800EB1F0, 0x286);
        D_8021C9D3 = rand() % 24 + 32;
    } else
        D_8021C9D3--;
    node = D_8021CB28;
    while (node) {
        /*
         * Travel consumes duration. After travel, advance the burst
         * count and unlink at 73.
         */
        if (node->count >= 24) {
            if (node->duration > 0) {
                if (*((float *)D_8018F58C) < D_8021C898) {
                    if (node->duration >= 29)
                        node->y += D_8021C8A0;
                    else if (node->duration >= 17)
                        node->y += D_8021C8A8;
                    else if (node->duration >= 7)
                        node->y += D_8021C8B0;
                    else
                        node->y += D_8021C8B8;
                } else {
                    if (node->duration >= 29)
                        node->y += D_8021C8C0;
                    else if (node->duration >= 17)
                        node->y += D_8021C8C8;
                    else if (node->duration >= 7)
                        node->y += D_8021C8D0;
                    else
                        node->y += D_8021C8D8;
                }
                if (node->x > D_8021C8E0)
                    node->x += D_8021C888;
                else if (node->x > D_8021C8E8)
                    node->x += D_8021C890;
                else if (node->x < D_8021C8F0)
                    node->x -= D_8021C888;
                else if (node->x < D_8021C8F8)
                    node->x -= D_8021C890;
                node->duration--;
            } else {
                if (++node->count >= 73) {
                    ParticleNode *removed = node, *previous = removed->previous, *next = removed->next;
                    if (next)
                        next->previous = previous;
                    if (D_8021CB28 == removed)
                        D_8021CB28 = next;
                    else
                        previous->next = node->next;
                    resource_free(removed);
                    node = next;
                    continue;
                }
            }
        } else
            node->count++;
        node = node->next;
    }
    if (D_8021C9B0) {
        if (D_8021C9B0 == 1) {
            if (scenario_end_interpolate_lighting(30, 30, 80, 200, 640, 255, 255, 255, 200, 48))
                D_8021C9B0 = 2;
        } else if (D_8021C9B0 == 3) {
            /*
             * Stop creating particles before waiting for both the
             * list and the close timer.
             */
            D_8021C74C = 0;
            if (D_8021CA00[0]) {
                func_00052284(D_8021CA00[0]);
                if (D_8021CA00[1])
                    func_00052284(D_8021CA00[1]);
                D_8021CA00[0] = 0;
                D_8021CA00[1] = 0;
            }
            if (!D_8021CB28 && D_8021C7F8 >= 13) {
                D_8021C9B0 = 0;
                D_8021C9DE = 0;
                D_8021C7F8 = 0;
            } else
                D_8021C7F8++;
        }
    } else {
        if (D_8018F481 != 0x36)
            scenario_end_free_soldier_sprite_sets((u8 **)D_8021CA08);
        func_001B5EC4();
        D_8021C9B0 = 2;
        if (D_8018F481 != 0x36) {
            /* A zero count ends the sequence here without entering the scan. */
            g_scenario_end_transform_eligible_count = scenario_end_prepare_fallen_transformations();
            if (g_scenario_end_transform_eligible_count)
                g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_SCAN;
            if (!g_scenario_end_transform_phase)
                g_scenario_end_active = 0;
        } else {
            g_scenario_end_active = 0;
            g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_IDLE;
        }
    }
    /*
     * On cleanup this falls between counting fallen rows and scanning them. It also
     * runs on other active updates after initialization.
     */
    scenario_end_revive_undead_units();
    if (g_scenario_end_transform_phase)
        scenario_end_update_fallen_transformations();
    if (D_8021C9D0) {
        if (*((float *)D_8018F58C) < D_8021C900) {
            ((float *)D_8018F58C)[7] -= D_8021C908;
            ((float *)D_8018F58C)[10] -= D_8021C908;
        } else {
            ((float *)D_8018F58C)[7] -= D_8021C910;
            ((float *)D_8018F58C)[10] -= D_8021C910;
        }
        if (++D_8021C9D0 == 40)
            D_8021C9D0 = 0;
    }
}

#undef TARGET_COUNT

/* === Burst rendering and lighting === */

#define PAIR COMBAT_DRAW_PAIR
#define MATRIX g_active_frame_buffers->matrix_slots[D_800C4BE4].matrix
#define USE_MATRIX(op) PAIR(op, (u32)g_active_frame_buffers->matrix_slots[D_800C4BE4++].matrix - 0x80000000U)

/* Draw each burst, play its sound at duration zero, then draw the 56 parts. */
void scenario_end_draw_particle_bursts(void)
{
    Matrix model, translate, rotate, scale;
    ParticleNode *node;
    func_000225d0(MATRIX, -160, 160, -120, 120, -100, 100, 1);
    node = D_8021CB28;
    USE_MATRIX(0xDA380007);
    PAIR(0xDE000000, (u32)D_8021C230);
    for (; node; node = node->next) {
        if (node->duration >= 0) {
            if (node->duration) {
                guTranslateF(model, node->x, node->y, 0);
                guScaleF(scale, 2.2f, 2.2f, 1);
                guMtxCatF(scale, model, model);
                guMtxF2L(model, MATRIX);
                USE_MATRIX(0xDA380003);
                PAIR(0x0100500A, (u32)D_8021C298[8]);
                PAIR(0xFA000000, 0xFFFFFFFF);
                PAIR(0xDE000000, (u32)D_8021C568);
            } else {
                func_0003fb94(&D_800EB240, 0x287);
                func_001B45CC(D_8021C790[(node->first[0] & 15) >> 1]);
                guTranslateF(model, node->x, node->y, 0);
                guMtxF2L(model, MATRIX);
                USE_MATRIX(0xDA380003);
                PAIR(0xFA000000, 0xFFFFFFFF);
                PAIR(0xDE000000, (u32)D_8021C698);
                node->duration = -1;
            }
        } else {
            u8 first_index = rand() % 56;
            u8 second_index = rand() % 56;
            float angle = 0;
            s32 part;
            for (part = 0; part < 56; part++, angle += 6.0f) {
                s32 age, alpha = 255;
                u8 vertex;
                guTranslateF(model, node->x, node->y, 0);
                {
                    float offset;
                    /*
                     * The high nibble adds twice its value to age. Positive age
                     * costs 16 alpha per tick.
                     */
                    age = node->count - 56;
                    age += (node->first[part] & 0xF0) >> 3;
                    if (age > 0) {
                        alpha -= age * 16;
                        if (alpha < 0)
                            alpha = 0;
                        offset = (age + 16) * D_8021C918;
                        guTranslateF(translate, 0, -offset, 0);
                        guMtxCatF(translate, model, model);
                    } else if (age >= -15) {
                        offset = (age + 16) * D_8021C920;
                        guTranslateF(translate, 0, -offset, 0);
                        guMtxCatF(translate, model, model);
                    }
                }
                func_00028900(rotate, angle, 0, 0, 1);
                guMtxCatF(rotate, model, model);
                /*
                 * The second byte selects one of 16 radial speeds
                 * through its low nibble.
                 */
                guTranslateF(translate, node->count * D_8021C750[node->second[part] & 15], 0, 0);
                guMtxCatF(translate, model, model);
                guScaleF(scale, 1.7f, 1.7f, 1);
                guMtxCatF(scale, model, model);
                guMtxF2L(model, MATRIX);
                USE_MATRIX(0xDA380003);
                if (part == first_index || part == second_index)
                    vertex = rand() % 9;
                else
                    vertex = node->first[part] & 15;
                PAIR(0x0100500A, (u32)D_8021C298[vertex]);
                PAIR(0xFA000000, 0xFFFFFF00 | alpha);
                PAIR(0xDE000000, (u32)D_8021C568);
            }
        }
    }
}

#undef PAIR
#undef MATRIX
#undef USE_MATRIX

/* Copy the selected four-byte colors into the 17 vertices. */
static void func_001B45CC(u8 *source)
{
    Order1B2 order = D_8021C928;
    s32 i;
    for (i = 0; i < 17; i++) {
        sBurstVertices[i].field_0C[0] = source[order.v[i] * 4];
        sBurstVertices[i].field_0C[1] = source[order.v[i] * 4 + 1];
        sBurstVertices[i].field_0C[2] = source[order.v[i] * 4 + 2];
        sBurstVertices[i].field_0C[3] = source[order.v[i] * 4 + 3];
    }
}

/*
 * Move both RGB triples, distance, range and intensity toward the supplied targets
 * over a nonzero duration. Return 0 while interpolating and 1 after writing the
 * final values and resetting the shared counter.
 */
u8 scenario_end_interpolate_lighting(u8 red, u8 green, u8 blue, s32 distance, s32 range, u8 light_red, u8 light_green,
                 u8 light_blue, u8 intensity, u8 duration)
{
    u8 remaining;
    if (D_8021C7F9 == 0) {
        D_8021C964 = D_8018F550 - red;
        D_8021C968 = D_8018F551 - green;
        D_8021C96C = D_8018F552 - blue;
        D_8021C970 = D_8018F54C - distance;
        D_8021C974 = D_8018F548 - range;
        D_8021C978 = D_8018F553 - light_red;
        D_8021C97C = D_8018F554 - light_green;
        D_8021C980 = D_8018F555 - light_blue;
        D_8021C984 = D_8018F556 - intensity;
    }
    D_8021C7F9++;
    /*
     * Scale the initial differences by remaining / duration,
     * multiplying before division.
     */
    remaining = duration - D_8021C7F9;
    D_8018F550 = red + D_8021C964 * remaining / duration;
    D_8018F551 = green + D_8021C968 * remaining / duration;
    D_8018F552 = blue + D_8021C96C * remaining / duration;
    D_8018F54C = distance + D_8021C970 * remaining / duration;
    D_8018F548 = range + D_8021C974 * remaining / duration;
    D_8018F553 = light_red + D_8021C978 * remaining / duration;
    D_8018F554 = light_green + D_8021C97C * remaining / duration;
    D_8018F555 = light_blue + D_8021C980 * remaining / duration;
    D_8018F556 = intensity + D_8021C984 * remaining / duration;
    if (D_8021C7F9 == duration) {
        D_8018F550 = red;
        D_8018F551 = green;
        D_8018F552 = blue;
        D_8018F54C = distance;
        D_8018F548 = range;
        D_8018F553 = light_red;
        D_8018F554 = light_green;
        D_8018F555 = light_blue;
        D_8018F556 = intensity;
        D_8021C7F9 = 0;
        return 1;
    }
    return 0;
}

/* === Victory banner and reward panel === */

#define PAIR COMBAT_DRAW_PAIR
#define LOAD_STRIP(address, load, tile) \
    { \
        PAIR(0xFD500000, address); \
        PAIR(0xF5500000, 0x07000000); \
        PAIR(0xE6000000, 0); \
        PAIR(0xF3000000, load); \
        PAIR(0xE7000000, 0); \
        PAIR(0xF5484000, 0); \
        PAIR(0xF2000000, tile); \
    }

/* Reveal strips from the center, hold at Y 140, then slide up to the stage limit. */
void scenario_end_draw_victory_banner(Panel *panel, s32 page)
{
    s32 elapsed, x, y, row, pass, offset;
    if (!PANEL_ALPHA(panel, page))
        return;
    PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    PAIR(0xE3001001, 0x8000);
    /* Cycle 11 palette offsets. Banner time starts at results tick 64. */
    stage_map_load_palette_256(D_8021C990_resources.strip_address + D_8021C7FA * 64);
    D_8021C7FA = D_8021C7FA + 1 >= 11 ? 0 : D_8021C7FA + 1;
    elapsed = D_8021C9D4 - 64;
    x = 32;
    if (elapsed < 48) {
        y = 140;
        offset = 24;
        for (row = 0; row < elapsed / 2; row++) {
            for (pass = 0; pass < 2; pass++) {
                LOAD_STRIP((u32)((u8 *)D_8021C990_resources.strip_address + (offset * 256 + 0x2C0)),
                           0x0707F040, 0x3FC000);
                stage_map_draw_icon(x, y + offset, 0x62);
                if (pass == 0)
                    offset -= 1 + row * 2;
            }
            offset += (row + 1) * 2;
        }
        PAIR(0xE7000000, 0);
    } else {
        if (elapsed < 112)
            y = 140;
        else {
            /*
             * After 112 elapsed ticks move two pixels per tick,
             * stopping lower on stage 0x36.
             */
            u8 minimum = D_8018F481 == 0x36 ? 65 : 40;
            s32 floor = minimum;
            s32 sliding;
            sliding = 140 - (elapsed - 112) * 2;
            y = sliding < floor ? floor : sliding;
        }
        for (row = 0; row < 6; row++) {
            LOAD_STRIP((u32)((u8 *)D_8021C990_resources.strip_address + (0x2C0 + row * 0x800)),
                       0x073FF040, 0x3FC01C);
            stage_map_draw_icon(x, y + row * 8, 0x63);
        }
        PAIR(0xE7000000, 0);
    }
}

#undef PAIR
#undef LOAD_STRIP

#define PAIR COMBAT_DRAW_PAIR
#define SYNC() PAIR(0xE7000000, 0)
#define TEX(image, fmt, flags, block, tile, wrap, extent) \
    { \
        PAIR(fmt, (u32)(image)); \
        PAIR((fmt) == 0xFD100000 ? 0xF5100000 : 0xF5500000, flags); \
        PAIR(0xE6000000, 0); \
        PAIR(0xF3000000, block); \
        SYNC(); \
        PAIR(tile, wrap); \
        PAIR(0xF2000000, extent); \
    }

/* Draw the two counters, reward item and soldier sprites for the visible panel. */
void scenario_end_draw_rewards_panel(Panel *panel, s32 page)
{
    s32 x, y, i;
    s16 alpha;
    u16 *selection = &D_8021C740;
    if (!PANEL_ALPHA(panel, page))
        return;
    x = panel->field2C;
    y = panel->field30;
    SYNC();
    func_000523b4(PANEL_ALPHA(panel, page));
    PAIR(0xE3001001, 0);
    for (i = 0; i < 3; i++) {
        TEX(D_8021C990_resources.address[1] + i * 0xC98, 0xFD100000, 0x07014070, 0x0764B043, 0xF5103E00,
            0x14070, 0x1EC030);
        stage_map_draw_icon(x + 11, y + i * 13, 0x6D);
        SYNC();
    }
    TEX(D_8021C990_resources.address[2], 0xFD100000, 0x07000000, 0x0731F067, 0xF5102800, 0, 0x13C024);
    stage_map_draw_icon(x + 92, y + 20, 0x6E);
    SYNC();
    TEX(D_8021C990_resources.address[0], 0xFD100000, 0x07000000, 0x072A7079, 0xF5102200, 0, 0x10C024);
    stage_map_draw_icon(x + 11, y + 48, 0x6F);
    SYNC();
    PAIR(0xE3001001, 0x8000);
    stage_map_load_icon_texture(D_801F36C0 + 0x320, D_801F0B90 + 0x2828, 48, 32, 2);
    stage_map_draw_icon(x + 152, y + 49, 0x1A);
    SYNC();
    PAIR(0xE3001001, 0);
    TEX(D_8021C990_resources.address[4], 0xFD100000, 0x07000000, 0x0702F200, 0xF5100800, 0, 0x3C008);
    stage_map_draw_icon(x + 45, y + 33, 0x64);
    SYNC();
    for (i = 0; i < 16; i++) {
        stage_map_draw_icon((x + 53) + i * 8, y + 33, 0x65);
        SYNC();
    }
    stage_map_draw_icon((x + 53) + i * 8, y + 33, 0x66);
    SYNC();
    stage_map_draw_icon(x + 5, y + 61, 0x64);
    SYNC();
    for (i = 0; i < 21; i++) {
        stage_map_draw_icon((x + 13) + i * 8, y + 61, 0x65);
        SYNC();
    }
    stage_map_draw_icon((x + 13) + i * 8, y + 61, 0x66);
    SYNC();
    PAIR(0xDE000000, (u32)D_80213648);
    stage_map_load_icon_texture((void *)D_80211558, D_8021C990_resources.buffer[0], 80, 17, 2);
    /*
     * Negative widths hide leading zeros. Only two soldier digits
     * and six Goth digits fit.
     */
    stage_map_draw_magnitude_digits(x + 107, y + 21, D_8021C9DD, -2);
    stage_map_draw_magnitude_digits(x + 104, y + 48, D_8021C9D8, -6);
    PAIR(0xE3001001, 0);
    TEX(D_8021C990_resources.address[3], 0xFD100000, 0x07000000, 0x0720709E, 0xF5101A00, 0, 0xCC024);
    stage_map_draw_icon(x + 11, y + 75, 0x70);
    SYNC();
    TEX(D_8021C990_resources.address[4], 0xFD100000, 0x07000000, 0x0702F200, 0xF5100800, 0, 0x3C008);
    stage_map_draw_icon(x + 5, y + 89, 0x64);
    SYNC();
    for (i = 0; i < 21; i++) {
        stage_map_draw_icon((x + 13) + i * 8, y + 89, 0x65);
        SYNC();
    }
    stage_map_draw_icon((x + 13) + i * 8, y + 89, 0x66);
    SYNC();
    PAIR(0xE3001001, 0x8000);
    {
        struct ItemSelection {
            u16 value;
        };
        struct ItemSelection *sel = (void *)&D_8021C740;
        /*
         * Bit 15 selects the equipment buffer. Other IDs address 256 byte icons
         * after the shared 0x100 byte prefix.
         */
        if (sel->value & 0x8000) {
            TEX(D_8021C990_resources.buffer[1] + 0x200, 0xFD500000, 0x07000000, 0x0707F400, 0xF5480400,
                0, 0x3C03C);
            stage_map_load_palette_256((u32)D_8021C990_resources.buffer[1]);
        } else {
            TEX(D_801F3614 + (sel->value * 256 + 0x100), 0xFD500000, 0x07000000, 0x0707F400, 0xF5480400,
                0, 0x3C03C);
            stage_map_load_palette_256((u32)D_801F3614);
        }
    }
    stage_map_draw_icon(x + 74, y + 69, 0x1B);
    SYNC();
    func_0004ef34(*selection & 0x8000 ? equipment_get_name(*selection & 0x7FFF) : item_get_name(*selection),
                  x + 97, y + 70);
    stage_map_set_scissor(0, 0, 320, 240);
    PAIR(0xDE000000, (u32)D_8021C6E0);
    /*
     * Draw up to five arrived sprites in reverse order, then up
     * to three incoming ones.
     */
    for (i = 4; i >= 0; i--) {
        if (i < D_8021C9DD) {
            if (!i) {
                alpha = 255;
            } else {
                s32 step = D_8021C9DE & 0x7F;
                if (step) {
                    alpha = 256 - (i - 1) * 64 - step * 8 + (4U - i) * 16;
                    if (alpha >= 256)
                        alpha = 255;
                } else
                    alpha = (4U - i) * 16 + 256 - i * 64;
            }
            if (D_8021C9B0 == 3 && PANEL_ALPHA(panel, page) < alpha)
                alpha = PANEL_ALPHA(panel, page);
            PAIR(0xFA000000, 0xFFFFFF00 | (u8)alpha);
            scenario_end_draw_sprite_frame(D_8021CA08, D_8021CA10[i].list, D_8021CA10[i].slot, D_8021CA10[i].primary,
                          D_8021CA10[i].mirror, D_8021CA10[i].x, D_8021CA10[i].y);
        }
    }
    PAIR(0xFA000000, 0xFFFFFFFF);
    for (i = 0; i < 3; i++)
        if (D_8021CAB0[i].active)
            scenario_end_draw_sprite_frame(D_8021CA08, D_8021CAB0[i].list, D_8021CAB0[i].slot, D_8021CAB0[i].primary,
                          D_8021CAB0[i].mirror, (s32)D_8021CAB0[i].x, (s32)D_8021CAB0[i].y);
}

#undef PAIR
#undef SYNC
#undef TEX

/* Load panel resources once and cache a separate icon only for an equipment reward. */
static void func_001B5D48(void)
{
    s32 *p = &D_8021C990_resources.address[0];
    if (*p != 0) {
        return;
    }
    *p = (s32)boot_command_stream_dispatch(0x218E9B4, 0x18, -3, 0);
    D_8021C994 = (s32)boot_command_stream_dispatch(0x218E9B4, 0x18, -3, 1);
    D_8021C998 = (s32)boot_command_stream_dispatch(0x218E9B4, 0x18, -3, 2);
    D_8021C99C = (s32)boot_command_stream_dispatch(0x218E9B4, 0x18, -3, 3);
    D_8021C9A0 = (s32)boot_command_stream_dispatch(0x218E9B4, 0x18, -3, 4);
    D_8021C9A4 = resource_load_decompressed(0x1DC2EE8);
    {
        u16 *sel = &D_8021C740;
        if (*sel & 0x8000) {
            u8 *pal = resource_load_decompressed(0x1DEE82C);
            u8 *b = resource_alloc(0x300);
            /*
             * Copy the 0x200 byte palette and one 0x100 byte image
             * indexed by the low 15 bits.
             */
            bcopy(pal, b, 0x200);
            bcopy(pal + ((*sel & 0x7FFF) * 256 + 0x100), b + 0x200, 0x100);
            resource_free(pal);
            D_8021C9A8 = b;
        }
    }
    D_8021C9AC = (s32)boot_command_stream_dispatch(0x218E9B4, 0x18, -3, 5);
}

/* Release the panel bank and free any equipment icon buffer independently. */
static void func_001B5EC4(void)
{
    s32 *on = &D_8021C990_resources.address[0];
    if (*on != 0) {
        boot_command_stream_resource_node_dispatch(0x218E9B4, 0x18, -0x14, 0);
        boot_command_stream_resource_node_dispatch(0x218E9B4, 0x18, -0x14, 1);
        boot_command_stream_resource_node_dispatch(0x218E9B4, 0x18, -0x14, 2);
        boot_command_stream_resource_node_dispatch(0x218E9B4, 0x18, -0x14, 3);
        boot_command_stream_resource_node_dispatch(0x218E9B4, 0x18, -0x14, 4);
        boot_command_stream_resource_node_dispatch(0x218E9B4, 0x18, -0x14, 5);
        resource_free(D_8021C9A4);
        *on = 0;
        D_8021C994 = 0;
        D_8021C998 = 0;
        D_8021C99C = 0;
        D_8021C9A0 = 0;
        D_8021C9A4 = ((void *)0);
        D_8021C9AC = 0;
    }
    if (D_8021C9A8 != ((void *)0)) {
        resource_free(D_8021C9A8);
        D_8021C9A8 = ((void *)0);
    }
}

/* === Angel Knight equipment and reveal === */

/* Returns 1 if every default equipment piece for Angel Knight has at least one
 * unequipped spare copy in g_equipment_inventory, or 0 otherwise. */
s32 scenario_end_has_spare_angel_knight_equipment(void)
{
    u16 default_items[4];
    s32 slot;

    default_items[0] = class_get_default_equipment_slot_0(CLASS_ID_ANGEL_KNIGHT, CLASS_ID_ANGEL_KNIGHT);
    default_items[1] = class_get_default_equipment_slot_1(CLASS_ID_ANGEL_KNIGHT, CLASS_ID_ANGEL_KNIGHT);
    default_items[2] = class_get_default_equipment_slot_2(CLASS_ID_ANGEL_KNIGHT, CLASS_ID_ANGEL_KNIGHT);
    default_items[3] = class_get_default_equipment_slot_3(CLASS_ID_ANGEL_KNIGHT, CLASS_ID_ANGEL_KNIGHT);

    /*
     * Test slots independently. Repeated IDs see the same stock
     * until the commit phase.
     */
    for (slot = 0; slot < 4; slot++) {
        if (default_items[slot] != 0) {
            u16 inventory_index = inventory_find_equipment_index(default_items[slot]);
            /*
             * The check uses 0x117 even though capacity is 0x116. A
             * missing ID returns 0x1FF.
             */
            if (inventory_index >= EQUIPMENT_INVENTORY_CHECK_LIMIT ||
                !(g_equipment_inventory[inventory_index].total_count >
                  g_equipment_inventory[inventory_index].equipped_count)) {
                return 0;
            }
        }
    }
    return 1;
}

#define TRANSFORM_PANEL_ALPHA_OPAQUE 255
#define TRANSFORM_NAME_CLEAR_BYTES   21
#define TRANSFORM_PORTRAIT_OFFSET_X  6
#define TRANSFORM_PORTRAIT_OFFSET_Y  6
#define TRANSFORM_PORTRAIT_RIGHT_X   46 /* 6 + 40px portrait width */
#define TRANSFORM_PORTRAIT_BOTTOM_Y  54 /* 6 + 48px portrait height */
#define TRANSFORM_TEXT_OFFSET_X      52
#define PAIR COMBAT_DRAW_PAIR
#define DRAW_PORTRAIT(image, x, y) \
    { \
        PAIR(0xD7000002, 0x80008000); \
        PAIR(0xFD500000, image); \
        PAIR(0xF5500000, 0x07000000); \
        PAIR(0xE6000000, 0); \
        PAIR(0xF3000000, 0x073BF19A); \
        PAIR(0xE7000000, 0); \
        PAIR(0xF5480A00, 0); \
        PAIR(0xF2000000, 0x9C0BC); \
        stage_map_draw_icon(x + TRANSFORM_PORTRAIT_OFFSET_X, y + TRANSFORM_PORTRAIT_OFFSET_Y, 0x1C); \
        stage_map_draw_panel_border(x + TRANSFORM_PORTRAIT_OFFSET_X, y + TRANSFORM_PORTRAIT_OFFSET_Y, \
                      x + TRANSFORM_PORTRAIT_RIGHT_X, y + TRANSFORM_PORTRAIT_BOTTOM_Y); \
    }

/* Panel draw callback for the Angel Knight / Zombie transformation reveal:
 * cross-fades the original and transformed class portraits and draws the
 * character name plus announcement text lines. */
void scenario_end_draw_transformation_panel(Panel *panel, s32 page)
{
    char name[128];
    s32 x, y;

    if (!PANEL_ALPHA(panel, page))
        return;

    /* panel->field2C / field30 hold the panel's current screen origin (x, y). */
    x = panel->field2C;
    y = panel->field30;

    PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page) < TRANSFORM_PANEL_ALPHA_OPAQUE &&
                  g_scenario_end_transform_portrait_alpha
                      ? PANEL_ALPHA(panel, page)
                      : g_scenario_end_transform_portrait_alpha);
    PAIR(0xE3001001, 0x8000);
    stage_map_load_palette_256((u32)g_scenario_end_transform_palettes[0]);
    DRAW_PORTRAIT((u32)g_scenario_end_transform_portraits[0], x, y);

    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);
    {
        /* The new portrait gets complementary alpha until the old one is gone. */
        u8 blend = g_scenario_end_transform_portrait_alpha;
        if (!blend)
            func_000523b4(PANEL_ALPHA(panel, page));
        else
            func_000523b4(TRANSFORM_PANEL_ALPHA_OPAQUE - blend);
    }
    PAIR(0xE3001001, 0x8000);
    stage_map_load_palette_256((u32)g_scenario_end_transform_palettes[1]);
    DRAW_PORTRAIT((u32)g_scenario_end_transform_portraits[1], x, y);

    PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    bzero(name, TRANSFORM_NAME_CLEAR_BYTES);
    /* panel->field22 stores the transforming character's roster index. */
    sprintf(name, g_scenario_end_name_format,
            g_player_character_records[(s8)panel->field22].record.name);
    if (g_scenario_end_transform_is_angel_knight) {
        func_0004ef34(name, x + TRANSFORM_TEXT_OFFSET_X, y + 8);
        func_0004ef34((void *)D_801ED290[STAGE_MESSAGE_ANGEL_KNIGHT_0], x + TRANSFORM_TEXT_OFFSET_X, y + 24);
        func_0004ef34((void *)D_801ED290[STAGE_MESSAGE_ANGEL_KNIGHT_1], x + TRANSFORM_TEXT_OFFSET_X, y + 40);
    } else {
        func_0004ef34(name, x + TRANSFORM_TEXT_OFFSET_X, y + 14);
        func_0004ef34((void *)D_801ED290[STAGE_MESSAGE_ZOMBIE], x + TRANSFORM_TEXT_OFFSET_X, y + 32);
    }
}

#undef TRANSFORM_PANEL_ALPHA_OPAQUE
#undef TRANSFORM_NAME_CLEAR_BYTES
#undef TRANSFORM_PORTRAIT_OFFSET_X
#undef TRANSFORM_PORTRAIT_OFFSET_Y
#undef TRANSFORM_PORTRAIT_RIGHT_X
#undef TRANSFORM_PORTRAIT_BOTTOM_Y
#undef TRANSFORM_TEXT_OFFSET_X
#undef PAIR
#undef DRAW_PORTRAIT

/* === Transformation thresholds and protection === */

#define ANGEL_KNIGHT_MIN_INTELLIGENCE 60
#define ANGEL_KNIGHT_MIN_MENTALITY    61
#define ANGEL_KNIGHT_MIN_DEXTERITY    57
#define ANGEL_KNIGHT_MIN_ALIGNMENT    50
#define ANGEL_KNIGHT_ALIGNMENT_SPAN   51 /* Alignment 50..100 inclusive */
#define ANGEL_KNIGHT_LUCK_ROLL_MOD    400
#define ZOMBIE_ROLL_MOD       10
#define ZOMBIE_ROLL_THRESHOLD 3 /* 30% chance (0..2 out of 0..9) */
#define SFX_TRANSFORM_ANGEL_KNIGHT 0x2BE
#define SFX_TRANSFORM_ZOMBIE       0x2C8
#define TRANSFORM_PANEL_ALPHA_OPAQUE 255
#define TRANSFORM_FADE_HOLD_FRAMES   24
#define TRANSFORM_FADE_END_FRAME     88 /* 24 hold frames + 64 cross-fade frames */
#define TRANSFORM_FADE_ALPHA_STEP    4
#define TRANSFORM_PANEL_CLOSE_FRAMES 13
#define PLAYER_RECORD(i) g_player_character_records[(i)].record
#define CLASS_RECORD(i)  g_class_records[(i)]

/* Matches the 32-bit R4300 sllv bit-masking used in scenario_end_prepare_fallen_transformations. */
#define IS_MASTABA_PROTECTED(i) \
    (g_scenario_end_mastaba_protected_mask[(i) / 64] & (s32)(1U << ((i) % 64)))

/* === Scan cleanup and equipment counts === */

/* End the results sequence, reset scan progress and free the class flag table. */
static inline void reset_transformation_scan(void)
{
    g_scenario_end_active = 0;
    g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_IDLE;
    g_scenario_end_transform_checked_count = 0;
    g_scenario_end_transform_scan_index = 0;
    resource_free(g_scenario_end_class_flags);
}

/* Increments equipped_count for an Angel Knight default item already verified
 * to have spare stock in g_equipment_inventory. */
static inline void equip_existing_item(u16 item_id)
{
    if (item_id) {
        u16 index = inventory_find_equipment_index(item_id);
        if (index != EQUIPMENT_INVENTORY_NOT_FOUND) {
            /*
             * Only the assigned count rises, up to 99. The spare already
             * exists in total_count.
             */
            g_equipment_inventory[index].equipped_count++;
            if (g_equipment_inventory[index].equipped_count >= EQUIPMENT_INVENTORY_STACK_LIMIT)
                g_equipment_inventory[index].equipped_count = EQUIPMENT_INVENTORY_MAX_STACK;
        }
    }
}

/* Unequips an item from the character; rank-0 (class default / non-stashable)
 * items are also removed from total_count. */
static inline void unequip_item(u16 item_id)
{
    if (item_id) {
        /*
         * Every nonzero item passed here needs a valid stack with
         * an assignment to remove.
         */
        u16 index = inventory_find_equipment_index(item_id);
        g_equipment_inventory[index].equipped_count--;
        if (!equipment_get_rank(item_id))
            g_equipment_inventory[index].total_count--;
    }
}

/* === Fallen character scan and delayed commit === */

/* Drives the scenario-end Angel Knight / Zombie fallen-unit transformation
 * state machine: scans fallen units, rolls eligibility, cross-fades the reveal
 * panel, and commits class, equipment, and squad/legion movement updates. */
void scenario_end_update_fallen_transformations(void)
{
    s32 member;
    u8 original_class, replacement_class, found, secondary_class;

    switch (g_scenario_end_transform_phase) {
    case SCENARIO_END_TRANSFORM_PHASE_SCAN:
        g_scenario_end_transform_is_angel_knight = 0;
        /*
         * Resume after the last selected row. A successful roll stops the scan until
         * the reveal and commit finish.
         */
        for (member = g_scenario_end_transform_scan_index + 1;
             member < PLAYER_CHARACTER_TABLE_COUNT; member++) {
            u8 primary_class = PLAYER_RECORD(member).primary_class_id;
            u8 base_class = PLAYER_RECORD(member).secondary_class_id;
            /* Bitwise & preserves KMC GCC's branchless sltiu/sltu/and evaluation. */
            if ((PLAYER_RECORD(member).hp == 0) & (primary_class != CLASS_ID_NONE)) {
                /*
                 * Both class IDs index the flag table from 1. Each
                 * needs eligibility bit 0x10.
                 */
                if (!(g_scenario_end_class_flags[primary_class - 1] & CLASS_FLAG_TRANSFORM_ELIGIBLE) ||
                    !(g_scenario_end_class_flags[base_class - 1] & CLASS_FLAG_TRANSFORM_ELIGIBLE))
                    continue;
                if (PLAYER_RECORD(member).gender) {
                    /* Female fallen characters roll for Angel Knight first, then Female Zombie. */
                    g_scenario_end_transform_scan_index = member;
                    if (!(PLAYER_RECORD(member).status_flags & CHARACTER_STATUS_SQUAD_LEADER)) {
                        /*
                         * Only a nonleader with spare defaults, INT at least 60, MEN
                         * at least 61 and DEX at least 57 reaches the alignment
                         * test. Unsigned subtraction excludes values below 50 as
                         * well as above 100.
                         */
                        if ((u8)scenario_end_has_spare_angel_knight_equipment() &&
                            PLAYER_RECORD(member).intelligence >= ANGEL_KNIGHT_MIN_INTELLIGENCE &&
                            PLAYER_RECORD(member).mentality >= ANGEL_KNIGHT_MIN_MENTALITY &&
                            PLAYER_RECORD(member).dexterity >= ANGEL_KNIGHT_MIN_DEXTERITY &&
                            (u32)(PLAYER_RECORD(member).alignment - ANGEL_KNIGHT_MIN_ALIGNMENT) <
                                ANGEL_KNIGHT_ALIGNMENT_SPAN)
{
                            /*
                             * A residue below luck wins Angel Knight. Luck 80
                             * accepts residues 0 through 79 out of 400. On failure a
                             * fresh draw can still give Zombie.
                             */
                            if (rand() % ANGEL_KNIGHT_LUCK_ROLL_MOD >= PLAYER_RECORD(member).luck) {
                                /* Redundant leader-flag test matches original KMC control flow. */
                                if (!(PLAYER_RECORD(member).status_flags & CHARACTER_STATUS_SQUAD_LEADER) &&
                                    rand() % ZOMBIE_ROLL_MOD < ZOMBIE_ROLL_THRESHOLD)
{
                                    /*
                                     * Check protection after the Zombie roll. It
                                     * cannot veto Angel Knight.
                                     */
                                    if (IS_MASTABA_PROTECTED(member))
                                        goto count_member;
                                    break;
                                }
                            } else {
                                g_scenario_end_transform_is_angel_knight = 1;
                                break;
                            }
                        } else {
                            /*
                             * Missing a prerequisite skips the luck draw but still
                             * allows the Zombie roll.
                             */
                            if (!(PLAYER_RECORD(member).status_flags & CHARACTER_STATUS_SQUAD_LEADER) &&
                                rand() % ZOMBIE_ROLL_MOD < ZOMBIE_ROLL_THRESHOLD)
{
                                if (IS_MASTABA_PROTECTED(member))
                                    goto count_member;
                                break;
                            }
                        }
                    }
                } else if (!(PLAYER_RECORD(member).status_flags & CHARACTER_STATUS_SQUAD_LEADER)) {
                    /* Male non-leader fallen characters roll only for Male Zombie. */
                    g_scenario_end_transform_scan_index = member;
                    if (rand() % ZOMBIE_ROLL_MOD < ZOMBIE_ROLL_THRESHOLD &&
                        !IS_MASTABA_PROTECTED(member))
                        break;
                }
            count_member:
                /*
                 * Leaders, protected members who rolled Zombie and failed rolls
                 * count here. Successful transformations count only after commit.
                 */
                if (++g_scenario_end_transform_checked_count == g_scenario_end_transform_eligible_count) {
                    reset_transformation_scan();
                    return;
                }
            }
        }
        /*
         * The prepared count must end an unsuccessful scan before member reaches the
         * table limit. A break leaves member on the portrait subject.
         */
        g_scenario_end_transform_portraits[0] =
            class_load_sprite(PLAYER_RECORD(member).primary_class_id, 0,
                              &g_scenario_end_transform_palettes[0]);
        if (g_scenario_end_transform_is_angel_knight) {
            g_scenario_end_transform_portraits[1] =
                class_load_sprite(CLASS_ID_ANGEL_KNIGHT, 0, &g_scenario_end_transform_palettes[1]);
            func_0003fb94(&D_800EB240, SFX_TRANSFORM_ANGEL_KNIGHT);
        } else {
            g_scenario_end_transform_portraits[1] =
                class_load_sprite(PLAYER_RECORD(member).gender + CLASS_ID_ZOMBIE_MALE, 0,
                                  &g_scenario_end_transform_palettes[1]);
            func_0003fb94(&D_800EB240, SFX_TRANSFORM_ZOMBIE);
        }
        g_scenario_end_transform_panel =
            func_00051eb0(0, 0, scenario_end_draw_transformation_panel,
                          156, 156, 164, 164, 68, 130, 252, 190);
        g_scenario_end_transform_panel->field22 = member;
        g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_CROSSFADE;
        g_scenario_end_transform_portrait_alpha = TRANSFORM_PANEL_ALPHA_OPAQUE;
        g_scenario_end_transform_timer = 0;
        break;

    case SCENARIO_END_TRANSFORM_PHASE_CROSSFADE:
        /*
         * Hold through tick 23, reduce the old alpha by four on ticks 24 through 87,
         * then wait for input at 88.
         */
        if (g_scenario_end_transform_timer >= TRANSFORM_FADE_HOLD_FRAMES) {
            if (g_scenario_end_transform_timer < TRANSFORM_FADE_END_FRAME)
                g_scenario_end_transform_portrait_alpha =
                    g_scenario_end_transform_portrait_alpha < TRANSFORM_FADE_ALPHA_STEP
                        ? 0
                        : g_scenario_end_transform_portrait_alpha - TRANSFORM_FADE_ALPHA_STEP;
            else
                g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_WAIT_INPUT;
        }
        g_scenario_end_transform_timer++;
        break;

    case SCENARIO_END_TRANSFORM_PHASE_WAIT_INPUT:
        /* Wait for confirm or cancel button press. */
        if ((*D_800C4BDC & D_801F0CA0[0]) || (*D_800C4BDC & D_801F0CA0[1])) {
            /*
             * Both inputs lead to commit. Cancel dismisses the panel without
             * reversing the roll.
             */
            g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_CLOSE_PANEL;
            g_scenario_end_transform_timer = 0;
        }
        break;

    case SCENARIO_END_TRANSFORM_PHASE_CLOSE_PANEL:
        func_00052284(g_scenario_end_transform_panel);
        g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_COMMIT;
        break;

    case SCENARIO_END_TRANSFORM_PHASE_COMMIT:
        /*
         * Wait for timer 13 before changing the roster. The replacement is class
         * 0x24 or 0x2D plus gender.
         */
        if (g_scenario_end_transform_timer >= TRANSFORM_PANEL_CLOSE_FRAMES) {
            original_class = PLAYER_RECORD(g_scenario_end_transform_scan_index).primary_class_id;
            secondary_class = PLAYER_RECORD(g_scenario_end_transform_scan_index).secondary_class_id;
            replacement_class = g_scenario_end_transform_is_angel_knight
                ? CLASS_ID_ANGEL_KNIGHT
                : PLAYER_RECORD(g_scenario_end_transform_scan_index).gender + CLASS_ID_ZOMBIE_MALE;
            /*
             * Replacing the primary requires bit 0x20 on both old classes. Always
             * update the secondary and refill HP using the existing maximum.
             */
            if ((g_scenario_end_class_flags[original_class - 1] & CLASS_FLAG_TRANSFORM_REPLACE_PRIMARY) &&
                (g_scenario_end_class_flags[secondary_class - 1] & CLASS_FLAG_TRANSFORM_REPLACE_PRIMARY))
                PLAYER_RECORD(g_scenario_end_transform_scan_index).primary_class_id = replacement_class;
            PLAYER_RECORD(g_scenario_end_transform_scan_index).secondary_class_id = replacement_class;
            PLAYER_RECORD(g_scenario_end_transform_scan_index).hp =
                PLAYER_RECORD(g_scenario_end_transform_scan_index).max_hp;

            /*
             * Angel Knight assigns existing stock. Zombie adds and equips
             * copies of its defaults.
             */
            if (g_scenario_end_transform_is_angel_knight) {
                equip_existing_item(CLASS_RECORD(replacement_class).default_equipment_slot_0);
                equip_existing_item(CLASS_RECORD(replacement_class).default_equipment_slot_1);
                equip_existing_item(CLASS_RECORD(replacement_class).default_equipment_slot_2);
                equip_existing_item(CLASS_RECORD(replacement_class).default_equipment_slot_3);
            } else {
                inventory_add_and_equip_equipment(CLASS_RECORD(replacement_class).default_equipment_slot_0);
                inventory_add_and_equip_equipment(CLASS_RECORD(replacement_class).default_equipment_slot_1);
                inventory_add_and_equip_equipment(CLASS_RECORD(replacement_class).default_equipment_slot_2);
                inventory_add_and_equip_equipment(CLASS_RECORD(replacement_class).default_equipment_slot_3);
            }
            /*
             * Release the old primary defaults and explicit gear only after
             * assigning the new defaults. The next candidate sees the updated stock.
             */
            unequip_item(CLASS_RECORD(original_class).default_equipment_slot_0);
            unequip_item(CLASS_RECORD(original_class).default_equipment_slot_1);
            unequip_item(CLASS_RECORD(original_class).default_equipment_slot_2);
            unequip_item(CLASS_RECORD(original_class).default_equipment_slot_3);
            unequip_item(PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_0);
            unequip_item(PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_1);
            unequip_item(PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_2);
            unequip_item(PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_3);

            PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_0 = 0;
            PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_1 = 0;
            PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_2 = 0;
            PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_3 = 0;

            /* Locate the character's squad to refresh squad and legion movement types. */
            {
                u8 *begin, *cursor, *limit;
                member = 0;
                found = 0;
                /*
                 * Here member is the squad index. The roster index stays in
                 * g_scenario_end_transform_scan_index.
                 */
                begin = g_squad_records[0].members;
                do {
                    cursor = begin;
                    limit = begin + SQUAD_MEMBER_SLOT_COUNT;
                    do {
                        if (g_scenario_end_transform_scan_index == *cursor) {
                            found = 1;
                            goto unit_search_done;
                        }
                        cursor++;
                    } while ((s32)cursor < (s32)limit);
                    member++;
                    begin += sizeof(SquadRecord);
                } while (member < SQUAD_RECORD_COUNT);
            }
        unit_search_done:
            if (found) {
                /*
                 * The first matching squad supplies both movement writes. Only a
                 * legion follower triggers a legion update.
                 */
                u8 move_type = stage_squad_get_movement_type((u8 *)&g_squad_records[member]);
                MapUnit *map_unit;
                g_squad_records[member].field_18 = move_type;
                map_unit = g_map_unit_ptrs[member];
                map_unit->unit_kind = move_type;
                if (map_unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
                    LegionRecord *legion = &g_legion_records[func_0012E968(map_unit)];
                    legion->move_type = stage_legion_get_movement_type((u8 *)legion);
                }
            }
            if (++g_scenario_end_transform_checked_count == g_scenario_end_transform_eligible_count)
                reset_transformation_scan();
            else
                g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_SCAN;
            resource_free(g_scenario_end_transform_portraits[0]);
            resource_free(g_scenario_end_transform_portraits[1]);
        } else
            g_scenario_end_transform_timer++;
        break;
    }
}

#undef ANGEL_KNIGHT_MIN_INTELLIGENCE
#undef ANGEL_KNIGHT_MIN_MENTALITY
#undef ANGEL_KNIGHT_MIN_DEXTERITY
#undef ANGEL_KNIGHT_MIN_ALIGNMENT
#undef ANGEL_KNIGHT_ALIGNMENT_SPAN
#undef ANGEL_KNIGHT_LUCK_ROLL_MOD
#undef ZOMBIE_ROLL_MOD
#undef ZOMBIE_ROLL_THRESHOLD
#undef SFX_TRANSFORM_ANGEL_KNIGHT
#undef SFX_TRANSFORM_ZOMBIE
#undef TRANSFORM_PANEL_ALPHA_OPAQUE
#undef TRANSFORM_FADE_HOLD_FRAMES
#undef TRANSFORM_FADE_END_FRAME
#undef TRANSFORM_FADE_ALPHA_STEP
#undef TRANSFORM_PANEL_CLOSE_FRAMES
#undef PLAYER_RECORD
#undef CLASS_RECORD
#undef IS_MASTABA_PROTECTED

/* === Eligibility count and undead recovery === */

/* Loads the class transformation-eligibility flags table, counts fallen player
 * characters eligible for Angel Knight / Zombie rolls, and populates the
 * 128-bit Mastaba's Barrier protection mask for squad members carrying it. */
u8 scenario_end_prepare_fallen_transformations(void)
{
    s32 member, squad;
    u8 eligible_count;

    g_scenario_end_class_flags = resource_alloc(resource_read_header_size(CLASS_FLAGS_RESOURCE_OFFSET));
    resource_dma_read(g_scenario_end_class_flags, CLASS_FLAGS_RESOURCE_OFFSET);

    /*
     * Count rows 1 through 99, including leaders. The scan uses this total for
     * termination, so both passes need the same class tests and valid secondary IDs.
     */
    member = 1;
    eligible_count = 0;
    for (; member < PLAYER_CHARACTER_TABLE_COUNT; member++) {
        u8 primary_class = g_player_character_records[member].record.primary_class_id;
        u8 secondary_class = g_player_character_records[member].record.secondary_class_id;
        /* Bitwise & preserves KMC GCC's branchless sltiu/sltu/and sequence. */
        if (((g_player_character_records[member].record.hp == 0) & (primary_class != CLASS_ID_NONE)) &&
            (g_scenario_end_class_flags[primary_class - 1] & CLASS_FLAG_TRANSFORM_ELIGIBLE) &&
            (g_scenario_end_class_flags[secondary_class - 1] & CLASS_FLAG_TRANSFORM_ELIGIBLE)) {
            eligible_count++;
        }
    }

    /*
     * Build protection separately for every roster index. Only the first squad
     * containing the member is checked for squad item 30.
     */
    bzero(g_scenario_end_mastaba_protected_mask, sizeof(g_scenario_end_mastaba_protected_mask));
    for (member = 1; member < PLAYER_CHARACTER_TABLE_COUNT; member++) {
        for (squad = 0; squad < SQUAD_RECORD_COUNT; squad++) {
            s32 slot;
            for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; slot++) {
                if (g_squad_records[squad].members[slot] == member) {
                    if (map_unit_squad_has_item(g_map_unit_ptrs[squad], ITEM_ID_MASTABAS_BARRIER)) {
                        /* KMC emits a 32-bit sllv here; on R4300, shift counts 32..63 wrap within the word
                         * and the signed cast sign-extends bit 31 into the upper half of the 64-bit mask. */
                        /*
                         * On this target, indices 1 and 33 share a bit. A 64 bit
                         * shift would separate them.
                         */
                        g_scenario_end_mastaba_protected_mask[member / 64] |= (s32)(1U << (member % 64));
                    }
                    goto next_member;
                }
            }
        }
    next_member:;
    }

    /* Return the number to examine before any leader, stock, stat or random checks. */
    return eligible_count;
}

/* Restores full HP to undead player characters (Male/Female Zombie, Skeleton,
 * Ghost) during the scenario-end sequence. */
void scenario_end_revive_undead_units(void)
{
    s32 member;

    /*
     * Only rows 1 through 94 participate. The transformation
     * scan extends through 99.
     */
    for (member = 1; member < PLAYER_CHARACTER_UNDEAD_REVIVE_LIMIT; member++) {
        CharacterRecord *character = &g_player_character_records[member].record;
        if (character->primary_class_id != CLASS_ID_NONE) {
            s32 secondary_class = character->secondary_class_id;
            /*
             * Secondary IDs 0x2D through 0x30 qualify even if the
             * character is merely wounded.
             */
            if (secondary_class < CLASS_ID_UNDEAD_END) {
                if (secondary_class < CLASS_ID_UNDEAD_FIRST) {
                    continue;
                }
                character->hp = character->max_hp;
            }
        }
    }
}
