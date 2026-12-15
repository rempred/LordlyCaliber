/*
 * Battle phase entry, player commands and changes to the army roster.
 * The scene keeps 20 BattleRosterRecord rows, a command menu stack and the
 * two scores. g_battle_command_stream holds the actions built for playback.
 * Promotion replaces a member of g_squad_records. Recruitment copies a
 * scenario character into g_player_character_records and updates inventory.
 *
 * In battle_set_result_phase, case 2 sets starting charges with item 31.
 * For costs see func_00215CF0 and the separate display test in func_0021765C.
 * On a win, case 9 awards player squads 5 unity up to 99. Eligible leaders
 * gain 2 points per soldier in field_37, doubled by item 24.
 *
 * battle_can_promote_soldier_to_character tests 100 points and a cutoff of
 * 94 occupied slots. Keep its item 25 and class choices in sync with
 * battle_promote_soldier_to_character. For persuasion, resource 0x31D32C
 * supplies class values. Edit func_00214750 for the class comparison and
 * battle_roll_persuasion_outcome for the two rolls.
 */
#include "common/bcopy.h"
#include "game/battle_command_lists.h"
#include "common/ob64_runtime_strings.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/battle_image_record.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/battle_recruitment.h"
#include "game/battle_roster_side_one.h"
#include "game/battle_roster_types.h"
#include "game/battle_attack_option.h"
#include "game/battle_scene.h"
#include "game/battle_scene_steps.h"
#include "game/character_equipment_preview.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/dialogue_text.h"
#include "game/image_1f_view.h"
#include "game/indexed_record_lookup.h"
#include "game/record_name_selection.h"
#include "game/sound_channel_table.h"
#include "game/sound_mix_calls.h"

typedef struct {
    u8 from;
    u8 to;
    u8 element;
    u8 str;
    u8 vit;
    u8 intl;
    u8 men;
    u8 agi;
    u8 dex;
    u8 alignLo;
    u8 alignHi;
} ClassReq213;
typedef struct { s16 scale[4], translate[4]; } Viewport;

/* Stage and class pairs followed by three display lists for command selection. */
BattleCommandLists D_801E5AC0 = { {
    {
        0x09, 0x6C, 0x0D, 0x61, 0x14, 0x61, 0x15, 0x67,
        0x25, 0x9C, 0x2F, 0x62, 0x30, 0x62, 0x34, 0x67,
        0x3B, 0x58, 0x3C, 0x62, 0x3D, 0x62, 0x00, 0x00,
    },
    {
        0x13, 0x94, 0x1E, 0x98, 0x20, 0x99, 0x27, 0x63,
        0x27, 0x64, 0x29, 0x9D, 0x2B, 0x99, 0x2C, 0x9F,
        0x2F, 0x65, 0x33, 0x66, 0x3A, 0x6E, 0x3C, 0x65,
    },
    {
        {
            { 0xE7000000, 0x00000000 },
            { 0xE3001001, 0x00008000 },
            { 0xE3001201, 0x00000000 },
            { 0xE3000C00, 0x00000000 },
            { 0xE200001C, 0x00504240 },
            { 0xFC119623, 0xFF2FFFFF },
            { 0xDF000000, 0x00000000 },
        },
        {
            { 0xE7000000, 0x00000000 },
            { 0xE3001001, 0x00008000 },
            { 0xE3001201, 0x00000000 },
            { 0xE3000C00, 0x00000000 },
            { 0xFC119623, 0xFF2FFFFF },
            { 0xE200001C, 0x00504240 },
            { 0xDF000000, 0x00000000 },
        },
        {
            { 0xE7000000, 0x00000000 },
            { 0xE3001001, 0x00008000 },
            { 0xE3001201, 0x00000000 },
            { 0xE3000C00, 0x00000000 },
            { 0xFC119623, 0xFF2FFFFF },
            { 0xE200001C, 0x00504240 },
            { 0xDF000000, 0x00000000 },
        }
    }
} };

/* Requirements for the sixteen post-battle class changes. */
ClassReq213 D_801E5B98[16] = {
    { 56, 61, 8, 0, 114, 73, 101, 0, 0, 70, 100 },
    { 56, 62, 8, 112, 0, 73, 0, 0, 84, 0, 30 },
    { 56, 57, 1, 0, 0, 0, 0, 61, 81, 25, 75 },
    { 56, 58, 2, 108, 0, 0, 0, 61, 0, 25, 75 },
    { 56, 59, 3, 0, 109, 0, 98, 0, 0, 25, 75 },
    { 56, 60, 4, 0, 0, 0, 98, 0, 81, 25, 75 },
    { 57, 63, 8, 0, 0, 0, 0, 93, 121, 25, 75 },
    { 58, 64, 8, 156, 0, 0, 0, 93, 0, 25, 75 },
    { 59, 65, 8, 0, 157, 0, 130, 0, 0, 25, 75 },
    { 60, 66, 8, 0, 0, 0, 138, 0, 121, 25, 75 },
    { 61, 67, 8, 0, 162, 105, 133, 0, 0, 75, 100 },
    { 62, 68, 8, 160, 0, 105, 0, 0, 124, 0, 25 },
    { 69, 70, 8, 140, 0, 0, 0, 124, 102, 10, 70 },
    { 71, 72, 8, 0, 0, 0, 105, 127, 91, 30, 90 },
    { 75, 76, 8, 139, 138, 0, 90, 0, 0, 0, 60 },
    { 36, 37, 8, 0, 0, 108, 125, 0, 121, 75, 100 },
};
Viewport D_801E5C48 = { { 640, 480, 511, 4 }, { 640, 480, 511, 4 } };
Viewport D_801E5C58 = { { 640, 480, 511, 4 }, { 640, 480, 511, 4 } };
static u8 s_pad_801E5C68[8] = { 0 };
u8 D_801E5C70[] = {
    0x02, 0x05, 0x07, 0x07, 0x07, 0x06, 0x07, 0x07, 0x06, 0x06,
    0x07, 0x08, 0x08, 0x05, 0x05, 0x05, 0x08, 0x06, 0x05, 0x05,
    0x05, 0x05, 0xFF, 0x09, 0x07, 0x05, 0x07, 0x05, 0x04, 0x06,
    0x03, 0x0A, 0x04, 0x07, 0x04, 0x05, 0x05, 0x05, 0x05, 0x05,
    0x05, 0x05, 0x05, 0x05, 0x04, 0x05, 0x05, 0x05, 0x05, 0x05,
    0x08, 0x04, 0x06, 0x05, 0x07, 0x04, 0xFF, 0x06, 0x05, 0x08,
    0x05, 0x05, 0x05, 0x05, 0x03, 0x03, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

/* Paired time and value samples copied by the terminal motion handlers. */
float D_801E5CC0[5] = { 0.0f, 0.16666667f, 0.5f, 0.8333333f, 1.0f };
float D_801E5CD4[5] = { 0.0f, 25.0f, 30.0f, 20.0f, 15.0f };
float D_801E5CE8[7] = { 0.0f, 0.16666667f, 0.33333334f, 0.5f, 0.6666667f, 0.8333333f, 1.0f };
float D_801E5D04[7] = { 0.0f, 30.0f, 20.0f, 10.0f, 5.0f, 2.0f, 0.0f };
float D_801E5D20[7] = { 0.0f, 0.16666667f, 0.33333334f, 0.5f, 0.6666667f, 0.8333333f, 1.0f };
float D_801E5D3C[7] = { 0.0f, 20.0f, 25.0f, 20.0f, 15.0f, 10.0f, 0.0f };
float D_801E5D58[3] = { 0.0f, 0.5f, 1.0f };
float D_801E5D64[3] = { 0.0f, 30.0f, 45.0f };
float D_801E5D70[5] = { 0.0f, 0.16666667f, 0.5f, 0.8333333f, 1.0f };
float D_801E5D84[5] = { 15.0f, 25.0f, 30.0f, 15.0f, 0.0f };
float D_801E5D98[4] = { 0.0f, 0.16666667f, 0.6666667f, 1.0f };
float D_801E5DA8[4] = { 0.0f, 20.0f, 30.0f, 0.0f };
float D_801E5DB8[7] = { 0.0f, 0.16666667f, 0.33333334f, 0.5f, 0.6666667f, 0.8333333f, 1.0f };
float D_801E5DD4[7] = { 0.0f, 15.0f, 20.0f, 30.0f, 25.0f, 10.0f, 0.0f };
float D_801E5DF0[4] = { 0.0f, 0.16666667f, 0.6666667f, 1.0f };
float D_801E5E00[4] = { 0.0f, 30.0f, 45.0f, 0.0f };

typedef double f64;

typedef struct BattleChildSprite {
    u8 pad_00[4];
    s32 field_04;
    s32 field_08;
    s32 field_0C;
    u8 pad_10[0x0C];
    u16 field_1C;
    u16 field_1E;
    u16 field_20;
    u8 pad_22[6];
    u16 field_28;
    u16 field_2A;
    u16 field_2C;
    u8 pad_2E[6];
    u16 field_34;
} BattleChildSprite;

enum {
    BATTLE_ROSTER_CAPACITY = 20,
    SQUAD_MEMBER_COUNT = 5,
    CLASS_FIGHTER = 2,
    CLASS_AMAZON = 4,
    BATTLE_FLAG_PROMOTED = 0x800,
    INVALID_MEMBER_INDEX = 0xFF,
    SOLDIER_RESERVE_OFFSET = 0xC5,
    MAX_LEADER_PROMOTION_BONUS = 99
};

enum {
    EQUIPMENT_SLOT_COUNT = 4,
    INVENTORY_CAPACITY = 0x116,
    INVENTORY_COUNT_LIMIT = 99
};

enum {
    PLAYER_SQUAD_LIMIT = 30,
    BATTLE_RESULT_WIN = 0,
    BATTLE_RESULT_LOSS = 1,
    BATTLE_RESULT_DRAW = 2,
    BATTLE_RESULT_FLAG_FORCE_LOSS = 0x400,
    SQUAD_STATE_SPECIAL_WIN = 7,
    LEADER_EXEMPT_CLASS_FIRST = 81,
    LEADER_EXEMPT_CLASS_COUNT = 3,
    MAX_SQUAD_UNITY = 99
};

extern SoundChannel g_bgm_sound_channel;
extern u8 D_801969B9[];
extern u8 D_801969BA[];
extern u8 D_80191010[];
extern u8 D_80193BD1[][sizeof(CharacterRecord56)];
extern u16 g_player_soldier_hp_table[];
extern u8 D_801936A7;
extern const double D_801E6658;
extern u8 D_801936E0;
extern float D_801976E0;
extern float D_801976EC;
extern u8 D_800EB1F0[];

static const char D_801E6694[20];
static const f64 D_801E66A8 __attribute__((aligned(4)));
static const f64 D_801E66B0 __attribute__((aligned(4)));
static const f64 D_801E66B8 __attribute__((aligned(4)));
static const u8 D_801E66C0[8];
static const u8 D_801E66C8[8];

extern u16 D_800E8100;
extern u16 D_800E8700;
extern u8 D_800E9C12;
extern s32 D_801CE8C4;
extern u8 D_801CE902;
extern s16 D_801CE904[];
extern u8 D_80197207[];

extern u16 D_801939B8[];
extern u8 D_801939CC;
extern u8 D_800E9C0E;
extern u8 D_801CEAAB;
extern u8 D_801CEAAC;
extern u8 D_801CEAAD;
extern u8 D_801CEAAE;
extern u16 D_801D0758;
extern s16 D_801D075A;
extern s16 D_801D075C;
extern s16 D_801D075E;
extern s16 D_801D0760;

int battle_get_clash_flag_08(void);
int battle_get_session_flags(void);
void *battle_roster_lookup_actor(unsigned index);
int battle_side_zero_squad_has_item(int item);
u8 character_find_unused_roster_number(void);
void character_add_to_roster_order(u8 member_index);
int battle_count_soldiers_from_hp(int hp, int max_hp);
int battle_get_soldier_group_hp_capacity(int max_hp, int count);
void battle_actor_prepare_class_poses(u8 *record, int class_id);
void battle_scene_append_primary_node(void *child);
void battle_scene_append_secondary_node(void *child);
void *resource_dma_read(void *buffer, u32 key);
void *resource_free(void *pointer);
int rand(void);
int battle_get_clash_flag_40(void);
int battle_formation_remap_position_by_angle(int position, float angle);
int battle_class_is_undead(int class_id);
int battle_formation_column_to_world_z(int column);
int battle_formation_row_to_world_x(int row);
float func_001FF7EC(short x, short z);
s32 battle_actor_unit_size_is_two(void *record);
void battle_dispatch_state_selector(int state);
u8 *battle_find_side_legion_desc(int side);
void *resource_alloc(unsigned int size);
void battle_build_command_stream(void);
void battle_roster_write_back_members(void);
void func_00208DC8(void *channel, s32 request);
s32 battle_roster_either_side_has_no_eligible_actors(void);
u32 battle_command_next_offset(u32 offset);
s32 event_flag_test(s16);
void func_00054e24(s32, u16, s16, s16, s16, s16, s16, s16, s16, s16);
Panel *func_00055114(s32, u16, s32, s32, s16, s16, s16, s16, s16, s16, s16, s16);
struct Opt1F *battle_get_enabled_attack_option(s32 i);
int sprintf(char *buffer, const char *format, ...);
void *battle_scene_get_cached_resource(s32);
void func_001F913C(Size1F *, s32, s32);
void func_0004ef34(void *, s32, s32);
void panel_draw_selection_cursor(s32, s32);
void func_0020019C(void);
s32 func_0020BFE4(void);

/* === Encounter selection and music === */
#define SQUAD_LEADER(i) (g_squad_records[i].members[0])
#define CLASS(i) (g_scenario_character_records[i].primary_class_id)

/*
 * Return 1 for the special result rules, else 0. Clash bit 0x08 or any
 * session flags veto all matches. The class test reads the primary class
 * of member slot zero in side one's squad, using the 25 byte squad stride.
 */
int battle_is_special_encounter(void)
{
    int class_id = CLASS(SQUAD_LEADER(g_battle_side1_source.squad_index));
    if (battle_get_clash_flag_08() || battle_get_session_flags())
        return 0;
    if (class_id == 0x87)
        return 1;
    if (g_battle_side1_source.squad_index == 31) {
        switch (D_801936A7) {
        case 0x27:
        case 0x2D:
        case 0x2E:
        case 0x2F:
        case 0x34:
        case 0x3C:
            return 1;
        }
    }
    /*
     * Stage 0x3B admits side one squads 30 through 34 here.
     * Squad 30 also qualifies on every other stage after the veto.
     */
    if (D_801936A7 == 0x3B && (unsigned)(g_battle_side1_source.squad_index - 30) < 5)
        return 1;
    return g_battle_side1_source.squad_index == 30;
}

#define PLAY(id) func_0003FC40(&g_bgm_sound_channel, id, 10)

/*
 * Request one track on g_bgm_sound_channel. Class 0x87 always selects 31,
 * even when the special result rules are disabled. For other special cases
 * the first matching pair wins, with track 28 as the fallback.
 */
static void battle_play_bgm(void)
{
    int class_id = CLASS(SQUAD_LEADER((&g_battle_side0_source)[1].squad_index));
    int special = battle_is_special_encounter();
    int i;
    if (class_id == 0x87) {
        PLAY(31);
    } else if (special) {
        /* Both scans use the full byte view because the retail bounds cross the table starts. */
        for (i = 0; (unsigned)i < 22; i++)
            if (D_801936A7 == D_801E5AC0.bytes[i * 2] &&
                class_id == D_801E5AC0.bytes[i * 2 + 1]) {
                PLAY(29);
                return;
            }
        for (i = 0; (unsigned)i < 24; i++)
            if (D_801936A7 == D_801E5AC0.bytes[sizeof(D_801E5AC0.tables.first) + i * 2] &&
                class_id == D_801E5AC0.bytes[sizeof(D_801E5AC0.tables.first) + i * 2 + 1]) {
                PLAY(30);
                return;
            }
        PLAY(28);
    } else {
        int legion_flags = 0x80;
        BattleSideSource *group = &g_battle_side0_source;
        u8 *squads = D_801969BA;
        int offset = 0;
        /*
         * Ordinary track 27 requires a side zero squad match with flag
         * 0x80 set and 0x01 clear. The support lookup requires 0x01 set.
         */
        for (i = 0; i < 10; squads += 11, i++, offset += 11) {
            u8 *slot;
            if ((D_801969B9[offset] & 0x81) == legion_flags) {
                int group_index = group->squad_index;
                slot = squads;
                do {
                    if (*slot == group_index) {
                        PLAY(27);
                        return;
                    }
                } while (++slot < squads + 5);
            }
        }
        PLAY(26);
    }
}

/* === Soldier promotion and squad replacement === */

/*
 * Find the first side zero soldier in roster order, or null. Secondary
 * class 1 qualifies with bits 0, 1 and 12 clear. HP is not tested here.
 */
static inline BattleRosterRecord *find_promotable_soldier(void)
{
    int index;

    for (index = 0; index < BATTLE_ROSTER_CAPACITY; index++) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(index);
        if (!battle_actor_is_absent_or_has_flag_0(actor) &&
            !battle_actor_is_side_one(actor) &&
            !battle_actor_has_flag_1(actor) &&
            !battle_actor_has_flag_12(actor) &&
            battle_actor_secondary_class_is_one(actor)) {
            return actor;
        }
    }
    return 0;
}

/* Return the first unused player slot from 1 through 99, or zero if full. */
static inline int find_empty_player_character_slot_direct(void)
{
    int slot;

    for (slot = 1; slot < CHARACTER_TABLE_CAPACITY; slot++) {
        if (!g_player_character_records[slot].record.primary_class_id) {
            return slot;
        }
    }
    return 0;
}

/* Return the address of the scene pointer that will retain this actor. */
static inline BattleRosterRecord **battle_scene_actor_slot(BattleRosterRecord **slot)
{
    return slot;
}

/* Copy the soldier's first primary child transform to both replacement children at index 0. */
static inline void copy_child_transform(BattleRosterRecord *replacement, BattleRosterRecord *soldier)
{
    ((BattleChildSprite *)replacement->primary_children[0])->field_04 =
        ((BattleChildSprite *)replacement->secondary_children[0])->field_04 =
            ((BattleChildSprite *)soldier->primary_children[0])->field_04;
    ((BattleChildSprite *)replacement->primary_children[0])->field_08 =
        ((BattleChildSprite *)replacement->secondary_children[0])->field_08 =
            ((BattleChildSprite *)soldier->primary_children[0])->field_08;
    ((BattleChildSprite *)replacement->primary_children[0])->field_0C =
        ((BattleChildSprite *)replacement->secondary_children[0])->field_0C =
            ((BattleChildSprite *)soldier->primary_children[0])->field_0C;
    ((BattleChildSprite *)replacement->primary_children[0])->field_1C =
        ((BattleChildSprite *)replacement->secondary_children[0])->field_1C =
            ((BattleChildSprite *)soldier->primary_children[0])->field_1C;
    ((BattleChildSprite *)replacement->primary_children[0])->field_1E =
        ((BattleChildSprite *)replacement->secondary_children[0])->field_1E =
            ((BattleChildSprite *)soldier->primary_children[0])->field_1E;
    ((BattleChildSprite *)replacement->primary_children[0])->field_20 =
        ((BattleChildSprite *)replacement->secondary_children[0])->field_20 =
            ((BattleChildSprite *)soldier->primary_children[0])->field_20;
    ((BattleChildSprite *)replacement->primary_children[0])->field_28 =
        ((BattleChildSprite *)replacement->secondary_children[0])->field_28 =
            ((BattleChildSprite *)soldier->primary_children[0])->field_28;
    ((BattleChildSprite *)replacement->primary_children[0])->field_2A =
        ((BattleChildSprite *)replacement->secondary_children[0])->field_2A =
            ((BattleChildSprite *)soldier->primary_children[0])->field_2A;
    ((BattleChildSprite *)replacement->primary_children[0])->field_2C =
        ((BattleChildSprite *)replacement->secondary_children[0])->field_2C =
            ((BattleChildSprite *)soldier->primary_children[0])->field_2C;
}

/*
 * Promote one soldier, create a player character and save both actors for
 * the phase 8 sequence. The transfer expects a leader, an eligible soldier,
 * room in both rosters and a matching member ID in the fighting squad.
 * The soldier's remaining group goes to reserve. The leader's promotion
 * counter resets even if the scene loop finds no free row.
 */
static void battle_promote_soldier_to_character(void)
{
    BattleRosterRecord *soldier = find_promotable_soldier();
    BattleRosterRecord *leader;
    BattleRosterRecord *replacement;
    CharacterRecord56 *character;
    int destination;
    int gender;
    int record_offset;
    int name_index;
    SquadRecord *squad;
    unsigned index;

    destination = find_empty_player_character_slot_direct();
    leader = battle_roster_find_first_side_zero_with_flag_9();
    gender = g_player_character_records[leader->member_index].record.gender;
    record_offset = destination * (int)sizeof(*character);
    character = (CharacterRecord56 *)(record_offset + (u32)g_player_character_records);
    bzero(character, sizeof(*character));
    /*
     * Item 25 flips the low bit of the leader's gender for class selection.
     * Zero selects Fighter (2). Every other value selects Amazon (4).
     */
    if (battle_side_zero_squad_has_item(25)) {
        gender ^= 1;
    }
    {
        int offset = destination * (int)sizeof(*character);
        CharacterRecord56 *entry = character;

        if (!gender) {
            entry->record.secondary_class_id = CLASS_FIGHTER;
        } else {
            entry->record.secondary_class_id = CLASS_AMAZON;
        }
        /*
         * D_80193BD1 starts at the first primary class ID. Using the byte offset
         * here keeps the class store independent of the secondary class read.
         */
        ((u8 *)D_80193BD1)[offset] =
            entry->record.secondary_class_id =
                ((volatile CharacterRecord56 *)entry)->record.secondary_class_id;
    }

    name_index = destination;
    /*
     * Assign a roster number and grow to the level in player slot zero.
     * This target level comes from the same slot for every fighting squad.
     */
    g_player_character_records[destination].field_34 = character_find_unused_roster_number();
    character_init_stats_to_level(&g_player_character_records[destination].record,
                                  g_player_character_records[0].record.level);
    character_assign_name(0, name_index);
    character_add_to_roster_order(name_index);

    /* A zero primary class marks a free scene row. Reuse the soldier's cell. */
    for (index = 0; (int)index < BATTLE_ROSTER_CAPACITY; index++) {
        unsigned squad_slot;

        replacement = &g_battle_scene_context->roster[index];
        if (replacement->primary_class_id.word) {
            continue;
        }
        battle_roster_init_actor_from_army_member(replacement, destination);
        replacement->formation_row = soldier->formation_row;
        replacement->formation_column = soldier->formation_column;
        battle_roster_setup_actor_at_formation_position(replacement, 0);
        copy_child_transform(replacement, soldier);
        battle_actor_prepare_class_poses((u8 *)replacement, replacement->secondary_class_id.word);
        battle_scene_append_primary_node(replacement->primary_children[0]);
        battle_scene_append_secondary_node(replacement->secondary_children[0]);
        soldier->battle_flags |= BATTLE_FLAG_PROMOTED;
        replacement->battle_flags |= BATTLE_FLAG_PROMOTED;
        ((BattleChildSprite *)replacement->primary_children[0])->field_34 =
            ((BattleChildSprite *)replacement->secondary_children[0])->field_34 = 0;
        /*
         * Let q = floor(max_hp / 3), which must be positive for live
         * soldiers. The count is min(3, ceil(hp / q)). Deduct one and
         * store q times the remaining count as a halfword. For example,
         * 34 of 101 HP counts as two soldiers and leaves 33 HP.
         */
        g_player_soldier_hp_table[soldier->member_index] = soldier->hp =
            battle_get_soldier_group_hp_capacity(soldier->max_hp, battle_count_soldiers_from_hp(soldier->hp, soldier->max_hp) - 1);
        /* Scene +0x6050 and +0x6054 keep both actors for the transition. */
        *battle_scene_actor_slot(&g_battle_scene_context->slot_6050.promoted_soldier) = soldier;
        *battle_scene_actor_slot(&g_battle_scene_context->promoted_replacement) = replacement;

        squad = &g_squad_records[g_battle_side0_source.squad_index];
        for (squad_slot = 0; squad_slot < SQUAD_MEMBER_COUNT; squad_slot++) {
            if (squad->members[squad_slot] == soldier->member_index) {
                break;
            }
        }
        /* The search must succeed. A miss would leave squad_slot at 5. */
        squad->members[squad_slot] = replacement->member_index;
        /*
         * These bases take the original member ID directly. Clear its pool
         * HP and status, then add the count from the actor's remaining HP
         * to reserve_count at byte +0xC5 of the biased HP table.
         */
        g_player_soldier_hp_table[soldier->member_index] = 0;
        D_80191010[soldier->member_index] = 0;
        ((u8 *)g_player_soldier_hp_table)[SOLDIER_RESERVE_OFFSET] +=
            battle_count_soldiers_from_hp(soldier->hp, soldier->max_hp);
        soldier->member_index = INVALID_MEMBER_INDEX;
        break;
    }

    /*
     * Reset promotion progress in field_37, separate from experience.
     * Add 20 to field_36, narrow to a byte, then cap the result at 99.
     */
    g_player_character_records[leader->member_index].field_37 = 0;
    g_player_character_records[leader->member_index].field_36 += 20;
    if (g_player_character_records[leader->member_index].field_36 >= 100) {
        g_player_character_records[leader->member_index].field_36 = MAX_LEADER_PROMOTION_BONUS;
    }
}

/* === Recruitment and equipment accounting === */
/* Return the first player slot with no primary class, starting at 1, or zero when full. */
static inline s32 find_empty_player_character_slot(void)
{
    s32 index;

    for (index = 1; index < CHARACTER_TABLE_CAPACITY; index++) {
        if (g_player_character_records[index].record.primary_class_id == 0) {
            return index;
        }
    }
    return 0;
}

/*
 * Update player equipment counts after copying the scenario record.
 * The transfer searches again by side alone, so it can pick a different
 * actor from battle_roll_persuasion_outcome, which filters status bits.
 * It assumes a side one actor and a free player slot. A full table makes
 * the slot search return zero, and the clear below still runs there.
 */
/* Copy the first side-one actor's scenario member into the player army. */
void battle_recruit_side_one_member(void)
{
    BattleRosterRecord *actor = (BattleRosterRecord *)battle_roster_find_first_side_one();
    CharacterRecord56 *destination;
    InventoryEntry *inventory;
    u16 equipment[EQUIPMENT_SLOT_COUNT];
    u16 *equipment_slots;
    u32 slot;
    s32 destination_index;
    u8 class_id;
    u32 default_equipment;

    destination_index = find_empty_player_character_slot();
    destination = &g_player_character_records[destination_index];
    /*
     * Copy the 0x34 byte scenario prefix into a cleared 0x38 byte player
     * record. Assign its roster number and insert it into roster order.
     */
    bzero(destination, sizeof(*destination));
    bcopy(&g_scenario_character_records[actor->member_index], destination, sizeof(CharacterRecord));
    g_player_character_records[destination_index].field_34 = character_find_unused_roster_number();
    character_add_to_roster_order((u8)destination_index);

    /* Keep the four battle equipment IDs for inventory, including duplicates. */
    equipment[0] = actor->equipment_slot_0;
    equipment[1] = actor->equipment_slot_1;
    equipment[2] = actor->equipment_slot_2;
    equipment[3] = actor->equipment_slot_3;

    /*
     * Use the secondary class for both default lookup keys. A match clears
     * the stored slot to zero. Other slots retain the copied scenario value.
     */
    class_id = actor->secondary_class_id.bytes.low;
    default_equipment = class_get_default_equipment_slot_0(class_id, class_id);
    if (equipment[0] == (u16)default_equipment) {
        g_player_character_records[destination_index].record.equipment_slot_0 = 0;
    }
    class_id = actor->secondary_class_id.bytes.low;
    default_equipment = class_get_default_equipment_slot_1(class_id, class_id);
    if (equipment[1] == (u16)default_equipment) {
        g_player_character_records[destination_index].record.equipment_slot_1 = 0;
    }
    class_id = actor->secondary_class_id.bytes.low;
    default_equipment = class_get_default_equipment_slot_2(class_id, class_id);
    if (equipment[2] == (u16)default_equipment) {
        g_player_character_records[destination_index].record.equipment_slot_2 = 0;
    }
    class_id = actor->secondary_class_id.bytes.low;
    default_equipment = class_get_default_equipment_slot_3(class_id, class_id);
    /* KMC schedules the loop initializer in the final comparison's delay slot. */
    slot = 0;
    if (equipment[3] == (u16)default_equipment) {
        g_player_character_records[destination_index].record.equipment_slot_3 = 0;
    }

    /* Count every nonzero ID from the snapshot, including cleared defaults. */
    equipment_slots = equipment;
    inventory = g_equipment_inventory;
    for (; (u16)slot < EQUIPMENT_SLOT_COUNT; slot++) {
        u16 equipment_id = equipment_slots[(u16)slot];
        u32 inventory_index;

        if (equipment_id == 0) {
            continue;
        }

        inventory_index = inventory_find_equipment_index(equipment_id);
        if ((u16)inventory_index < INVENTORY_CAPACITY) {
            u32 total_count = g_equipment_inventory[(u16)inventory_index].total_count;

            /* Only total_count stops at 99. equipped_count still gains one. */
            if (total_count < INVENTORY_COUNT_LIMIT) {
                u32 updated_total = total_count + 1;

                inventory[(u16)inventory_index].total_count = updated_total;
            }
            inventory[(u16)inventory_index].equipped_count =
                g_equipment_inventory[(u16)inventory_index].equipped_count + 1;
        } else {
            /*
             * Insert into the first empty row with both counts at 1.
             * A full inventory leaves this missing ID unrecorded.
             */
            for (inventory_index = 0; (u16)inventory_index < INVENTORY_CAPACITY; inventory_index++) {
                if (g_equipment_inventory[(u16)inventory_index].equipment_id == 0) {
                    u16 added_equipment = equipment_slots[(u16)slot];

                    g_equipment_inventory[(u16)inventory_index].total_count = 1;
                    g_equipment_inventory[(u16)inventory_index].equipped_count = 1;
                    g_equipment_inventory[(u16)inventory_index].equipment_id = added_equipment;
                    break;
                }
            }
        }
    }
}

/* === Promotion eligibility === */
/*
 * Return 1 if the leader has enough progress and the mode, roster and
 * default equipment checks pass. This phase 8 check has no result test of
 * its own. Reaching 100 points writes 99 before the remaining checks, so
 * a later rejection costs any progress above 99.
 */
static s32 battle_can_promote_soldier_to_character(void) {
    u8 *u = (u8 *)battle_roster_find_first_side_zero_with_flag_9();
    u16 ids[4];
    s32 n;
    s32 i;
    u8 g;
    u8 cl;
    u16 k;
    /*
     * Reject a missing side zero flag 9 leader or one with bit 0 set.
     * The byte at actor +0xF6 is the member index into the player table.
     */
    if (battle_actor_is_absent_or_has_flag_0(u)) {
        return 0;
    }
    if (g_player_character_records[u[0xF6]].field_37 < 100) {
        return 0;
    }
    g_player_character_records[u[0xF6]].field_37 = 99;
    /* In order, reject clash bit 0x08, nonzero session flags and clash bit 0x40. */
    if (battle_get_clash_flag_08()) {
        return 0;
    }
    if (battle_get_session_flags()) {
        return 0;
    }
    if (battle_get_clash_flag_40()) {
        return 0;
    }
    /*
     * Count occupied slots 1 through 99. Even with room left, 94 blocks
     * promotion, as does the specific stage 0x27 and squad 0x1F pairing.
     */
    for (i = 1, n = 0; i < 100; i++) {
        n += g_player_character_records[i].record.primary_class_id != 0;
    }
    if (n >= 94 || (D_801936A7 == 0x27 && g_battle_side1_source.squad_index == 0x1F)) {
        return 0;
    }
    /* Mirror the transfer's item 25 test and Fighter or Amazon choice. */
    g = g_player_character_records[u[0xF6]].record.gender;
    if (battle_side_zero_squad_has_item(0x19)) {
        g ^= 1;
    }
    if (g == 0) {
        cl = 2;
    } else {
        cl = 4;
    }
    /*
     * Require spare stock for each nonzero class default. Repeated IDs
     * see the same counts because this test reserves no equipment.
     */
    ids[0] = class_get_default_equipment_slot_0(cl, cl);
    ids[1] = class_get_default_equipment_slot_1(cl, cl);
    ids[2] = class_get_default_equipment_slot_2(cl, cl);
    ids[3] = class_get_default_equipment_slot_3(cl, cl);
    for (k = 0; k < 4; k++) {
        if (ids[k] != 0) {
            u16 s = inventory_find_equipment_index(ids[k]);
            /* The check uses 0x117. The lookup scans 0x116 rows and misses at 0x1FF. */
            if (s >= 0x117) {
                return 0;
            }
            if (!(g_equipment_inventory[s].total_count > g_equipment_inventory[s].equipped_count)) {
                return 0;
            }
        }
    }
    return 1;
}

/* === Persuasion tables and outcomes === */
/*
 * Return the value for a secondary class from resource 0x31D32C. Header
 * word 0 is a signed byte offset to pairs of class ID and value. The 0xFF
 * row supplies the fallback value. Release the resource after each scan.
 */
static inline int lookup_value(int class_id)
{
    u8 *resource = resource_dma_read(0, 0x31D32C);
    u8 *table = resource + *(s32 *)resource;
    int offset;

    for (offset = 0; table[offset] != 0xFF; offset += 2) {
        if (table[offset] == class_id) {
            break;
        }
    }
    offset = table[offset + 1];
    resource_free(resource);
    return offset;
}

/*
 * Return the base cutoff for leader and target secondary class IDs.
 * Leader ID zero gives 0. Leader table value 99 gives 60 even against 99.
 * Otherwise equal values give 80, a difference of one gives 60, and any
 * larger gap gives 30. Both table reads precede the zero ID check.
 */
static int func_00214750(int first_class, int second_class)
{
    int first = lookup_value(first_class);
    int second = lookup_value(second_class);

    if (!first_class) {
        return 0;
    }
    if (first == 99) {
        return 60;
    }
    if (first == second) {
        return 80;
    }
    if (first - second > 0) {
        if (first - second != 1) {
            return 30;
        }
    } else if (first != second - 1) {
        return 30;
    }
    return 60;
}

/*
 * Look up class_id in the four byte rows at header word 1. Copy any
 * requested fields before freeing the resource. The three payload bytes
 * are the HP reference, trigger percentage and second roll cutoff, in order.
 * A miss reads those same fields from the terminating 0xFF row.
 */
void battle_get_class_persuasion_values(u8 class_id, u8 *first, u8 *second, u8 *third)
{
    u8 *resource = resource_dma_read(0, 0x31D32C);
    u8 *table = resource + ((s32 *)resource)[1];
    int offset;

    for (offset = 0; table[offset] != 0xFF; offset += 4) {
        if (table[offset] == class_id) {
            break;
        }
    }
    if (first) {
        *first = table[offset + 1];
    }
    if (second) {
        *second = table[offset + 2];
    }
    if (third) {
        *third = table[offset + 3];
    }
    resource_free(resource);
}

/*
 * The trigger and roll use this inline copy of the primary class lookup.
 * Keep the row stride, fallback and three optional outputs in sync with
 * battle_get_class_persuasion_values.
 */
static inline void lookup_class_values(u8 class_id, u8 *first, u8 *second, u8 *third)
{
    u8 *resource = resource_dma_read(0, 0x31D32C);
    u8 *table = resource + ((s32 *)resource)[1];
    int offset;

    for (offset = 0; table[offset] != 0xFF; offset += 4) {
        if (table[offset] == class_id) {
            break;
        }
    }
    if (first) {
        *first = table[offset + 1];
    }
    if (second) {
        *second = table[offset + 2];
    }
    if (third) {
        *third = table[offset + 3];
    }
    resource_free(resource);
}

/*
 * Resolve the first side one actor with all four low flag bits clear.
 * battle_update_persuasion_sequence treats 0 as recruitment, 1 as a
 * request for phase 11 and 2 as failure with field_6074 set for row
 * priority. Return 3 if the scan finds no eligible actor. This roll
 * does not repeat the clash or HP threshold test used during a turn.
 */
int battle_roll_persuasion_outcome(void)
{
    BattleRosterRecord *leader;
    int index;
    u8 hp_target, chance;

    /* This override returns the recruit result before the roster scan or either roll. */
    if (D_801936E0) {
        return 0;
    }
    leader = battle_roster_find_first_side_zero_with_flag_9();
    for (index = 0; index < 20; index++) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(index);
        float class_chance, adjustment;
        float roll;

        if (battle_actor_is_absent_or_has_flag_0(actor) || battle_actor_has_flag_1(actor) ||
            battle_actor_has_flag_3(actor) || battle_actor_has_flag_2(actor) ||
            !battle_actor_is_side_one(actor)) {
            continue;
        }
        /* A missing leader gives a zero base but still allows the HP term. */
        class_chance = func_00214750(leader ? leader->secondary_class_id.word : 0,
                                     actor->secondary_class_id.word);
        /*
         * The primary class selects bytes +1 and +3 of its row. Add
         * abs(hp_target - hp / max_hp) * D_801E6658 to the base. Here
         * hp / max_hp is a floating fraction, with no factor of 100.
         * The multiplier is external and the adjustment is stored as float.
         */
        lookup_class_values(actor->primary_class_id.bytes.low, &hp_target, 0, &chance);
        adjustment = __builtin_fabs((double)(hp_target - (float)actor->hp / actor->max_hp)) * D_801E6658;

        /* Neither cutoff is clamped. Equality fails each strict comparison. */
        roll = rand() % 100;
        class_chance += adjustment;
        if (roll < class_chance) {
            return 0;
        }
        /* Only a failed first test consumes a second random draw. */
        roll = rand() % 100;
        if (roll < (float)chance) {
            return 2;
        }
        return 1;
    }
    return 3;
}

/*
 * Return 1 for a side one record with clash bit 0x40, all four low actor
 * bits clear and an integer HP percentage at or below the class threshold.
 * For positive max_hp the division rounds down, so 31 of 101 passes a
 * threshold of 30. Only the middle payload byte enters this test.
 * On success battle_actor_resolve_turn schedules 0x1C and sets field_6088.
 * The menu request for persuasion goes directly to phase 6.
 */
int battle_actor_can_trigger_persuasion(void *record)
{
    BattleRosterRecord *actor = record;
    u8 threshold;

    if (!battle_get_clash_flag_40() || battle_actor_is_absent_or_has_flag_0(actor) ||
        battle_actor_is_side_zero(actor) || battle_actor_has_flag_1(actor) ||
        battle_actor_has_flag_3(actor) || battle_actor_has_flag_2(actor)) {
        return 0;
    }
    lookup_class_values(actor->primary_class_id.bytes.low, 0, &threshold, 0);
    return actor->hp * 100 / actor->max_hp <= threshold;
}

/* === Regeneration candidates and occupied cells === */
/*
 * Return 1 if this side already has a row for member_index, else 0.
 * A row with a primary class still occupies its slot even with bit 0 set.
 */
static inline int already_present(int member_index, int side)
{
    int index;
    for (index = 0; index < 20; index++) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(index);
        if ((side ? battle_actor_is_side_one(actor) : battle_actor_is_side_zero(actor)) &&
            actor->member_index == member_index)
            return 1;
    }
    return 0;
}

/*
 * Place actor at X = (row - 4) * 38 and Z = (column - 1) * 38.
 * The height query takes signed shorts and its result is truncated to int.
 */
static inline void position_actor(BattleRosterRecord *actor)
{
    actor->world_x = battle_formation_row_to_world_x(actor->formation_row);
    actor->world_z = battle_formation_column_to_world_z(actor->formation_column);
    *(int *)actor->world_y_bytes = (int)func_001FF7EC((short)actor->world_x, (short)actor->world_z);
}

/*
 * Stage missing members at zero HP for battle_update_regeneration_sequence.
 * Each side supplies five squad slots. Secondary classes 0x2D through 0x30
 * pass battle_class_is_undead. The first free roster row gets bit 0 set
 * so the later sequence can check the cell before restoring HP.
 * Keep class edits consistent with battle_actor_secondary_class_is_45_to_48.
 */
void battle_roster_stage_regenerating_members(void)
{
    int slot, index;
    CharacterRecord *character = 0;
    for (slot = 0; slot < 5; slot++) {
        unsigned group = g_battle_side0_source.squad_index;
        u8 *squad = (u8 *)&g_squad_records[group];
        u8 *member = squad + slot;
        int position;
        /* member[2] indexes SquadRecord.members at +2. Zero means empty. */
        if (!member[2])
            continue;
        if (group >= 30)
            break;
        character = &g_player_character_records[member[2]].record;
        /*
         * Read positions at +7 in the squad copy at stream +0x82F, then
         * remap by side zero's angle. This side mirrors both grid axes.
         */
        position = battle_formation_remap_position_by_angle(((u8 *)g_battle_command_stream + slot)[0x836], D_801976E0);
        if (!character->hp && battle_class_is_undead(character->secondary_class_id)) {
            u8 *current_member;
            index = 0;
            current_member = member;
            for (; index < 20; index++) {
                BattleRosterRecord *actor = &g_battle_scene_context->roster[index];
                int column = 2 - (u8)((u8)position % 3);
                /* After insertion, already_present prevents a second copy as the scan continues. */
                if (already_present(current_member[2], 0) || actor->primary_class_id.word)
                    continue;
                battle_roster_init_actor_from_army_member(actor, current_member[2]);
                actor->formation_row = 8 - (u8)((u8)position / 3);
                actor->formation_column = column;
                ((u8 *)actor)[0xAC] = 0xFF;
                ((u8 *)actor)[0xAB] = 0xFF;
                /* Clear 0x100 and 0x400 together while marking the actor absent. */
                actor->battle_flags = (actor->battle_flags & ~0x500u) | 1;
                position_actor(actor);
            }
        }
    }

    for (slot = 0; slot < 5; slot++) {
        unsigned group = g_battle_side1_source.squad_index;
        u8 *squad = (u8 *)&g_squad_records[group];
        u8 *member = squad + slot;
        int position;
        if (!member[2])
            continue;
        /*
         * This side expects a scenario squad. Below 30, character keeps
         * its previous value, which can still be null.
         */
        if (group >= 30)
            character = &g_scenario_character_records[member[2]];
        /*
         * The second copy begins at +0x848. Its five positions start at
         * +0x84F and extend beyond the named BattleCommandStream fields.
         */
        position = battle_formation_remap_position_by_angle(((u8 *)g_battle_command_stream + slot)[0x84F], D_801976EC);
        if (!character->hp && battle_class_is_undead(character->secondary_class_id)) {
            u8 *current_member;
            index = 0;
            current_member = member;
            for (; index < 20; index++) {
                BattleRosterRecord *actor = &g_battle_scene_context->roster[index];
                int column = (u8)((u8)position % 3);
                if (already_present(current_member[2], 1) || actor->primary_class_id.word)
                    continue;
                battle_roster_init_actor_from_scenario_member(actor, current_member[2]);
                /* For side one, split the position into row and column without mirroring. */
                actor->formation_row = (u8)((u8)position / 3);
                actor->formation_column = column;
                ((u8 *)actor)[0xAC] = 0xFF;
                ((u8 *)actor)[0xAB] = 0xFF;
                /* Set side bit 0x100, bit 0x400 and the pending actor's bit 0. */
                actor->battle_flags = actor->battle_flags | 0x501;
                position_actor(actor);
                break;
            }
        }
    }
}

/*
 * Return 1 if actor's cell is blocked for regeneration, else 0.
 * Compare against both sides, excluding actor itself. A conflict can
 * also mark another row at +0x68, so even a zero return can change
 * which actors the later roster scan will consider.
 */
s32 battle_roster_check_regeneration_conflicts(u8 *actor)
{
    BattleRosterRecord *unit = (BattleRosterRecord *)actor;
    s32 matches = 0;
    s32 index;
    for (index = 0; index < 20; index++) {
        BattleRosterRecord *other = (BattleRosterRecord *)battle_roster_lookup_actor(index);
        if ((other != 0) & (other != unit)) {
            if (unit->formation_column == other->formation_column) {
                matches += unit->formation_row == other->formation_row;
            }
            /*
             * A present size 2 actor also covers the adjacent columns
             * one row above, level with it and one row below. Only the
             * exact row matches in its own column.
             */
            if (battle_actor_unit_size_is_two((u8 *)other) && !battle_actor_is_absent_or_has_flag_0((u8 *)other)) {
                s32 other_column = other->formation_column;
                s32 column = unit->formation_column;
                if (column == other_column - 1) {
                    matches += unit->formation_row == other->formation_row - 1;
                }
                if (column == other_column + 1) {
                    matches += unit->formation_row == other->formation_row - 1;
                }
                if (column == other_column - 1) {
                    matches += unit->formation_row == other->formation_row;
                }
                if (column == other_column + 1) {
                    matches += unit->formation_row == other->formation_row;
                }
                if (column == other_column - 1) {
                    matches += unit->formation_row == other->formation_row + 1;
                }
                if (column == other_column + 1) {
                    matches += unit->formation_row == other->formation_row + 1;
                }
            }
        }
        if (matches != 0) {
            /* Only candidates with secondary class 45 through 48 act on a match. */
            if (!battle_actor_secondary_class_is_45_to_48(unit)) {
                matches = 0;
                continue;
            }
            /*
             * A present occupant blocks immediately. For an absent occupant
             * the first overlap writes mark 1 and continues. A later overlap
             * with that marked row blocks the candidate.
             */
            if (!battle_actor_is_absent_or_has_flag_0((u8 *)other)) {
                return 1;
            }
            if (*(s32 *)other->target_actor_index_bytes == 1) {
                return 1;
            }
            matches = 0;
            *(s32 *)other->target_actor_index_bytes = 1;
        }
    }
    return 0;
}

/* === Phase entry and battle results === */
/*
 * Return 0 to skip the phase 7 class change check when clash bit 0x08
 * or session flags are set. A leader at zero HP or with bit 1 set also
 * skips it if both class IDs are in 81 through 83. Otherwise return 1,
 * including when the leader lookup is null.
 */
static inline int check_side_zero_leader_eligible(void)
{
    BattleRosterRecord *leader;

    if (battle_get_clash_flag_08() || battle_get_session_flags()) {
        return 0;
    }
    leader = battle_roster_find_first_side_zero_with_flag_9();
    if ((leader && !leader->hp) || battle_actor_has_flag_1(leader)) {
        if ((unsigned)(leader->primary_class_id.word - LEADER_EXEMPT_CLASS_FIRST) < LEADER_EXEMPT_CLASS_COUNT &&
            (unsigned)(leader->secondary_class_id.word - LEADER_EXEMPT_CLASS_FIRST) < LEADER_EXEMPT_CLASS_COUNT) {
            return 0;
        }
    }
    return 1;
}

/*
 * Enter state and reset phase_timer unless a branch dispatches a different
 * phase and returns. Phase 2 initializes combat, 3 selects result music,
 * 7 and 8 gate class changes and promotion, and 9 resolves the battle
 * immediately before requesting phase 5 for rewards.
 * Result codes are relative to side zero. A win is 0, loss 1 and draw 2.
 */
void battle_set_result_phase(int state)
{
    int index;
    int own_count;
    int enemy_count;
    BattleRosterRecord *leader;
    BattleRosterRecord *actor;
    LegionRecord *legion;

    switch (state) {
    case 0:
    case 1:
    case 4:
    case 5:
    case 6:
    case 10:
    case 11:
    case 12:
        break;
    case 2:
        func_000118c4(1, 0x7FFF);
        battle_play_bgm();
        {
            BattleSceneContext *scene = g_battle_scene_context;
            g_battle_command_stream->length = 0;
            scene->field_608D = 0;
        }
        /*
         * Progress starts one point short of the 260 unit threshold
         * in func_0021AE6C. Item 31 changes starting charges from 0 to 3.
         */
        g_battle_scene_context->field_01B0 = 0;
        g_battle_scene_context->field_01AC = 259.0f;
        if (battle_side_zero_squad_has_item(31)) {
            g_battle_scene_context->field_01AC = 259.0f;
            g_battle_scene_context->field_01B0 = 3;
        }
        break;
    case 3:
        /* Track 33 is for wins. Losses and draws share track 32. */
        if (!g_battle_scene_context->result_code) {
            func_0003FC40(&g_bgm_sound_channel, 33, 10);
        } else {
            func_0003FC40(&g_bgm_sound_channel, 32, 10);
        }
        break;
    case 7:
        if (!check_side_zero_leader_eligible()) {
            battle_dispatch_state_selector(3);
            return;
        }
        break;
    case 8:
        /* Failure bypasses promotion and requests the phase 7 check. */
        if (battle_can_promote_soldier_to_character()) {
            battle_promote_soldier_to_character();
        } else {
            battle_dispatch_state_selector(7);
            return;
        }
        break;
    case 9:
        own_count = 0;
        leader = battle_roster_find_first_side_one_with_flag_9();
        enemy_count = 0;
        /*
         * Count occupied rows with masks 0x1000, 0x01 and 0x02 clear.
         * There is no separate current HP comparison in this count.
         */
        for (index = 0; index < BATTLE_ROSTER_CAPACITY; index++) {
            actor = battle_roster_lookup_actor(index);
            if (!actor || battle_actor_has_flag_12(actor) ||
                battle_actor_is_absent_or_has_flag_0(actor) ||
                battle_actor_has_flag_1(actor)) {
                continue;
            }
            if (battle_actor_is_side_zero(actor)) {
                own_count++;
            } else {
                enemy_count++;
            }
        }
        /*
         * A special encounter with a side one leader uses that leader
         * alone. Otherwise an empty side loses and two empty sides draw.
         * With both sides present, field_18 == 7 wins for that squad and
         * two 7s draw. If neither has 7, the lower signed score wins and
         * equal scores draw.
         */
        if (battle_is_special_encounter() && leader) {
            if (!leader->hp || battle_actor_has_flag_1(leader)) {
                g_battle_scene_context->result_code = BATTLE_RESULT_WIN;
            } else {
                g_battle_scene_context->result_code = BATTLE_RESULT_LOSS;
            }
        } else if (!enemy_count && !own_count) {
            g_battle_scene_context->result_code = BATTLE_RESULT_DRAW;
        } else if (!enemy_count && own_count != 0) {
            g_battle_scene_context->result_code = BATTLE_RESULT_WIN;
        } else if (enemy_count != 0 && !own_count) {
            g_battle_scene_context->result_code = BATTLE_RESULT_LOSS;
        } else if (g_squad_records[g_battle_side0_source.squad_index].field_18 !=
                       g_squad_records[g_battle_side1_source.squad_index].field_18 &&
                   g_squad_records[g_battle_side0_source.squad_index].field_18 == SQUAD_STATE_SPECIAL_WIN) {
            g_battle_scene_context->result_code = BATTLE_RESULT_WIN;
        } else if (g_squad_records[g_battle_side0_source.squad_index].field_18 !=
                       g_squad_records[g_battle_side1_source.squad_index].field_18 &&
                   g_squad_records[g_battle_side1_source.squad_index].field_18 == SQUAD_STATE_SPECIAL_WIN) {
            g_battle_scene_context->result_code = BATTLE_RESULT_LOSS;
        } else if (g_squad_records[g_battle_side0_source.squad_index].field_18 ==
                       g_squad_records[g_battle_side1_source.squad_index].field_18 &&
                   g_squad_records[g_battle_side0_source.squad_index].field_18 == SQUAD_STATE_SPECIAL_WIN) {
            g_battle_scene_context->result_code = BATTLE_RESULT_DRAW;
        } else if (g_battle_scene_context->side0_score < g_battle_scene_context->side1_score) {
            g_battle_scene_context->result_code = BATTLE_RESULT_WIN;
        } else if (g_battle_scene_context->side1_score < g_battle_scene_context->side0_score) {
            g_battle_scene_context->result_code = BATTLE_RESULT_LOSS;
        } else {
            g_battle_scene_context->result_code = BATTLE_RESULT_DRAW;
        }
        /*
         * Apply the loss flag first. Forced mode 1 loses, while modes 2
         * and 3 win even when result_flags contains 0x400.
         */
        if (g_battle_scene_context->result_flags & BATTLE_RESULT_FLAG_FORCE_LOSS) {
            g_battle_scene_context->result_code = BATTLE_RESULT_LOSS;
        }
        if (g_battle_scene_context->forced_result_mode) {
            if (g_battle_scene_context->forced_result_mode == 1) {
                g_battle_scene_context->result_code = BATTLE_RESULT_LOSS;
            }
            if (g_battle_scene_context->forced_result_mode == 2) {
                g_battle_scene_context->result_code = BATTLE_RESULT_WIN;
            }
            if (g_battle_scene_context->forced_result_mode == 3) {
                g_battle_scene_context->result_code = BATTLE_RESULT_WIN;
            }
        }
        if (!g_battle_scene_context->result_code) {
            int soldiers;
            BattleRosterRecord *commander;

            /*
             * Use direct legion membership here, independent of the side's
             * support flag. A matching first squad blocks promotion points.
             */
            legion = (LegionRecord *)battle_find_side_legion_desc(0);
            commander = battle_roster_find_first_side_zero_with_flag_9();
            /*
             * Set unity to min(current + 5, 99) for player squads, even if
             * the commander cannot earn promotion points.
             */
            if (g_battle_side0_source.squad_index < PLAYER_SQUAD_LIMIT) {
                int unity = g_squad_records[g_battle_side0_source.squad_index].field_0C + 5;
                if (unity >= 100) {
                    unity = MAX_SQUAD_UNITY;
                }
                g_squad_records[g_battle_side0_source.squad_index].field_0C = unity;
            }
            if (!battle_actor_is_absent_or_has_flag_0(commander) &&
                !battle_actor_has_flag_1(commander) &&
                !battle_get_clash_flag_08() && !battle_get_session_flags() && !battle_get_clash_flag_40() &&
                (!legion || legion->squads[0] != g_battle_side0_source.squad_index)) {
                /*
                 * Count soldiers in secondary class 1 rows even with bit 12
                 * set. The later search for the soldier to replace excludes them.
                 */
                soldiers = 0;
                for (index = 0; index < BATTLE_ROSTER_CAPACITY; index++) {
                    actor = battle_roster_lookup_actor(index);
                    if (battle_actor_is_side_zero(actor) &&
                        !battle_actor_is_absent_or_has_flag_0(actor) &&
                        !battle_actor_has_flag_1(actor) &&
                        battle_actor_secondary_class_is_one(actor)) {
                        /* For max_hp >= 3, count ceil(hp / floor(max_hp / 3)), capped at 3. */
                        soldiers += battle_count_soldiers_from_hp(actor->hp, actor->max_hp);
                    }
                }
                /*
                 * Award 2 per soldier, or 4 with item 24. The addition
                 * stores a byte with no cap at the 100 point threshold.
                 */
                soldiers *= 2;
                if (battle_side_zero_squad_has_item(24)) {
                    soldiers *= 2;
                }
                g_player_character_records[commander->member_index].field_37 += soldiers;
            }
        }
        battle_dispatch_state_selector(5);
        return;
    }

    g_battle_scene_context->result_phase = state;
    g_battle_scene_context->phase_timer = 0;
}

/* === Command generation and interruption === */
/*
 * Rebuild playback commands, then write members back from the restored
 * roster. The snapshot covers the whole scene, but only scene bytes
 * +0x01C4 through +0x56C3 and the stream's resolution_byte are restored.
 * The same sequence occurs at menu entry, retreat, resume and opening.
 */
void func_002158E4(void)
{
    register BattleSceneContext *owner;
    u8 saved_value;
    BattleSceneContext *snapshot;

    snapshot = resource_alloc(sizeof(*snapshot));
    owner = g_battle_scene_context;
    /* KMC scheduling workaround: keep these identical operations in both
     * arms. A full null test propagates zero into the copy argument and
     * leaves a branch; this bit test disappears and preserves retail order.
     * The bit has no inferred meaning, and both paths perform the same work.
     */
    if ((unsigned int)owner & 1) {
        g_battle_command_stream->length = 0;
        bcopy(owner, snapshot, sizeof(*snapshot));
        saved_value = g_battle_command_stream->resolution_byte;
    } else {
        g_battle_command_stream->length = 0;
        bcopy(owner, snapshot, sizeof(*snapshot));
        saved_value = g_battle_command_stream->resolution_byte;
    }

    /* Build the command stream against the current scene. */
    battle_build_command_stream();
    g_battle_command_stream->resolution_byte = saved_value;
    bcopy(snapshot->roster, g_battle_scene_context->roster, sizeof(snapshot->roster));
    bcopy(snapshot->field_1524, g_battle_scene_context->field_1524, sizeof(snapshot->field_1524));
    bcopy(&snapshot->root_node, &g_battle_scene_context->root_node,
                  sizeof(snapshot->root_node) + sizeof(snapshot->field_5134));
    bcopy(snapshot->field_52C0, g_battle_scene_context->field_52C0, sizeof(snapshot->field_52C0));
    g_battle_scene_context->field_56C0 = snapshot->field_56C0;
    resource_free(snapshot);
    battle_roster_write_back_members();
}

/*
 * Request a pause for the menu. Build commands first if the stream is empty.
 * From the current cursor, replace commands beyond wait_limit with skips
 * and turn the start of the final such run into marker 0x41. Enter menu
 * state 2 for that marker. With no marker, defer in state 9 or reset.
 */
static void func_002159D0(void)
{
    s32 cmd_offset;
    s32 selected_offset;
    u32 cmd_type;
    u8 saved_stream_byte;
    BattleSceneContext *allocation;
    BattleSceneContext *snapshot;
    BattleCommandStream *stream_base;
    BattleSceneContext *scene_ctx;
    BattleSceneContext *first_marker_ctx;

    selected_offset = -1;
    if (g_battle_command_stream->length == 0) {
        allocation = resource_alloc(sizeof(*allocation));
        /* Keep the clear as a word-array element for KMC memory classification.
         * Loading the copy owner directly here avoids an intervening store between
         * its temporary load and argument move. The allocator still runs first.
         */
        /* Word 0x205 is the stream length at +0x814. */
        ((s32 *)g_battle_command_stream)[0x205] = 0;
        bcopy(g_battle_scene_context, snapshot = allocation, sizeof(*snapshot));
        saved_stream_byte = g_battle_command_stream->resolution_byte;
        battle_build_command_stream();
        g_battle_command_stream->resolution_byte = saved_stream_byte;
        bcopy(snapshot->roster, g_battle_scene_context->roster, sizeof(snapshot->roster));
        bcopy(snapshot->field_1524, g_battle_scene_context->field_1524, sizeof(snapshot->field_1524));
        bcopy(&snapshot->root_node, &g_battle_scene_context->root_node,
                      sizeof(snapshot->root_node) + sizeof(snapshot->field_5134));
        bcopy(snapshot->field_52C0, g_battle_scene_context->field_52C0, sizeof(snapshot->field_52C0));
        g_battle_scene_context->field_56C0 = snapshot->field_56C0;
        resource_free(snapshot);
        battle_roster_write_back_members();
    }

    /* Skip the scan if a side has no eligible actors or the signed cursor is negative. */
    if (!battle_roster_either_side_has_no_eligible_actors()) {
        for (cmd_offset = (s32)g_battle_command_stream->cursor; cmd_offset >= 0;
             cmd_offset = (s32)battle_command_next_offset((u32)cmd_offset)) {
            stream_base = g_battle_command_stream;
            /*
             * Commands start at stream +0x10. Byte 0 is the type and byte 1
             * is the wait value. A wait at or below the limit drops the pending
             * marker without undoing skips already written.
             */
            cmd_type = stream_base->commands[cmd_offset];
            if (stream_base->wait_limit >= stream_base->commands[cmd_offset + 1]) {
                selected_offset = -1;
                continue;
            }
            if (selected_offset < 0) {
                selected_offset = cmd_offset;
            }
            /* Existing 0x38 skips and 0x41 markers survive this pass. */
            switch (cmd_type) {
            case 0x38:
            case 0x41:
                continue;
            case 0x16:
                /*
                 * Type 0x16 counts bytes after its four byte header. Type 0x38
                 * stores the full span, so include the header in the new length.
                 */
                stream_base->commands[cmd_offset] = 0x38;
                g_battle_command_stream->commands[cmd_offset + 3] += 4;
                break;
            default:
                /*
                 * Three byte commands fit the fixed skip 0x1E. Other types use
                 * 0x38 with the original table size in command byte 3.
                 */
                if (D_801E5C70[cmd_type] == 3) {
                    g_battle_command_stream->commands[cmd_offset] = 0x1E;
                } else {
                    g_battle_command_stream->commands[cmd_offset] = 0x38;
                    g_battle_command_stream->commands[cmd_offset + 3] = D_801E5C70[cmd_type];
                }
                break;
            }
        }
    }

    do {
        if (selected_offset >= 0) {
            /* Playback clears D_801CE8C4 on 0x41, releasing menu state 2. */
            g_battle_command_stream->commands[selected_offset] = 0x41;
            g_battle_command_stream->commands[selected_offset + 1] = g_battle_command_stream->wait_limit;
            /* Preserve the delay of a command already at the playback cursor. */
            if ((s32)g_battle_command_stream->cursor != selected_offset) {
                g_battle_command_stream->commands[selected_offset + 2] = 0;
            }
            first_marker_ctx = g_battle_scene_context;
            first_marker_ctx->field_606E[first_marker_ctx->field_6072] = 2;
        } else {
            /*
             * Deferral requires clash bit 0x08 or session flags, plus a zero
             * at scene +0x6086. A playback restart can advance state 9 to 2.
             */
            if ((!battle_get_clash_flag_08() && !battle_get_session_flags()) ||
                g_battle_scene_context->field_6086 != 0) {
                break;
            }
            scene_ctx = g_battle_scene_context;
            scene_ctx->field_606E[scene_ctx->field_6072] = 9;
        }
        g_battle_scene_context->field_6073 = 0;
        func_00208DC8(D_800EB1F0, 0);
        g_battle_scene_context->field_608C = 1;
        return;
    } while (0);

    g_battle_scene_context->field_606E[0] = 0;
    g_battle_scene_context->field_6072 = 0;
    g_battle_scene_context->field_608C = 0;
}

/* === Player commands and menu states === */
/*
 * Process one update of the menu stack in field_606E. The top index is
 * field_6072, the main cursor is field_6073 and the requested mode is
 * field_608B. These states are independent of result_phase.
 *
 * State 3 offers tactics or persuasion, retreat and an attack option.
 * field_01B0 holds charges and field_01AC holds progress toward the next
 * one. Spending on persuasion, retreat or a changed tactic clears progress
 * only at exactly 260. Confirming an attack option clears both values.
 */
void func_00215CF0(void)
{
    u8 msg_buf[0x100];
    s32 panel_slot;
    s32 menu_x_offset;
    s32 squad_record_offset;
    s32 alloc_size;
    s32 dialog_id;
    s32 box_left;
    s32 box_top;
    s32 menu_top;
    s32 item_slot;
    s32 cursor_slot;
    s32 table_offset;
    s8 selected_row;
    u16 buttons_pressed;
    u16 buttons_repeat;
    u16 item_buttons;
    u16 dpad_repeat;
    u32 panel_selection;
    u32 confirm_selection;
    u8 menu_choice;
    u8 retreat_resolution;
    u8 resume_resolution;
    u8 next_cursor;
    u8 cur_cursor;
    s32 menu_state;
    u8 help_cursor;
    u8 menu_mode;
    BattleSceneContext *scene_ctx_copy;
    BattleSceneContext *scene_ctx_item;
    BattleSceneContext *scene_ctx;
    BattleSceneContext *snapshot_retreat;
    Panel *item_panel;
    BattleSceneContext *snapshot_resume;
    Panel *tactic_panel;
    BattleSceneContext *scene_ctx_use;
    PanelContent *panel_content;

    scene_ctx = g_battle_scene_context;
    menu_state = scene_ctx->field_606E[scene_ctx->field_6072];
    if (menu_state < 2U) {
        /*
         * State 0 prefers 0x8010 for player squads, then accepts 0x2020
         * for the alternate panel. State 1 retries the interrupt request.
         */
        if (menu_state == 0) {
            if ((D_800E8100 & 0x8010) && (g_battle_side0_source.squad_index < 0x1EU)) {
                scene_ctx->field_606E[scene_ctx->field_6072] = 1U;
                g_battle_scene_context->field_608B = 0U;
            } else if (!(D_800E8100 & 0x2020)) {
                D_801CE8C4 = 1;
                return;
            } else {
                g_battle_scene_context->field_606E[g_battle_scene_context->field_6072] = 1;
                g_battle_scene_context->field_608B = 1U;
            }
        }
        func_002159D0();
        return;
    }
    if (menu_state == 2) {
        /*
         * Wait for playback to stop, tick the meter once and write back
         * members. Mode 0 advances to state 3 and mode 1 opens state 11.
         */
        if (D_801CE8C4 == 0) {
            func_0021AE6C(1.0f, 0);
            g_battle_scene_context->field_608C = 0;
            menu_mode = g_battle_scene_context->field_608B;
            if (menu_mode == 0) {
                g_battle_scene_context->field_606E[g_battle_scene_context->field_6072]++;
            } else if (menu_mode == 1) {
                g_battle_scene_context->field_606E[g_battle_scene_context->field_6072] = 0xB;
                func_00055114(0x20003, 0xA, D_800E9C12 == 0, -2, 0x78, 0x75, 0xC8, 0x87, 0x50, 0x6B, 0xF0, 0x91);
            }
            battle_roster_write_back_members();
        }
        return;
    }

    if (menu_state == 3) {
        /*
         * Main menu. Cancel with 0x4000 or cycle three choices with repeat
         * masks 0x0200 and 0x0100. Confirm (0x8000) takes priority over help.
         */
        buttons_pressed = D_800E8100;
        if (buttons_pressed & 0x4000) {
            scene_ctx->field_606E[scene_ctx->field_6072] = 0U;
            g_battle_scene_context->field_6072 = 0U;
            D_801CE8C4 = 1;
            func_00208DC8(D_800EB1F0, 1);
            alloc_size = sizeof(BattleSceneContext);
            goto resume_battle;
        }
        buttons_repeat = D_800E8700;
        if (buttons_repeat & 0x200) {
            next_cursor = scene_ctx->field_6073;
            if (next_cursor == 0) {
                next_cursor = 2;
            } else {
                next_cursor -= 1;
            }
            scene_ctx->field_6073 = next_cursor;
            func_00208DC8(D_800EB1F0, 2);
            return;
        }
        if (buttons_repeat & 0x100) {
            cur_cursor = scene_ctx->field_6073;
            if (cur_cursor < 2U) {
                next_cursor = cur_cursor + 1;
                scene_ctx->field_6073 = next_cursor;
            } else {
                scene_ctx->field_6073 = 0U;
            }
            func_00208DC8(D_800EB1F0, 2);
            return;
        }
        if (buttons_pressed & 0x8000) {
            menu_choice = scene_ctx->field_6073;
            if (menu_choice == 0) {
                /*
                 * Clash bit 0x40 replaces tactics with persuasion. The
                 * phase 6 path spends one charge without a balance check.
                 */
                if (battle_get_clash_flag_40() != 0) {
                    g_battle_scene_context->field_606E[0] = 0;
                    g_battle_scene_context->field_6072 = 0U;
                    func_00208DC8(D_800EB1F0, 0);
                    g_battle_scene_context->field_01B0--;
                    if ((f64)g_battle_scene_context->field_01AC == D_801E66A8) {
                        g_battle_scene_context->field_01AC = 0.0f;
                    }
                    battle_dispatch_state_selector(6);
                    return;
                }
                /* Tactics need a nonzero balance to open. State 4 decides the cost. */
                if (g_battle_scene_context->field_01B0 == 0) {
                    func_00208DC8(D_800EB1F0, 7);
                    return;
                }
                if (panel_find_by_id(0xA) == 0) {
                    menu_x_offset = g_battle_scene_context->field_6073 * 0x12;
                    menu_top = 0x6D;
                    func_00055114(0x20000, 0xA, *(s8 *)&g_battle_scene_context->field_01B4[0xF], -2,
                                  menu_x_offset + 0x85, menu_top, menu_x_offset + 0x97, 0x83,
                                  0x72, 0x55, 0xCE, 0x9B);
                    g_battle_scene_context->field_606E[++g_battle_scene_context->field_6072] = 4;
                    func_00208DC8(D_800EB1F0, 0);
                    return;
                }
            } else if (menu_choice == 1) {
                /*
                 * Retreat tests the balance as unsigned. D_801936E0 selects
                 * a dialog instead of paying two charges and forcing a loss.
                 */
                if ((u32)scene_ctx->field_01B0 < 2U) {
                    func_00208DC8(D_800EB1F0, 7);
                    return;
                }
                if (D_801936E0 != 0) {
                    if (panel_find_by_id(0x10B) == 0) {
                        dialog_id = 0x31033;
                        panel_slot = 0xB;
                        box_top = 0x6D;
                        box_left = (g_battle_scene_context->field_6073 * 0x12) + 0x85;
                        func_00054e24(dialog_id, panel_slot, box_left, box_top, box_left + 0x12, 0x83, 0x1E,
                                      0x1E, 0x122, 0x46);
                        g_battle_scene_context->field_606E[++g_battle_scene_context->field_6072] = 5;
                        func_00208DC8(D_800EB1F0, 0);
                        return;
                    }
                } else {
                    g_battle_scene_context->field_606E[0] = 0;
                    g_battle_scene_context->field_6072 = 0U;
                    func_00208DC8(D_800EB1F0, 0);
                    g_battle_scene_context->field_01B0 -= 2;
                    if ((f64)g_battle_scene_context->field_01AC == D_801E66B0) {
                        g_battle_scene_context->field_01AC = 0.0f;
                    }
                    /* Mode 1 overrides the ordinary result when phase 9 runs. */
                    g_battle_scene_context->forced_result_mode = 1;
                    D_801CE8C4 = (s32)menu_choice;
                    snapshot_retreat = resource_alloc(sizeof(*snapshot_retreat));
                    /* KMC workaround: this word-array clear and direct owner
                     * argument restore retail instruction order at this site.
                     * The allocator still precedes the owner read.
                     */
                    ((s32 *)g_battle_command_stream)[0x205] = 0;
                    bcopy(g_battle_scene_context, snapshot_retreat, sizeof(*snapshot_retreat));
                    retreat_resolution = g_battle_command_stream->resolution_byte;
                    battle_build_command_stream();
                    g_battle_command_stream->resolution_byte = retreat_resolution;
                    bcopy(snapshot_retreat->roster, g_battle_scene_context->roster,
                                  sizeof(snapshot_retreat->roster));
                    bcopy(snapshot_retreat->field_1524, g_battle_scene_context->field_1524,
                                  sizeof(snapshot_retreat->field_1524));
                    bcopy(&snapshot_retreat->root_node, &g_battle_scene_context->root_node,
                                  sizeof(snapshot_retreat->root_node) + sizeof(snapshot_retreat->field_5134));
                    bcopy(snapshot_retreat->field_52C0, g_battle_scene_context->field_52C0,
                                  sizeof(snapshot_retreat->field_52C0));
                    g_battle_scene_context->field_56C0 = snapshot_retreat->field_56C0;
                    resource_free(snapshot_retreat);
                    battle_roster_write_back_members();
                    battle_dispatch_state_selector(1);
                    return;
                }
            } else {
                /* The third choice needs at least three charges by unsigned comparison. */
                item_slot = 0;
                if ((u32)scene_ctx->field_01B0 < 3U) {
                    func_00208DC8(D_800EB1F0, 7);
                    return;
                }
                /*
                 * Start at the first of six rows whose event flag passes, or
                 * slot zero if none passes. Each option occupies six bytes.
                 */
                table_offset = 0;
                g_battle_scene_context->field_57DC = 0;
                do {
                    if (event_flag_test(*(s16 *)((u8 *)D_801CE904 + table_offset)) != 0) {
                        g_battle_scene_context->field_57DC = item_slot;
                        break;
                    }
                    item_slot++;
                    table_offset += 6;
                } while (item_slot < 6);
                scene_ctx_item = g_battle_scene_context;
                /* Open the list with +0x57D8 set to 0xFF and push state 7. */
                *(s32 *)scene_ctx_item->field_57D8 = 0xFF;
                scene_ctx_item->field_606E[++scene_ctx_item->field_6072] = 7;
                func_00208DC8(D_800EB1F0, 0);
                return;
            }
            return;
        }
        if (!(buttons_pressed & 0x1000)) {
            return;
        }
        if (panel_find_by_id(0x10B) != 0) {
            return;
        }
        menu_top = 0x6D;
        help_cursor = g_battle_scene_context->field_6073;
        box_left = (help_cursor * 0x12) + 0x85;
        /* Help IDs follow cursor + 0x32 except for the persuasion entry. */
        if (help_cursor != 0 || battle_get_clash_flag_40() == 0) {
            dialog_id = (g_battle_scene_context->field_6073 + 0x32) | 0x31000;
        } else {
            dialog_id = 0x31035;
        }
        panel_slot = 0xB;
        func_00054e24(dialog_id, panel_slot, box_left, menu_top, box_left + 0x12, menu_top + 0x16, 0x1E, 0x1E,
                      0x122, 0x46);
        g_battle_scene_context->field_606E[++g_battle_scene_context->field_6072] = 5;
        func_00208DC8(D_800EB1F0, 0);
        return;
    }

    if (menu_state == 4) {
        panel_selection = g_panel_list->fieldD4;
        /* The unsigned value 0xFFFFFFFE waits for panel closure in state 6. */
        if (panel_selection == -2U) {
            scene_ctx->field_606E[scene_ctx->field_6072] = 6U;
            return;
        }
        if (panel_selection < 4U) {
            /*
             * Store tactic 0 through 3 at scene +0x01C0. Only a change
             * to the squad byte at stride 0x19 costs one charge.
             */
            *(u32 *)&scene_ctx->field_01B4[0xC] = panel_selection;
            squad_record_offset = g_battle_side0_source.squad_index * 0x19;
            if (D_80197207[squad_record_offset] != panel_selection) {
                D_80197207[squad_record_offset] = (s8)panel_selection;
                g_battle_scene_context->field_01B0--;
                if ((f64)g_battle_scene_context->field_01AC == D_801E66B8) {
                    g_battle_scene_context->field_01AC = 0.0f;
                }
            }
            g_battle_scene_context->field_606E[g_battle_scene_context->field_6072] = 0xA;
            return;
        }
        if ((D_800E8100 & 0x1000) && (panel_find_by_id(0x10C) == 0)) {
            tactic_panel = panel_find_by_id(0x100A);
            if (tactic_panel != 0) {
                panel_slot = 0xC;
                selected_row = (s8)tactic_panel->field22;
                box_left = 0x78;
                dialog_id = (selected_row + 0xF) | 0x32000;
                box_top = (selected_row * 0x14) + 0x5F;
                func_00054e24(dialog_id, panel_slot, box_left, box_top, 0xC8, box_top, 0x1E, 0x1E, 0x122, 0x46);
                g_battle_scene_context->field_606E[++g_battle_scene_context->field_6072] = 5;
                func_00208DC8(D_800EB1F0, 0);
                return;
            }
            g_battle_scene_context->field_6072--;
            return;
        }
        return;
    }
    /*
     * State 5 pops after both dialog panels close. State 6 waits for
     * the tactic panel alone, returning to the previous menu state.
     */
    if (menu_state == 5) {
        if (panel_find_by_id(0x10C) != 0) {
            return;
        }
        if (panel_find_by_id(0x10B) != 0) {
            return;
        }
        g_battle_scene_context->field_6072--;
        return;
    }
    if (menu_state == 6) {
        if (panel_find_by_id(0x100A) != 0) {
            return;
        }
        g_battle_scene_context->field_6072--;
        return;
    }

    if (menu_state == 7) {
        /*
         * State 7 lists options by event flag. Confirmation additionally
         * requires the slot's availability bit in D_801939CC.
         */
        item_buttons = D_800E8100;
        if (item_buttons & 0x8000) {
            if (battle_get_enabled_attack_option((u8)scene_ctx->field_57DC) != 0) {
                *(s32 *)g_battle_scene_context->field_57D8 = 0;
                /*
                 * The high bit keeps slot zero distinct from no request.
                 * battle_build_command_stream reads the low byte, clears the
                 * option's availability bit and consumes this halfword.
                 */
                *(s16 *)g_battle_scene_context->field_6076 = (s16)((u8)g_battle_scene_context->field_57DC | 0x8000);
                func_00208DC8(D_800EB1F0, 0);
                scene_ctx_use = g_battle_scene_context;
                scene_ctx_use->field_6072 = 0U;
                scene_ctx_use->field_01B0 = 0;
                scene_ctx_use->field_01AC = 0.0f;
                g_battle_scene_context->field_606E[g_battle_scene_context->field_6072] = 0;
                alloc_size = sizeof(BattleSceneContext);
                D_801CE8C4 = 1;
                goto resume_battle;
            }
            if (panel_find_by_id(0x10B) == 0) {
                /* The rejection message names the item at ID 0x27 + slot. */
                func_00054e24(0x46077, 0xB, 0x96, 0x28, 0xAA, 0x3C, 0x1E, 0x1E, 0x122, 0x46);
                item_panel = panel_find_by_id(0x10B);
                sprintf((char *)msg_buf, D_801E6694,
                              item_get_name((u8)g_battle_scene_context->field_57DC + 0x27));
                strcpy_0002c950(item_panel->content->text, msg_buf);
                panel_content = item_panel->content;
                panel_content->rows[0] = panel_content->text;
                item_panel->content->field5F5 = 1;
                g_battle_scene_context->field_606E[++g_battle_scene_context->field_6072] = 5;
                func_00208DC8(D_800EB1F0, 9);
                return;
            }
        } else {
            if (item_buttons & 0x4000) {
                /* Cancel drops the pending selection and returns without spending. */
                *(s32 *)scene_ctx->field_57D8 = 0;
                func_00208DC8(D_800EB1F0, 1);
                *(s16 *)g_battle_scene_context->field_6076 = 0;
                g_battle_scene_context->field_6072--;
                return;
            }
            if (item_buttons & 0x1000) {
                if (panel_find_by_id(0x10C) != 0) {
                    return;
                }
                panel_slot = 0xC;
                box_left = 0x96;
                box_top = 0x28;
                /* Byte 2 of each six byte option row supplies the help index. */
                dialog_id = *(u8 *)((u32)&D_801CE902 + (u8)g_battle_scene_context->field_57DC * sizeof(struct Opt1F)) | 0x3F000;
                func_00054e24(dialog_id, panel_slot, box_left, box_top, 0xAA, 0x3C, 0x1E, 0x1E, 0x122, 0x46);
                g_battle_scene_context->field_606E[++g_battle_scene_context->field_6072] = 5;
                func_00208DC8(D_800EB1F0, 0);
                return;
            }
            if (!(D_800E8700 & 0xC00)) {
                return;
            }
            cursor_slot = (u8)g_battle_scene_context->field_57DC;
            table_offset = cursor_slot * 6;
            /*
             * Walk backward for 0x0800 or forward for 0x0400. Wrap across
             * slots 0 through 5 and stop on a passing flag or a full circuit.
             */
            do {
                dpad_repeat = D_800E8700;
                if (dpad_repeat & 0x800) {
                    table_offset -= 6;
                    if (cursor_slot != 0) {
                        cursor_slot--;
                    } else {
                        table_offset = 0x1E;
                        cursor_slot = 5;
                    }
                } else if (dpad_repeat & 0x400) {
                    table_offset += 6;
                    if (cursor_slot < 5) {
                        cursor_slot++;
                    } else {
                        table_offset = 0;
                        cursor_slot = 0;
                    }
                }
                if (event_flag_test(*(s16 *)((u8 *)D_801CE904 + table_offset)) != 0) {
                    break;
                }
            } while ((u8)g_battle_scene_context->field_57DC != cursor_slot);
            if ((u8)g_battle_scene_context->field_57DC == cursor_slot) {
                return;
            }
            func_00208DC8(D_800EB1F0, 2);
            g_battle_scene_context->field_57DC = (s8)cursor_slot;
            return;
        }
        return;
    }
    /*
     * States 8 and 9 do no work here. State 10 resumes after the
     * confirmed tactic's panel closes. State 11 handles the alternate panel.
     */
    if (menu_state == 8) {
        return;
    }
    if (menu_state == 9) {
        return;
    }
    if (menu_state == 10) {
        if (panel_find_by_id(0x100A)) {
            return;
        }
    } else if (menu_state != 11) {
        return;
    } else if (panel_find_by_id(0x100A)) {
        goto alternate_selection;
    } else {
        g_battle_scene_context->field_6072--;
    }
    g_battle_scene_context->field_6072 = 0U;
    g_battle_scene_context->field_606E[g_battle_scene_context->field_6072] = 0;
    alloc_size = sizeof(BattleSceneContext);
    D_801CE8C4 = 1;

resume_battle:
    /* Rebuild from the current choice and restore the same scene span as func_002158E4. */
    snapshot_resume = resource_alloc(alloc_size);
    scene_ctx_copy = g_battle_scene_context;
    /* KMC scheduling workaround: identical operations in both arms.
     * The test disappears; no meaning is assigned to this owner bit.
     */
    if ((u32)scene_ctx_copy & 1) {
        g_battle_command_stream->length = 0;
        bcopy(scene_ctx_copy, snapshot_resume, sizeof(*snapshot_resume));
        resume_resolution = g_battle_command_stream->resolution_byte;
    } else {
        g_battle_command_stream->length = 0;
        bcopy(scene_ctx_copy, snapshot_resume, sizeof(*snapshot_resume));
        resume_resolution = g_battle_command_stream->resolution_byte;
    }
    battle_build_command_stream();
    g_battle_command_stream->resolution_byte = resume_resolution;
    bcopy(snapshot_resume->roster, g_battle_scene_context->roster, sizeof(snapshot_resume->roster));
    bcopy(snapshot_resume->field_1524, g_battle_scene_context->field_1524,
                  sizeof(snapshot_resume->field_1524));
    bcopy(&snapshot_resume->root_node, &g_battle_scene_context->root_node,
                  sizeof(snapshot_resume->root_node) + sizeof(snapshot_resume->field_5134));
    bcopy(snapshot_resume->field_52C0, g_battle_scene_context->field_52C0,
                  sizeof(snapshot_resume->field_52C0));
    g_battle_scene_context->field_56C0 = snapshot_resume->field_56C0;
    resource_free(snapshot_resume);
    battle_roster_write_back_members();
    return;

alternate_selection:
    /*
     * Selections 0 and 1 write 1 and 0 respectively. func_0020BFE4
     * tests this byte when choosing the opening hold duration.
     */
    confirm_selection = g_panel_list->fieldD4;
    if (confirm_selection < 2U) {
        D_800E9C12 = (u8)(confirm_selection == 0);
    }
    return;
}

/* === Menu display lists === */
#define PAIR COMBAT_DRAW_PAIR
#define ACTIVE(slot) event_flag_test(D_801CE900.options[slot].flag)
#define SELECTED_57DC ((u8)g_battle_scene_context->field_57DC)
#define XY(x,y) (COMBAT_DRAW_FIELD((x)*4,12,12) | COMBAT_DRAW_FIELD((y)*4,0,12))
#define RECT(x,y) (0xE4000000 | COMBAT_DRAW_FIELD((x)*4,12,12) | COMBAT_DRAW_FIELD((y)*4,0,12))
#define PAL(image) ((u8 *)(image) + (func_00201E08((image)->unk0[3], (image)->w, (image)->h) + 8))
#define LOAD_PAL(address, count) { \
    PAIR(0xFD100000, (u32)(address)); \
    PAIR(0xE8000000, 0); PAIR(0xF5000100, 0x07000000); \
    PAIR(0xE6000000, 0); PAIR(0xF0000000, count); PAIR(0xE7000000, 0); \
}

/* Draw the open attack option list with bars and a cursor for the selected row. */
static void func_00216A38(void)
{
    s32 widths[6];
    s32 count = 0;
    s32 slot, x, y, top;
    Size1F *bar, *frame, *icons, *marker;
    u8 *tiles;
    s32 tile_offset;

    if (!*(s32 *)g_battle_scene_context->field_57D8)
        return;
    bar = battle_scene_get_cached_resource(0x3A53A0);
    frame = battle_scene_get_cached_resource(0x3A3DD8);
    icons = battle_scene_get_cached_resource(0x3A3B42);
    tiles = battle_scene_get_cached_resource(0x1DF7BF8);
    marker = battle_scene_get_cached_resource(0x3A55CE);
    for (slot = 0; (u32)slot < 6; slot++) {
        if (ACTIVE(slot)) {
            count++;
            widths[slot] = (168 - D_801939B8[slot]) * bar->w / 168;
            if (!((D_801939CC >> slot) & 1) && widths[slot] == bar->w)
                widths[slot] = 0;
        } else {
            widths[slot] = -1;
        }
    }
    x = (320 - frame->w) / 2;
    top = (209 - count * 17) / 2;
    y = top;
    PAIR(0xE7000000, 0);
    LOAD_PAL(PAL(frame), 0x073FC000);
    func_001F8DDC(frame, 0, 0, frame->w, 24, x, y);
    y += 24;
    for (slot = 0; slot < count; slot++, y += 17) {
        func_001F8DDC(frame, 0, 25, frame->w, 17, x, y);
    }
    PAIR(0xE7000000, 0);
    PAIR(0xE200001C, 0x0F0A4000);
    func_001F8DDC(frame, 0, 43, frame->w, 7, x, y);
    PAIR(0xE200001C, 0x00504240);
    PAIR(0xE7000000, 0);

    y = top + 24;
    for (slot = 0; (u32)slot < 6; slot++) {
        if (ACTIVE(slot)) {
            if (SELECTED_57DC == slot) {
                PAIR(0xFA000000, 0x2020FF80);
                PAIR(0xFCFFFFFF, 0xFFFDF6FB);
                PAIR(0xE7000000, 0);
                PAIR(RECT(x + 96, y + 16), XY(x + 6, y));
                PAIR(0xE1000000, 0);
                PAIR(0xF1000000, 0);
                PAIR(0xE7000000, 0);
                PAIR(0xE7000000, 0);
                PAIR(0xFC119623, 0xFF2FFFFF);
                PAIR(0xFA000000, 0xFFFFFFFF);
                break;
            }
            y += 17;
        }
    }
    slot = 0;

    y = top + 24;
    for (; (u32)slot < 6; slot++) {
        if (ACTIVE(slot)) {
            tile_offset = (slot + 40) * 256;
            if (battle_get_enabled_attack_option(slot)) {
                LOAD_PAL(tiles, 0x073FC000);
                PAIR(0xFD500000, (u32)(tiles + tile_offset));
                PAIR(0xF5500000, 0x07000000);
                PAIR(0xE6000000, 0);
                PAIR(0xF3000000, 0x0707F400);
                PAIR(0xE7000000, 0);
                PAIR(0xF5480400, 0);
                PAIR(0xF2000000, 0x0003C03C);
                PAIR(0xE7000000, 0);
                PAIR(RECT(x + 23, y + 16), XY(x + 7, y));
                PAIR(0xE1000000, 0);
                PAIR(0xF1000000, 0x04000400);
                PAIR(0xE7000000, 0);
            } else {
                LOAD_PAL(PAL(icons), 0x0703C000);
                func_001F8DDC(icons, 0, slot * 16, 16, 16, x + 7, y);
            }
            y += 17;
        }
    }

    y = top + 24;
    for (slot = 0; (u32)slot < 6; slot++) {
        if (ACTIVE(slot)) {
            func_0004fe04((u8 *)(SELECTED_57DC == slot ? D_801E66C0 : D_801E66C8));
            func_0004ef34(item_get_name((u16)(slot + 39)), x + 26, y + 1);
            y += 17;
        }
    }

    y = top + 24;
    for (slot = 0; (u32)slot < 6; slot++) {
        if (ACTIVE(slot)) {
            LOAD_PAL(PAL(bar) + slot * 64, 0x073FC000);
            func_001F8DDC(bar, 0, 0, widths[slot], bar->h, x + 104, y + 5);
            y += 17;
        }
    }
    if (g_battle_scene_context->field_6080 & 0x20) {
        y = top + 24;
        for (slot = 0; (u32)slot < 6; slot++) {
            if (ACTIVE(slot)) {
                if (battle_get_enabled_attack_option(slot)) {
                    LOAD_PAL(PAL(marker), 0x0703C000);
                    func_001F913C(marker, x + 110, y + 4);
                }
                y += 17;
            }
        }
    }

    y = top + 24;
    for (slot = 0; (u32)slot < 6; slot++) {
        if (ACTIVE(slot)) {
            if (SELECTED_57DC == slot) {
                panel_draw_selection_cursor(x - 10, y + 3);
                break;
            }
            y += 17;
        }
    }
}

#define SELECTED_6073 (g_battle_scene_context->field_6073)
#define PHASE ((u32)g_battle_scene_context->field_01B0)
#define PALETTE_SIZE(img) func_00201E08((img)->siz, (img)->w, (img)->h)
#define LOAD_PALETTE(img, size, tile) { \
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)(img) + ((size) + 8))); \
    COMBAT_DRAW_PAIR(0xE8000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF0000000, tile); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

/* Draw the command icons and mark costs above the balance using slot + 1. */
void func_0021765C(void)
{
    u32 state = g_battle_scene_context->field_606E[g_battle_scene_context->field_6072];
    if (((state >= 3) & (state != 9)) && state != 11) {
        BattleImageRecord *symbols = battle_scene_get_cached_resource(0x3215D6);
        BattleImageRecord *border = battle_scene_get_cached_resource(0x321B1C);
        BattleImageRecord *caption = battle_scene_get_cached_resource(0x321288);
        s32 slot;
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801E5AC0.tables.setup[0]);
        for (slot = 0; slot < 3; slot++) {
            u32 intensity = SELECTED_6073 == slot ? 255 : 128;
            s32 slot_offset;
            COMBAT_DRAW_PAIR(0xFA000000, intensity << 24 | intensity << 16 | intensity << 8 | 255);
            LOAD_PALETTE(border, PALETTE_SIZE(border), 0x0703C000);
            slot_offset = slot * 18;
            func_001F8DDC((Size1F *)border, 0, 0, 18, 22, 133 + slot_offset, 109);
            LOAD_PALETTE(symbols, PALETTE_SIZE(symbols), 0x073FC000);
            if (battle_get_clash_flag_40()) {
                func_001F8DDC((Size1F *)symbols, slot == 0 ? 48 : slot * 16, 0, 16, 16, 134 + slot * 18, 111);
            } else {
                func_001F8DDC((Size1F *)symbols, slot * 16, 0, 16, 16, 134 + slot * 18, 111);
            }
            if (PHASE < slot + 1) {
                func_001F8DDC((Size1F *)symbols, 64, 0, 16, 16, 134 + (u32)slot * 18, 111);
            }
        }
        if (D_800E9C0E) {
            s32 y = 132;
            s32 size = PALETTE_SIZE(caption);
            s32 x;
            COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
            LOAD_PALETTE(caption, size, 0x0703C000);
            x = 142 + SELECTED_6073 * 18 - caption->w / 2;
            if (battle_get_clash_flag_40()) {
                func_001F8DDC((Size1F *)caption, 0, SELECTED_6073 ? SELECTED_6073 * 13 : 39,
                              caption->w, 13, x, y);
            } else {
                func_001F8DDC((Size1F *)caption, 0, SELECTED_6073 * 13, caption->w, 13, x, y);
            }
        }
    }
    func_00216A38();
}

/* === Opening phase timing === */
/*
 * Advance phase 2 by one tick. Capture both leaders' initial status,
 * fade in over ticks 0 through 15 and hold for 30 or 60 ticks. Build the
 * stream at tick 46 or 76, then request phase 1 once the fade reaches zero.
 * Only the path that stays in the opening increments phase_timer.
 */
void func_00217BA8(void)
{
    s32 transition_frame;
    BattleRosterRecord *side0_leader;
    BattleRosterRecord *side1_leader;
    s32 frame_count;
    s32 hold_duration;
    u16 right_x;
    u16 left_x;
    u16 *timer_x;
    u8 fade_alpha;
    u8 saved_stream_byte;
    u8 state_byte_side0;
    u8 state_byte_side1;
    BattleSceneContext *scene_ctx_fade;
    BattleSceneContext *scene_ctx_slide;
    BattleSceneContext *scene_ctx_copy;
    BattleSceneContext *snapshot;
    BattleSceneContext *scene_ctx_input;
    BattleSceneContext *scene_ctx;

    scene_ctx = g_battle_scene_context;
    if (scene_ctx->phase_timer == 0) {
        D_801D0758 = 0x143;
        D_801D075A = 0x10;
        D_801D075C = -0x83;
        D_801D075E = 0x98;
        D_801D0760 = 0;
        D_801CEAAB = 0;
        D_801CEAAE = 0;
        D_801CEAAD = 0;
        D_801CEAAC = 0;
        /* Record each leader's actor bit 1 as mask 0x04 in its own scene byte. */
        scene_ctx->field_6089 = 0U;
        g_battle_scene_context->field_608A = 0U;
        side0_leader = battle_roster_find_first_side_zero_with_flag_9();
        if ((side0_leader != 0) && (battle_actor_has_flag_1(side0_leader) != 0)) {
            g_battle_scene_context->field_6089 |= 4;
        }
        side1_leader = battle_roster_find_first_side_one_with_flag_9();
        if ((side1_leader != 0) && (battle_actor_has_flag_1(side1_leader) != 0)) {
            g_battle_scene_context->field_608A |= 4;
        }
    }
    frame_count = g_battle_scene_context->phase_timer;
    if (frame_count < 0x10) {
        /* Alpha rises by 12 per tick, reaching 180 on tick 15. */
        D_801CEAAB = (u8)(frame_count * 0xC);
    } else {
        /* D_800E9C12 equal to 1 selects 60 ticks. Otherwise use 30. */
        if (func_0020BFE4() != 0) {
            hold_duration = 0x3C;
        } else {
            hold_duration = 0x1E;
        }
        scene_ctx_slide = g_battle_scene_context;
        timer_x = &D_801D0758;
        left_x = *timer_x;
        left_x += 0xE;
        left_x -= scene_ctx_slide->phase_timer;
        *timer_x = left_x;
        if ((s16)left_x < 0xAA) {
            *timer_x = 0xAAU;
        }
        right_x = D_801D075C;
        right_x -= 0xE;
        right_x += scene_ctx_slide->phase_timer;
        D_801D075C = right_x;
        if ((s16)right_x >= 0x17) {
            D_801D075C = 0x16U;
        }
        transition_frame = hold_duration + 0x10;
        /*
         * Bit 0 skips the normal scene update block during the hold.
         * The rebuild runs on equality with the transition tick only.
         */
        scene_ctx_slide->flags_604C = scene_ctx_slide->flags_604C | 1;
        if (scene_ctx_slide->phase_timer == transition_frame) {
            snapshot = resource_alloc(sizeof(*snapshot));
            scene_ctx_copy = g_battle_scene_context;
            /* KMC needs both arms to keep the scene load after allocation. */
            if ((u32)scene_ctx_copy & 1) {
                g_battle_command_stream->length = 0;
                bcopy(scene_ctx_copy, snapshot, sizeof(*snapshot));
                saved_stream_byte = g_battle_command_stream->resolution_byte;
            } else {
                g_battle_command_stream->length = 0;
                bcopy(scene_ctx_copy, snapshot, sizeof(*snapshot));
                saved_stream_byte = g_battle_command_stream->resolution_byte;
            }
            battle_build_command_stream();
            g_battle_command_stream->resolution_byte = saved_stream_byte;
            bcopy(snapshot->roster, g_battle_scene_context->roster, sizeof(snapshot->roster));
            bcopy(snapshot->field_1524, g_battle_scene_context->field_1524, sizeof(snapshot->field_1524));
            bcopy(&snapshot->root_node, &g_battle_scene_context->root_node,
                          sizeof(snapshot->root_node) + sizeof(snapshot->field_5134));
            bcopy(snapshot->field_52C0, g_battle_scene_context->field_52C0, sizeof(snapshot->field_52C0));
            g_battle_scene_context->field_56C0 = snapshot->field_56C0;
            resource_free(snapshot);
            battle_roster_write_back_members();
            func_0020019C();
        }
        scene_ctx_fade = g_battle_scene_context;
        if (transition_frame < scene_ctx_fade->phase_timer) {
            /* After the transition, clear bit 0 and subtract 5 from alpha down to zero. */
            fade_alpha = D_801CEAAB;
            *(s32 *)&scene_ctx_fade->flags_604C &= ~1;
            D_801D0760 = 1;
            if (fade_alpha < 5U) {
                D_801CEAAB = 0U;
            } else {
                D_801CEAAB = (u8)(fade_alpha - 5);
            }
            if (D_801CEAAB == 0) {
                battle_dispatch_state_selector(1);
                return;
            }
        }
    }
    scene_ctx_input = g_battle_scene_context;
    /*
     * From tick 16, states 2 and 9 block either menu request.
     * Only the 0x8010 route requires a squad index below 30.
     */
    if (scene_ctx_input->phase_timer >= 0x10) {
        if (D_800E8100 & 0x8010) {
            state_byte_side0 = scene_ctx_input->field_606E[scene_ctx_input->field_6072];
            if (((state_byte_side0 != 2) & (state_byte_side0 != 9)) && (g_battle_side0_source.squad_index < 0x1EU)) {
                scene_ctx_input->field_606E[scene_ctx_input->field_6072] = 1U;
                g_battle_scene_context->field_608B = 0;
                func_002159D0();
                g_battle_scene_context->phase_timer++;
                return;
            }
        }
        if (D_800E8100 & 0x2020) {
            state_byte_side1 = g_battle_scene_context->field_606E[g_battle_scene_context->field_6072];
            if ((state_byte_side1 != 2) & (state_byte_side1 != 9)) {
                g_battle_scene_context->field_606E[g_battle_scene_context->field_6072] = 1U;
                g_battle_scene_context->field_608B = 1;
                func_002159D0();
            }
        }
    }
    g_battle_scene_context->phase_timer = g_battle_scene_context->phase_timer + 1;
}

/* This row starts four bytes before an eight-byte boundary. The linked
 * doubles are eight-byte aligned. Late initializers keep KMC using named loads. */
static const char D_801E6694[20] = "%s cannot be used.";
static const f64 D_801E66A8 __attribute__((aligned(4))) = 260.0;
static const f64 D_801E66B0 __attribute__((aligned(4))) = 260.0;
static const f64 D_801E66B8 __attribute__((aligned(4))) = 260.0;
static const u8 D_801E66C0[8] = "{C6}";
static const u8 D_801E66C8[8] = "{C14}";
