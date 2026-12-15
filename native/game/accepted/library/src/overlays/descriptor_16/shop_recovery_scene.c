/*
 * Paid recovery for the squad selected on side zero. Each of the five slots pairs a
 * scene actor in D_8022D134 with a persistent character or soldier pool pointer in
 * D_8022D150. The extra actor at scene index 0 supplies the dialogue position and
 * starts the effect.
 *
 * For prices, edit D_8022C5CC or the additions and rounding in
 * shop_recovery_calculate_fee. The menu checks affordability, dialogue state 0x11A
 * formats the quote and 0x122 charges Goth. Only state 0x12E applies the treatment,
 * after the effect finishes. Keep the selected squad slot stable across those steps.
 *
 * D_8022C5C0 holds scene state and fade values. Its dialogue task coordinates
 * separate menu and scroll tasks. A message number belongs to the
 * callback receiving it.
 */

#include "common/bcopy.h"
#include "game/dialogue_inserts.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/battle_scene.h"
#include "game/boot_command_stream.h"
#include "game/class_field_lookups.h"
#include "game/combat_draw_commands.h"
#include "game/combat_selector.h"
#include "game/ovl04_window_records.h"
#include "game/ovl16_callbacks.h"
#include "game/ovl16_members.h"
#include "game/ovl16_task.h"
#include "game/scene_projection.h"
#include "game/sound_channel_services.h"
#include "game/sound_channel_table.h"

typedef BattleRosterRecord RosterRow;

typedef struct {
    u8 unk00[0x36];
    u16 items[4];
    u8 unk3E[2];
    u32 flags;
    u8 unk44[4];
    s32 unk48;
    s32 cls;
    u8 unk50[4];
    s32 unk54;
    s32 unk58;
    u8 unk5C[0x14];
    s32 actsMax;
} BattleUnit;

typedef struct {
    f32 x;
    f32 y;
} Scroll27;

typedef struct {
    u8 unk0[8];
    u8 unk8;
} Flags27A;

typedef struct {
    s32 m[16];
} Mtx27;

typedef struct {
    s16 v[8];
} Vtx27;

typedef struct {
    void *p0;
    void *p4;
    Mtx27 *mtx;
    void *pC;
    Vtx27 *vtx;
} FbSet27;

typedef struct {
    u8 *spr;
    u8 unk04[0x2C];
    u8 *spr2;
    u8 unk34[0x50];
    s16 transX;
    s16 transY;
    s16 scaleX;
    s16 scaleY;
    u8 unk8C[0x14];
} Battle27;

typedef struct {
    s16 vscale[4];
    s16 vtrans[4];
} Vp27;

typedef struct {
    Task27 *menu;
    Task27 *scroll;
} MenuChildren;

typedef struct {
    BattleRosterRecord *base;
    BattleRosterRecord *target;
    u8 source[2];
    u8 destination[2];
    s16 code;
} Effect;

typedef struct {
    Ovl16State base;
    u8 saved_14;
    u8 pad_15[3];
    f32 x, y, z;
    u8 pad_24[4];
    Effect effect;
} Ovl16Context;

typedef struct {
    u8 pad_00[0x1C];
    u16 field_1C;
    u8 pad_1E[0x16];
    s16 alpha;
    u8 pad_36[0x5E];
    s32 alphaStep;
} EffectChild;

typedef struct {
    u8 pad_00[0x84];
    s32 duration;
    u8 pad_88[4];
    s32 counter;
    u8 pad_90[8];
    s32 x, y;
} EffectActor;

typedef struct {
    u8 prefix[0x1C4];
    BattleRosterRecord first;
    BattleRosterRecord members[5];
} SceneRows;

extern BattleRosterRecord *D_8022D134[];
extern u8 D_80193BD3;

/* === Class prices === */

/*
 * One coefficient per primary class from 1 through 0x61, twelve entries per full
 * line. Class 1 and soldiers use index zero. Zero coefficients can yield a free
 * treatment. There is no upper bound check at the lookup.
 */
static s32 D_8022C5CC[] = {
    1, 5, 0, 6, 10, 10, 11, 10, 8, 12, 5, 11,
    10, 11, 11, 13, 11, 9, 15, 22, 15, 19, 16, 13,
    21, 11, 18, 15, 16, 16, 17, 14, 47, 25, 26, 24,
    30, 33, 8, 16, 15, 26, 28, 28, 4, 4, 5, 8,
    26, 5, 10, 13, 3, 15, 10, 8, 13, 13, 13, 13,
    14, 14, 19, 19, 19, 19, 20, 20, 13, 18, 13, 18,
    15, 20, 13, 18, 0, 15, 21, 26, 0, 0, 0, 14,
    19, 14, 20, 33, 32, 18, 19, 23, 23, 30, 26, 26,
    30,
};

static u8 s_pad_8022C750[76] = { 0 };
static s32 s_values_8022C79C[8] = { 15, 16, 15, 17, 16, 22, 26, 23 };
static u8 s_pad_8022C7BC[164] = { 0 };
static Vp27 D_8022C860 = { { 640, 480, 511, 4 }, { 640, 480, 511, 4 } };
static Vp27 D_8022C870 = { { 640, 480, 511, 0 }, { 640, 480, 511, 0 } };
static s16 D_8022C880[8] = { 303, 304, 0, 0, 0, 0, 0, 0 };
static void *D_8022C890 = 0;
static u8 s_pad_8022C894[12] = { 0 };

extern BattleRosterRecord *D_8022D130[];
int battle_scene_run_secondary_child_callbacks(void *descriptor);
extern u8 g_player_character_records[];
extern Scroll27 D_801D0774;
extern s32 D_800C6D60;
extern s8 *D_800C47F0[];
extern u16 D_800E9BE4[];
extern u8 D_8022C5C4;
extern u8 D_801976DA;
extern u8 D_800E9C0A[];
extern f32 D_801CE8EC;
extern f32 D_801CE8F0;
extern f32 D_801CE8F4;
extern s32 D_801CEAB0;
extern CombatDrawCommand *gTitleCardDisplayListCursor;
extern Battle27 D_801D0770;
extern u16 gCardMatrixCount;
extern u16 D_800E79E0;
extern Mtx27 *D_801969B0;
extern Vtx27 *D_80197178;
extern u8 D_801CEAA8;
extern u8 D_801CEAA9;
extern u8 D_801CEAAA;
extern s32 D_8022C5C8;

static u16 D_8022D0F0;
static s16 D_8022D0F2;

s32 D_8022D0E4;
Task27 *D_8022D148;
u8 *D_8022D150[5];

extern u32 g_player_goth;
extern SoundChannel g_bgm_sound_channel;
extern u8 D_800EB1F0[];
extern char D_8022D0D0[];
extern char D_8022CBA0[];

u8 class_get_leadership(int, int);
void battle_scene_append_primary_node(void *);
void battle_scene_append_secondary_node(void *);
void battle_actor_advance_child_poses(void *);
void battle_actor_apply_class_33_peer_attack_bonus(BattleUnit *, BattleUnit *);
u16 battle_actor_find_weapon(void *);
int battle_actor_has_flag_10(void *record);
s32 func_002015C8(s32, s32, s32, s32);
void func_00207658(s32 *, s32 *, s32 *, s32 *, s32 *, u32);
void func_002073CC(s32, s32);
void *battle_roster_lookup_actor(unsigned int actor_index);
s32 ui_set_scroll_window(s32 callback, s16 x, s16 y, s16 height, u16 flags);
void *resource_alloc(unsigned int size);
void func_0004ef18(void);
void func_001FB32C(void);
void func_001FFA8C(void);
void func_001FFAD0(void);
void battle_art_load_scene_tables(void);
void func_00204F24(void);
void func_00205220(void);
void func_00205760(s32 n);
void func_002057A0(void);
void func_0025FBE0(void);
void shop_recovery_load_menu_resources(void);
void *resource_free(void *p);
void battle_art_free_scene_tables(void);
void func_0003fcfc(void);
void func_0025FC48(void);
void func_001FF108(void);
void battle_scene_release_cached_resources(void);
void func_00205228(void);
void func_00204F2C(void);
void func_002057DC(void);
void shop_recovery_free_menu_resources(void);
s32 func_001F8DC4(void);
s32 func_001F8DD0(void);
void func_001FC3BC(u8 *o);
typedef struct { u8 *img; } ImgRef1F8;
void func_001FEA1C(ImgRef1F8 *pp);
void func_001FED0C(ImgRef1F8 *pp);
void func_00263050(void);
void func_00262F50(u16 a);
void func_001F8BDC(u8 a);
void func_001F3790(void);
void func_002806F8(void);
int sprintf(char *, const char *, ...);
Task27 *shop_recovery_create_scroll_task(void);
Task27 *shop_recovery_create_menu_task(void);
s16 shop_recovery_get_selected_slot(void *);
s32 func_0005c110(s32);
void func_0005c090(s32, s32);
void shop_recovery_open_confirmation(s16);
s32 shop_recovery_poll_confirmation(void);
void func_0025FC94(s32, u8 *, u8 *, u8 *);
void func_0003fd74(SoundChannel *channel, s32 value);
void func_001FFE80(void);
void battle_scene_sort_draw_queue(void);
void func_0025FCB4(void);
void func_0020F3D4(void);

static void func_0027CD40(void);
static void func_0027CDE0(void);
static void func_0027CE10(void);

/* === Squad slots and persistent treatment === */

/*
 * Return zero for a member ID below 100. IDs 100 through 219 give soldier numbers 1
 * through 120, one above the corresponding BattleSoldierPool index.
 */
inline s32 shop_recovery_get_soldier_number(s16 slot) {
    SquadRecord *sq = &g_squad_records[g_battle_side0_source.squad_index];
    u8 m = sq->members[slot];
    if (m < 100) {
        return 0;
    }
    return m - 99;
}

/*
 * For occupied slot i, return the class name for secondary class 1 or the name at
 * the start of the persistent record for other classes.
 */
const u8 *shop_recovery_get_display_name(s16 i) {
    if (D_8022D134[i]->secondary_class_id.word == 1) {
        return class_get_name(1, 1);
    }
    return D_8022D150[i];
}

/*
 * Return the slot fee in Goth, zero when no rate applies or -1 for a missing
 * pointer. Multiply the class coefficient by the member level plus 27 for revival or
 * 4 for petrification. Round to the nearest ten, rounding a final 5 up.
 *
 * For example, class 2 at level 10 costs 5 times 37 for revival, rounded from 185 to
 * 190 Goth. The same class and level cost 70 for petrification.
 */
s32 shop_recovery_calculate_fee(s16 slot)
{
    u8 *primary = 0;
    u8 *secondary = 0;
    s16 member;
    SquadRecord *squad;
    u8 encoded;
    s16 level = 0;
    s32 amount = 0;
    s32 rate = 0;
    s32 remainder;

    if (D_8022D150[slot] == 0) {
        return -1;
    }
    squad = &g_squad_records[g_battle_side0_source.squad_index];
    encoded = squad->members[slot];
    if (encoded < 100) {
        member = 0;
    } else {
        member = encoded - 99;
    }
    /*
     * An encoded soldier selects the shared pool. Other slots point
     * to individual records.
     */
    if (member == 0) {
        primary = D_8022D150[slot];
    } else {
        secondary = D_8022D150[slot];
    }
    if (primary != 0) {
        /*
         * Character status is at +0x33. Zero HP at +0x18 overrides
         * the petrification rate.
         */
        if (primary[0x33] & 4) {
            rate = 4;
        }
        if (*(u16 *)(primary + 0x18) == 0) {
            rate = 27;
        }
        /*
         * Despite the local names, level reads primary class and amount
         * reads character level.
         */
        level = primary[0x11];
        amount = primary[0x13];
    } else if (secondary != 0) {
        /*
         * With a one based member number, +0xF3 reaches status_flags
         * at +0xF4 for soldier 1.
         */
        if ((secondary + member)[0xF3] & 4) {
            rate = 4;
        }
        /*
         * Soldiers use the level of player row 0 at +0x13 and only
         * pay for petrification.
         */
        level = 1;
        amount = D_80193BD3;
    }
    if (rate == 0) {
        return 0;
    }
    /* Convert the class ID to a table index, leaving zero at index zero. */
    if (level > 0) {
        level--;
    }
    rate = D_8022C5CC[level] * (amount + rate);
    remainder = rate % 10;
    if (remainder >= 5) {
        rate -= remainder;
        return rate + 10;
    }
    return rate - remainder;
}

/*
 * Return 1 for a fallen character, 2 for petrification, 0 for neither and -1 for no
 * record. Character HP takes priority. Soldier HP is never tested here.
 */
s32 shop_recovery_get_treatment_kind(s16 slot)
{
    u8 *primary = 0;
    u8 *secondary = 0;
    s16 member;
    SquadRecord *squad;
    u8 encoded;

    if (D_8022D150[slot] == 0) {
        return -1;
    }
    squad = &g_squad_records[g_battle_side0_source.squad_index];
    encoded = squad->members[slot];
    if (encoded < 100) {
        member = 0;
    } else {
        member = encoded - 99;
    }
    if (member == 0) {
        primary = D_8022D150[slot];
    } else {
        secondary = D_8022D150[slot];
    }
    if (primary != 0) {
        if (*(u16 *)(primary + 0x18) == 0) {
            return 1;
        }
        if (primary[0x33] & 4) {
            return 2;
        }
    } else if (secondary != 0 && ((secondary + member)[0xF3] & 4)) {
        return 2;
    }
    return 0;
}

/*
 * Apply the selected treatment to persistent data and the scene copy. Revive
 * characters at 1 HP and independently remove petrification, so one payment can
 * clear both conditions. Soldiers keep their HP. This routine does not charge Goth.
 */
void shop_recovery_apply_treatment(s16 slot)
{
    u8 *primary = 0;
    u8 *secondary = 0;
    s16 member;
    SquadRecord *squad;
    u8 encoded;
    BattleRosterRecord *record;
    s16 index;

    if (D_8022D150[slot] == 0) {
        return;
    }
    squad = &g_squad_records[g_battle_side0_source.squad_index];
    encoded = squad->members[slot];
    if (encoded < 100) {
        member = 0;
    } else {
        member = encoded - 99;
    }
    if (member == 0) {
        primary = D_8022D150[slot];
    } else {
        secondary = D_8022D150[slot];
    }
    record = D_8022D134[slot];
    if (primary != 0) {
        if (*(u16 *)(primary + 0x18) == 0) {
            *(u16 *)(primary + 0x18) = 1;
            record->hp = 1;
        }
        /*
         * Persistent status mask 4 corresponds to battle_flags
         * mask 2 on the scene actor.
         */
        if (primary[0x33] & 4) {
            primary[0x33] &= ~4;
            record->battle_flags &= ~2;
        }
    } else if (secondary != 0 && ((secondary + member)[0xF3] & 4)) {
        (secondary + member)[0xF3] &= ~4;
        record->battle_flags &= ~2;
    }
    /* Send pose 0x25 to each present primary child of the treated actor. */
    for (index = 0; (u16)index < 3; index++) {
        if (record->primary_children[index] != 0) {
            func_001F0E64((Func001F0E64Record *)((u8 *)record->primary_children[index] + 0x44), 0x25);
        }
    }
}

/* === Recovery actors === */

/* Map a side zero slot to the same one based soldier number used for pool offsets. */
static inline s16 member_part(s16 slot)
{
    SquadRecord *squad = &g_squad_records[g_battle_side0_source.squad_index];
    u8 id = squad->members[(s16)slot];
    s16 part;
    if (id < 100) part = 0;
    else part = id - 99;
    return part;
}

/*
 * Build the extra actor followed by five squad slots, preserving gaps. For player
 * squads, bind each occupied slot to its source data and prepare the actor children
 * and shared resources for drawing.
 */
void shop_recovery_build_scene_roster(void)
{
    s32 classes[18];
    s32 variants[18];
    u32 keys[18];
    s32 tags[18];
    s32 flagsA[18];
    s32 flagsB[18];
    s32 member_slot;
    u32 actorIndex = 0;
    s32 final_actor_index;
    s32 child_index;
    s32 special;
    SquadRecord *squad;
    RosterRow *actor;
    RosterRow *candidate;
    RosterRow *current;
    u32 count;
    u32 actor_or_resource_index;
    u32 index;
    u32 shift;
    u32 key;
    s32 tag;
    s32 resource_flag_a;
    s32 resource_flag_b;
    u32 run;

    BattleSceneContext *scene = g_battle_scene_context;
    BattleSceneContext *rosterBase;
    scene->root_node.callback = battle_scene_run_secondary_child_callbacks;
    scene->root_node.coord_x = -4560;
    scene->root_node.coord_y = -4560;
    scene->root_node.coord_z = -4560;
    battle_scene_append_primary_node(&scene->root_node);
    rosterBase = g_battle_scene_context;
    /*
     * Scene index 0 uses class 77, equipment 123 and 1 HP.
     * Patients begin at index 1.
     */
    actor = D_8022D130[actorIndex] = rosterBase->roster;
    bzero(actor, sizeof(*actor));
    actor->member_index = 0;
    actor->primary_class_id.word = 77;
    actor->level = 1;
    actor->secondary_class_id.word = 77;
    actor->max_hp = 1;
    actor->hp = 1;
    actor->strength = 1;
    actor->vitality = 1;
    actor->intelligence = 1;
    actor->mentality = 1;
    actor->agility = 1;
    actor->dexterity = 1;
    actor->element = 1;
    actor->luck = 1;
    actor->alignment = 1;
    actor->equipment_slot_0 = 123;
    actor->equipment_slot_1 = 0;
    actor->equipment_slot_2 = 0;
    actor->equipment_slot_3 = 0;
    actor->experience = 0;
    actor->battle_flags |= 0x200;
    D_8022D130[actorIndex]->battle_flags |= 0x100;
    D_8022D130[actorIndex]->formation_column = 0;
    D_8022D130[actorIndex]->formation_row = 0;
    battle_roster_setup_actor_at_formation_position(D_8022D130[actorIndex], 0);
    for (child_index = 0; child_index < 3; child_index++) {
        if (D_8022D130[actorIndex]->primary_children[child_index]) battle_scene_append_primary_node(D_8022D130[actorIndex]->primary_children[child_index]);
        if (D_8022D130[actorIndex]->secondary_children[child_index]) battle_scene_append_secondary_node(D_8022D130[actorIndex]->secondary_children[child_index]);
    }
    special = 0;
    actorIndex++;
    for (member_slot = 0; member_slot < 5; member_slot++, actorIndex++) {
        u8 position;
        s16 part;
        squad = &g_squad_records[g_battle_side0_source.squad_index];
        /*
         * Keep both pointer lists aligned with the original slots
         * even for an empty member.
         */
        if (squad->members[member_slot] == 0) {
            D_8022D150[member_slot] = 0;
            D_8022D130[actorIndex] = 0;
            continue;
        }
        *(RosterRow *volatile *)&D_8022D130[actorIndex] = &g_battle_scene_context->roster[actorIndex];
        /* The first side's index overlaps the squad selector at 0x801976DC. */
        if (g_battle_clash_descriptor.side0.squad_index < 30) {
            part = member_part(member_slot);
            /*
             * Characters have a 0x38 byte stride. All soldiers refer
             * to the same pool base.
             */
            D_8022D150[member_slot] = part == 0 ?
                g_player_character_records + squad->members[member_slot] * 0x38 : (u8 *)&g_player_soldier_pool;
        }
        position = squad->positions[member_slot];
        /*
         * Override the first slot only for display. The stored squad
         * position is unchanged.
         */
        if (member_slot == 0) position = 7;
        part = member_part(member_slot);
        if (part == 0) {
            if (g_battle_side0_source.squad_index < 30) battle_roster_init_actor_from_army_member(D_8022D130[actorIndex], squad->members[member_slot]);
            D_8022D130[actorIndex]->battle_flags &= ~0x500;
            D_8022D130[actorIndex]->formation_column = 2 - (u8)(position % 3);
            D_8022D130[actorIndex]->formation_row = 8 - (u8)(position / 3);
            battle_roster_setup_actor_at_formation_position(D_8022D130[actorIndex], 0);
            /*
             * Once set, special is passed to subsequent soldier
             * setup calls in this loop.
             */
            if (battle_actor_has_flag_9(D_8022D130[actorIndex]) &&
                class_get_leadership(D_8022D130[actorIndex]->primary_class_id.bytes.low,
                               D_8022D130[actorIndex]->secondary_class_id.bytes.low) == 2) special = 1;
        } else {
            u8 *member;
            /*
             * Start from the row 0 template and substitute the encoded
             * member ID and pool values.
             */
            if (g_battle_side0_source.squad_index < 30) battle_roster_init_actor_from_army_member(D_8022D130[actorIndex], 0);
            member = D_8022D150[member_slot];
            D_8022D130[actorIndex]->battle_flags &= ~0x500;
            D_8022D130[actorIndex]->formation_column = 2 - (u8)(position % 3);
            D_8022D130[actorIndex]->formation_row = 8 - (u8)(position / 3);
            D_8022D130[actorIndex]->member_index = squad->members[member_slot];
            /*
             * For part 1, HP starts at +4 and status at +0xF4. All
             * slots share max HP at +2.
             */
            D_8022D130[actorIndex]->hp = *(u16 *)((s32)member + ((s32)part << 1) + 2);
            D_8022D130[actorIndex]->max_hp = *(u16 *)(member + 2);
            if ((member + part)[0xF3] & 4) D_8022D130[actorIndex]->battle_flags |= 2;
            battle_roster_setup_actor_at_formation_position(D_8022D130[actorIndex], special);
            battle_actor_apply_class_33_peer_attack_bonus((BattleUnit *)D_8022D130[actorIndex],
                          (BattleUnit *)battle_roster_find_first_side_zero_with_flag_9());
        }
        for (child_index = 0; child_index < 3; child_index++) {
            if (D_8022D130[actorIndex]->primary_children[child_index]) battle_scene_append_primary_node(D_8022D130[actorIndex]->primary_children[child_index]);
            if (D_8022D130[actorIndex]->secondary_children[child_index]) battle_scene_append_secondary_node(D_8022D130[actorIndex]->secondary_children[child_index]);
        }
    }
    count = 0;
    for (actor_or_resource_index = 0; actor_or_resource_index < 6; actor_or_resource_index++) {
        candidate = D_8022D130[actor_or_resource_index];
        if (!candidate) continue;
        tag = battle_actor_find_weapon(candidate);
        resource_flag_b = battle_actor_is_side_one(D_8022D130[actor_or_resource_index]);
        resource_flag_a = battle_actor_has_flag_10(D_8022D130[actor_or_resource_index]);
        /*
         * Deduplicate by primary class, tag and both flags before
         * inserting by resource key.
         */
        for (index = 0; index < count; index++) {
            if (D_8022D130[actor_or_resource_index]->primary_class_id.word == classes[index] && tag == tags[index] &&
                resource_flag_a == flagsA[index] && resource_flag_b == flagsB[index]) break;
        }
        if (index < count) continue;
        index = 0;
        key = func_002015C8(D_8022D130[actor_or_resource_index]->primary_class_id.word, D_8022D130[actor_or_resource_index]->secondary_class_id.word, resource_flag_a, resource_flag_b);
        for (; index < count; index++) {
            if (key < keys[index]) break;
        }
        for (shift = count; shift > index; shift--) {
            classes[shift] = classes[shift - 1];
            variants[shift] = variants[shift - 1];
            keys[shift] = keys[shift - 1];
            tags[shift] = tags[shift - 1];
            flagsA[shift] = flagsA[shift - 1];
            flagsB[shift] = flagsB[shift - 1];
        }
        classes[shift] = D_8022D130[actor_or_resource_index]->primary_class_id.word;
        variants[shift] = D_8022D130[actor_or_resource_index]->secondary_class_id.word;
        keys[shift] = key;
        tags[shift] = tag;
        flagsA[shift] = resource_flag_a;
        flagsB[shift] = resource_flag_b;
        count++;
    }

    if (count) {
        for (actor_or_resource_index = 0; actor_or_resource_index < count; actor_or_resource_index += run) {
            /*
             * Group consecutive equal keys. The bound compares run with the full
             * count, even when the starting index is nonzero.
             */
            for (run = 1; run < count; run++) {
                if (keys[actor_or_resource_index + run] != keys[actor_or_resource_index]) break;
            }
            func_00207658(&classes[actor_or_resource_index], &variants[actor_or_resource_index],
                &flagsB[actor_or_resource_index], &flagsA[actor_or_resource_index], &tags[actor_or_resource_index], run);
        }
        func_002073CC(5, 0);
        for (final_actor_index = 0; final_actor_index < 6; final_actor_index++) {
            current = D_8022D130[final_actor_index];
            if (current) battle_actor_advance_child_poses(current);
        }
    }
}

/*
 * Initialize child poses across 20 scene indices. Actor 0 uses pose 0. For the other
 * actors, battle mask 2 takes precedence over the zero HP branch that hides
 * both sets of children.
 */
static void func_0027AC44(void) {
    s32 slot;
    u32 index;
    u8 **children;
    for (slot = 0; slot < 20; slot++) {
        children = battle_roster_lookup_actor(slot);
        if (children == 0) {
            continue;
        }
        if (slot == 0) {
            for (index = 0; index < 3; index++) {
                if (children[index] != 0) {
                    func_001F0E64((Func001F0E64Record *)(children[index] + 0x44), 0);
                }
            }
        } else if (((BattleRosterRecord *)children)->battle_flags & 2) {
            for (index = 0; index < 3; index++) {
                if (children[index] != 0) {
                    func_001F0E64((Func001F0E64Record *)(children[index] + 0x44), 0x26);
                }
            }
        } else if (((BattleRosterRecord *)children)->hp == 0) {
            for (index = 0; index < 3; index++) {
                if (children[index] != 0) {
                    func_001F0E64((Func001F0E64Record *)(children[index] + 0x44), 0x20);
                    ((EffectChild *)children[index])->alpha = 0;
                }
                if (children[index + 3] != 0) {
                    ((EffectChild *)children[index + 3])->alpha = 0;
                }
            }
        } else if (battle_actor_is_absent_or_has_flag_0(children) == 0) {
            for (index = 0; index < 3; index++) {
                if (children[index] != 0) {
                    func_001F0E64((Func001F0E64Record *)(children[index] + 0x44), 8);
                    if (slot == 1) {
                        ((EffectChild *)children[index])->field_1C -= 50;
                    }
                }
                if (children[index + 3] != 0) {
                    if (slot == 1) {
                        ((EffectChild *)children[index + 3])->field_1C -= 50;
                    }
                }
            }
        }
    }
}

/* === Dialogue windows and input === */

/*
 * Store the text ID as two bytes, setting the high byte's top bit. The two switches
 * set masks 4 and 8 independently.
 */
static inline void set_text(s32 slot, u16 text, u8 flag4, u8 flag8)
{
    u32 flags;
    s16 high = (text / 256) | 0x80;

    g_state_slot_records[slot].unk89 = text;
    g_state_slot_records[slot].unk88 = high;
    flags = flag4 ? 4 : 0;
    if (flag8) flags |= 8;
    g_state_slot_records[slot].unk8A = flags;
}

/*
 * Split the window coordinates and packed parameter into the slot's byte fields.
 * Only the low byte of targetY is stored.
 */
static inline void set_geometry(s32 slot, u8 windowId, u16 x, u16 y, u16 targetX, u16 targetY,
                                s16 packed, u8 lowByte)
{
    g_state_slot_records[slot].unk8C = x >> 8;
    g_state_slot_records[slot].unk8D = x;
    g_state_slot_records[slot].unk8F = windowId;
    g_state_slot_records[slot].unk90[1] = 8;
    g_state_slot_records[slot].unk90[2] = (u32)packed >> 8;
    g_state_slot_records[slot].unk90[3] = lowByte;
    g_state_slot_records[slot].unk94 = y >> 8;
    g_state_slot_records[slot].unk95 = y;
    g_state_slot_records[slot].unk8E = targetX >> 8;
    g_state_slot_records[slot].unk90[0] = targetX;
    g_state_slot_records[slot].unk8B = targetY;
}

/*
 * Create a scroll window and return its slot. Clear 16 bytes at +0x88 before
 * installing the message, flags and geometry.
 */
s32 shop_recovery_open_dialogue_window(u8 windowId, u16 text, u16 x, u16 y,
                  u16 targetX, u16 targetY, s16 packed, u8 flag4, u8 flag8)
{
    u16 lowWord = packed;
    s32 slot = ui_set_scroll_window((s32)func_000E5968, 0, 0, 0, 0);

    bzero(&g_state_slot_records[slot].unk88, 16);
    set_text(slot, text, flag4, flag8);
    set_geometry(slot, windowId, x, y, targetX, targetY, packed, lowWord);
    return slot;
}

/*
 * Write two coordinate pairs relative to the requested scene actor and scroll
 * position. Positive X scroll selects a different set of offsets.
 */
static void func_0027AF88(s16 slot, s16 *bounds) {
    EffectActor *actor = (EffectActor *)D_8022D130[slot];
    f32 *scrollX = &D_801D0774.x;
    if (*scrollX > 0.0f) {
        bounds[0] = actor->x + *scrollX + 5.0f;
        bounds[1] = actor->y - D_801D0774.y - 12.0f;
        bounds[2] = actor->x + *scrollX + 5.0f;
        bounds[3] = actor->y - D_801D0774.y - 60.0f;
    } else {
        bounds[0] = actor->x + *scrollX;
        bounds[1] = actor->y - D_801D0774.y + 16.0f;
        bounds[2] = actor->x + *scrollX + 55.0f;
        bounds[3] = actor->y - D_801D0774.y + 55.0f;
    }
}

/*
 * Stick Y below -15 sets down and Y at least 26 sets up. Both paths clear the
 * opposite bit. Leave the intervening range unchanged.
 */
static void func_0027B110(void) {
    s16 i;
    s8 y;
    for (i = 0; i < D_800C6D60; i++) {
        y = D_800C47F0[i][3];
        if (y < -15) {
            D_800E9BE4[i] = (D_800E9BE4[i] & ~0x800) | 0x400;
        } else if (y >= 26) {
            D_800E9BE4[i] = (D_800E9BE4[i] & ~0x400) | 0x800;
        }
    }
}

/* === Scene lifetime and fade === */

/*
 * Step the current fade value toward its target. Return 1 on arrival, otherwise 0.
 * The divisor sets a fixed integer increment from an endpoint, so the configured 60
 * gives steps of four in either direction.
 */
static s32 func_0027B1B4(void) {
    s16 *cur = D_8022C5C0->current;
    s16 target = D_8022C5C0->target;
    s16 step = D_8022C5C0->step;
    s16 delta;
    if (cur != 0) {
        s16 d = target - *cur;
        if (d == 0) {
            return 1;
        }
        if (d > 0) {
            delta = target / step;
        } else {
            delta = -((0xFF - target) / step);
        }
        *cur += delta;
        if (delta < 0) {
            if (*cur <= target) {
                *cur = target;
                return 1;
            }
        } else if (*cur >= target) {
            *cur = target;
            return 1;
        }
    }
    return 0;
}

/*
 * Allocate the battle scene and the 0x48 byte recovery context, save shared settings
 * and prepare the task pool, menu resources and actor poses.
 */
void shop_recovery_init_scene(void) {
    BattleSceneContext *buf;
    Ovl16State *state;
    u8 flag;
    u8 *st;
    f32 x, y, z;
    D_801CEAB0 = 0x29;
    battle_art_load_scene_tables();
    buf = resource_alloc(sizeof(*buf));
    g_battle_scene_context = buf;
    bzero(buf, sizeof(*buf));
    g_battle_command_stream = (BattleCommandStream *)g_battle_scene_context->field_57E0;
    g_battle_scene_context->field_6084 = 1;
    state = resource_alloc(0x48);
    D_8022C5C0 = state;
    bzero(state, 0x48);
    st = (u8 *)D_8022C5C0;
    /*
     * Start the fade value at 255. Save the clash hour at +0x14 and three floats at
     * +0x18 through +0x20 before running the scene.
     */
    (*(s16 *)((u8 *)(st) + (4))) = 0xFF;
    (*(s32 *)((u8 *)(st) + (0))) = 0;
    (*(s32 *)((u8 *)(st) + (8))) = 0;
    (*(u8 *)((u8 *)(st) + (0x14))) = D_801976DA;
    x = D_801CE8EC;
    y = D_801CE8F0;
    z = D_801CE8F4;
    D_801976DA = 0x18;
    (*(f32 *)((u8 *)(st) + (0x18))) = x;
    (*(f32 *)((u8 *)(st) + (0x1C))) = y;
    (*(f32 *)((u8 *)(st) + (0x20))) = z;
    /*
     * Force this option byte to 1 for the scene and retain its
     * previous value separately.
     */
    flag = ((Flags27A *)D_800E9C0A)->unk8;
    ((Flags27A *)D_800E9C0A)->unk8 = 1;
    D_8022C5C4 = flag;
    func_0027CD40();
    shop_recovery_load_menu_resources();
    func_00205220();
    func_00204F24();
    func_002057A0();
    func_00205760(2);
    func_001FFA8C();
    func_001FFAD0();
    func_001FB32C();
    func_001F1F20();
    func_0025FBE0();
    shop_recovery_build_scene_roster();
    func_0004ef18();
    func_0027AC44();
    D_8022C5C0->state = 0;
}

/*
 * Release the task and menu resources, restore the saved hour, option and scene
 * floats, then release the recovery and battle contexts.
 */
void shop_recovery_release_scene(void) {
    if (g_battle_scene_context != 0) {
        battle_art_free_scene_tables();
        shop_recovery_free_menu_resources();
        func_0027CDE0();
        if (D_8022C5C0 != 0) {
            f32 x, y, z;
            D_801976DA = ((u8 *)D_8022C5C0)[0x14];
            x = *(f32 *)((u8 *)D_8022C5C0 + 0x18);
            y = *(f32 *)((u8 *)D_8022C5C0 + 0x1C);
            z = *(f32 *)((u8 *)D_8022C5C0 + 0x20);
            D_800E9C0A[8] = D_8022C5C4;
            D_801CE8EC = x;
            D_801CE8F0 = y;
            D_801CE8F4 = z;
            resource_free(D_8022C5C0);
            D_8022C5C0 = 0;
        }
        func_0003fcfc();
        boot_command_stream_resource_node_dispatch(-0x11);
        func_0025FC48();
        func_001FF108();
        battle_scene_release_cached_resources();
        func_00205228();
        func_00204F2C();
        func_002057DC();
        resource_free(g_battle_scene_context);
        g_battle_scene_context = 0;
    }
}

#define EMIT_TITLE_COMMAND(a, b) { \
    CombatDrawCommand *command = gTitleCardDisplayListCursor++; \
    command->first = (a); \
    command->second = (b); \
}

/* Draw the scene layers and final fade, then advance the matrix and vertex counts. */
void shop_recovery_draw_scene(FbSet27 *fb) {
    D_801969B0 = fb->mtx + gCardMatrixCount;
    D_80197178 = fb->vtx + D_800E79E0;
    EMIT_TITLE_COMMAND(0xE7000000, 0);
    D_8022C860.vtrans[0] = D_801D0770.transX + 0x280;
    D_8022C860.vtrans[1] = D_801D0770.transY + 0x1E0;
    D_8022C860.vscale[0] = D_801D0770.scaleX + 0x280;
    D_8022C860.vscale[1] = D_801D0770.scaleY + 0x1E0;
    EMIT_TITLE_COMMAND(0xDC080008, (u32)&D_8022C870);
    if (func_001F8DC4()) {
        func_001FC3BC((u8 *)&D_801D0770.spr);
        func_001FEA1C((ImgRef1F8 *)&D_801D0770.spr);
    }
    func_00263050();
    func_00262F50(1);
    func_001F8BDC(D_801CEAA8);
    func_002806F8();
    EMIT_TITLE_COMMAND(0xE7000000, 0);
    EMIT_TITLE_COMMAND(0xE7000000, 0);
    EMIT_TITLE_COMMAND(0xE3000A01, 0);
    EMIT_TITLE_COMMAND(0xE7000000, 0);
    func_001F3790();
    func_001F8BDC(D_801CEAA9);
    if (func_001F8DD0()) {
        func_001FC3BC((u8 *)&D_801D0770.spr2);
        func_001FED0C((ImgRef1F8 *)&D_801D0770.spr2);
    }
    func_00262F50(2);
    func_001F8BDC(D_801CEAAA);
    EMIT_TITLE_COMMAND(0xDC080008, (u32)&D_8022C870);
    EMIT_TITLE_COMMAND(0xE7000000, 0);
    EMIT_TITLE_COMMAND(0xFCFFFFFF, 0xFFFDF6FB);
    EMIT_TITLE_COMMAND(0xE200001C, 0x00504240);
    /* Byte 5 is the low byte of the fade halfword at context offset 4. */
    EMIT_TITLE_COMMAND(0xFA000000, ((u8 *)D_8022C5C0)[5]);
    EMIT_TITLE_COMMAND(0xE7000000, 0);
    EMIT_TITLE_COMMAND(0xE44FC3BC, 0);
    EMIT_TITLE_COMMAND(0xE1000000, 0);
    EMIT_TITLE_COMMAND(0xF1000000, 0);
    EMIT_TITLE_COMMAND(0xE7000000, 0);
    EMIT_TITLE_COMMAND(0xE7000000, 0);
    gCardMatrixCount += D_801969B0 - (fb->mtx + gCardMatrixCount);
    D_800E79E0 += D_80197178 - (fb->vtx + D_800E79E0);
}

#undef EMIT_TITLE_COMMAND

/* === Child task responses === */

/*
 * Translate a menu message into a dialogue state or zero to keep waiting. A ready
 * balance panel starts list setup. An affordable choice leads to the quote. Cancel
 * or an empty list leads to the exit scroll.
 */
static inline s16 menu_message(Task27 *task)
{
    s16 message = shop_recovery_match_task_state((Find27 *)task);
    if (message == 0) return 0;
    switch (message) {
    case 0x109:
        task->state = 0x102;
        return 0x102;
    /*
     * Insufficient funds (0x10C) and 0x10D resume list input
     * without advancing dialogue.
     */
    case 0x10C:
        task->state = 0x103;
        return 0;
    case 0x10D:
        task->state = 0x103;
        return 0;
    case 0x10A:
        task->state = 0x106;
        return 0x11A;
    case 0x10B:
        task->state = 0x106;
        return 0x106;
    }
    return message;
}

/*
 * On scroll completion (0x105), install next and return 1. Pass through any other
 * matched message, or return zero while waiting.
 */
static inline s16 scroll_message(Task27 *task, s16 next)
{
    s16 message = shop_recovery_match_task_state((Find27 *)task);
    if (message == 0) return 0;
    if (message == 0x105) {
        task->state = next;
        return 1;
    }
    return message;
}

/*
 * Return 1 if any of 20 scene actors has zero HP or battle mask 2. This test
 * includes zero HP soldiers even though persistent soldier treatment only
 * handles petrification.
 */
static inline int has_marked_actor(void)
{
    s16 index;
    for (index = 0; index < 20; index++) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(index);
        if (actor) {
            if (!actor->hp) return 1;
            if (actor->battle_flags & 2) return 1;
        }
    }
    return 0;
}

/* Anchor the requested message to actor 0 and retain its slot for the close request. */
static inline void show_text(u8 window, u16 message, s16 *rect)
{
    func_0027AF88(0, rect);
    D_8022D0E4 = shop_recovery_open_dialogue_window(window, message, (u16)rect[0], (u16)rect[1],
                               (u16)rect[2], (u16)rect[3], 0xB6, 0, 0);
}

/* Accept window status 1 or 3 as finished. Status 2 is used for the prompts below. */
static inline s16 text_finished(u8 window)
{
    if ((u8)func_000fa314(window) == 1) return 1;
    if ((u8)func_000fa314(window) == 3) return 1;
    return 0;
}

/* Park this task in state zero for delay ticks and save next as its resume state. */
static inline void wait_for(Task27 *task, s16 delay, s16 next)
{
    task->hE = delay;
    task->hC = next;
    task->state = 0;
}

/* Apply a pose selector to up to three primary children of the first scene actor. */
static inline void select_children(s32 selector)
{
    s16 index;
    for (index = 0; (u16)index < 3; index++) {
        u8 *child = ((BattleRosterRecord *)((u8 *)g_battle_scene_context + 0x1C4))->primary_children[index];
        if (child) func_001F0E64((Func001F0E64Record *)(child + 0x44), selector);
    }
}

/* === Treatment effects === */

/* Save the duration and set each primary child's alpha step to 255 / duration. */
static inline void init_alpha_steps(Effect *effect)
{
    u32 index;
    BattleRosterRecord *actor;
    {
        BattleRosterRecord *target = effect->target;
        ((EffectActor *)target)->counter = ((EffectActor *)target)->duration;
    }
    actor = effect->target;
    for (index = 0; index < 3; index++) {
        if (actor->primary_children[index]) {
            ((EffectChild *)actor->primary_children[index])->alphaStep = 255 / ((EffectActor *)actor)->duration;
        }
    }
}

/*
 * Start an effect from actor 0 to the selected slot plus one. Kind 2 uses code 0x85
 * and five fade updates. Other kinds use 0x86 and 50 updates. The next dialogue
 * state selects the separate delay before fading.
 */
static inline void start_effect(Effect *effect, Task27 *menu, Task27 *task)
{
    u32 index;
    BattleRosterRecord *actor;
    s16 slot = shop_recovery_get_selected_slot(menu);
    SceneRows *scene = (SceneRows *)g_battle_scene_context;
    effect->source[0] = 0;
    effect->source[1] = 255;
    effect->destination[0] = slot + 1;
    effect->destination[1] = 255;
    effect->base = &scene->first;
    /* The first patient at +0x2BC follows the extra 0xF8 byte actor at +0x1C4. */
    effect->target = (BattleRosterRecord *)((u32)((s16)slot * (s32)sizeof(BattleRosterRecord)) + (u32)scene + 0x2BC);
    if ((s16)shop_recovery_get_treatment_kind(slot) == 2) {
        effect->code = 0x85;
        ((EffectActor *)effect->target)->duration = 5;
        task->state = 0x12D;
    } else {
        effect->code = 0x86;
        ((EffectActor *)effect->target)->duration = 50;
        task->state = 0x12C;
    }
    init_alpha_steps(effect);
    actor = effect->base;
    for (index = 0; index < 3; index++) {
        if (actor->primary_children[index] && ((EffectChild *)actor->primary_children[index])->alpha != 255) {
            ((EffectChild *)actor->primary_children[index])->alpha = 255;
            ((EffectChild *)actor->secondary_children[index])->alpha = 63;
        }
    }
    func_0025FC94(effect->code, effect->source, effect->destination, 0);
}

/*
 * Fade primary children toward 255 and their peers toward 63. Return 1 when duration
 * expires. Completion depends on time even if integer steps leave alpha below 255.
 */
static inline s16 advance_effect(BattleRosterRecord *actor)
{
    u32 index;
    for (index = 0; index < 3U; index++) {
        EffectChild *child = actor->primary_children[index];
        EffectChild *peer = actor->secondary_children[index];
        if (child) {
            s16 alpha = child->alpha;
            if (alpha != 255) {
                alpha += child->alphaStep;
                child->alpha = alpha;
                peer->alpha = (s16)alpha / 4;
                if (child->alpha > 255) {
                    child->alpha = 255;
                    peer->alpha = 63;
                }
            }
        }
    }
    if (--((EffectActor *)actor)->duration <= 0) return 1;
    return 0;
}

/* === Dialogue and payment === */

/*
 * Handle a dialogue message and return zero. Progress is stored in task->state, with
 * menu and scroll pointers at task offset 0x18. The scene controller handles the
 * waiting states 0x12F and 0x130 through next_state.
 */
s32 shop_recovery_run_dialogue_task(u16 message, Task27 *task)
{
    MenuChildren *children = (MenuChildren *)((u8 *)task + 0x18);
    s16 rect[4];
    s16 result;
    s16 slot;
    s16 index;
    Effect *effect;
    switch (message) {
    case 0x11:
        shop_recovery_release_task(task);
        break;
    case 0x10:
        *(s16 **)task->unk00 = D_8022C880;
        func_0003FC40(&g_bgm_sound_channel, 55, 10);
        children->menu = 0;
        children->scroll = 0;
        func_000fa56c();
        children->scroll = shop_recovery_create_scroll_task();
        task->state = 0x100;
        break;
    case 0x100:
        if (scroll_message(children->scroll, 0x105)) {
            children->menu = shop_recovery_create_menu_task();
            wait_for(task, 21, 0x12F);
        }
        break;
    case 0x103:
        /*
         * A marked actor leads to text 3. Otherwise stage flag 19 selects text 2
         * when clear or text 4 followed by 5 when set.
         */
        if (has_marked_actor()) wait_for(task, 12, 0x111);
        else if (!func_0005c110(19)) wait_for(task, 12, 0x10D);
        else wait_for(task, 12, 0x118);
        break;
    case 0x104:
        result = menu_message(children->menu);
        if (result) task->state = result;
        break;
    case 0x102:
        if (scroll_message(children->scroll, 0x105)) task->state = 0x105;
        break;
    case 0x105:
        result = menu_message(children->menu);
        if (result) wait_for(task, 12, result);
        break;
    case 0x106:
        scroll_message(children->scroll, 0x102);
        task->state = 0x101;
        break;
    case 0x101:
        if (scroll_message(children->scroll, 0x105)) task->state = 0x11F;
        break;
    case 0x109:
        show_text(0, 0, rect);
        task->state = 0x10A;
        /* Fall through. */
    case 0x10A:
        if (text_finished(0)) task->state = 0x10B;
        break;
    case 0x10B:
        show_text(0, 1, rect);
        task->state = 0x10C;
        /* Fall through. */
    case 0x10C:
        if (text_finished(0)) task->state = 0x103;
        break;
    case 0x10D:
        show_text(0, 2, rect);
        task->state = 0x10E;
        /* Fall through. */
    case 0x10E:
        if (text_finished(0)) task->state = 0x130;
        break;
    case 0x10F:
        show_text(0, 9, rect);
        task->state = 0x110;
        /* Fall through. */
    case 0x110:
        if (text_finished(0)) {
            menu_message(children->menu);
            task->state = 0x105;
        }
        break;
    case 0x111:
        show_text(0, 3, rect);
        task->state = 0x112;
        /* Fall through. */
    case 0x112:
        if ((u8)func_000fa314(0) == 2) {
            /*
             * Mode 1 asks whether to proceed to selection. No goes
             * to the exit text path.
             */
            shop_recovery_open_confirmation(1);
            task->state = 0x113;
        }
        break;
    case 0x113:
        D_8022C5C8 = (s16)shop_recovery_poll_confirmation();
        if (D_8022C5C8) wait_for(task, 9, 0x114);
        break;
    case 0x114:
        g_state_slot_records[D_8022D0E4].unk8A |= 2;
        task->state = 0x115;
        break;
    case 0x115:
        if (text_finished(0)) {
            if (D_8022C5C8 == 1) task->state = 0x116;
            else if (D_8022C5C8 == 2) task->state = 0x128;
        }
        break;
    case 0x116:
        show_text(0, 6, rect);
        task->state = 0x117;
        /* Fall through. */
    case 0x117:
        if (text_finished(0)) {
            scroll_message(children->scroll, 0x104);
            task->state = 0x104;
        }
        break;
    case 0x118:
        show_text(0, 4, rect);
        task->state = 0x119;
        /* Fall through. */
    case 0x119:
        if (text_finished(0)) task->state = 0x128;
        break;
    case 0x11A:
        slot = shop_recovery_get_selected_slot(children->menu);
        /*
         * The quote narrows the fee to a signed halfword. Keep custom prices in
         * range so the displayed amount agrees with the full debit.
         */
        sprintf(D_8022D0D0, D_8022CBA0, (s16)shop_recovery_calculate_fee(slot));
        D_8018F500 = (u8 *)(D_8022D134[slot]->secondary_class_id.word == 1 ? class_get_name(1, 1) : D_8022D150[slot]);
        D_8018F504 = (u8 *)D_8022D0D0;
        show_text(1, 10, rect);
        task->state = 0x11B;
        /* Fall through. */
    case 0x11B:
        if ((u8)func_000fa314(1) == 2) {
            /*
             * Mode 0 confirms this slot's price. Declining returns to
             * menu handling at 0x104.
             */
            shop_recovery_open_confirmation(0);
            task->state = 0x11C;
        }
        break;
    case 0x11C:
        D_8022C5C8 = (s16)shop_recovery_poll_confirmation();
        if (D_8022C5C8) wait_for(task, 9, 0x11D);
        break;
    case 0x11D:
        g_state_slot_records[D_8022D0E4].unk8A |= 2;
        task->state = 0x11E;
        break;
    case 0x11E:
        if (text_finished(1)) {
            if (D_8022C5C8 == 1) task->state = 0x121;
            else if (D_8022C5C8 == 2) task->state = 0x104;
        }
        break;
    case 0x11F:
        if (scroll_message(children->scroll, 0x105)) {
            show_text(1, 7, rect);
            task->state = 0x120;
        }
        break;
    case 0x120:
        if (text_finished(1)) task->state = 0x128;
        break;
    case 0x121:
        show_text(0, 11, rect);
        task->state = 0x122;
        /* Fall through. */
    case 0x122:
        if (text_finished(0)) {
            slot = shop_recovery_get_selected_slot(children->menu);
            /*
             * Recompute the full fee after text 11. The list already checked funds,
             * and this debit performs no second check. The roster still
             * has its original status.
             */
            { s32 *balance = (s32 *)&g_player_goth; *balance = *balance - shop_recovery_calculate_fee(slot); }
            /* Kind 2 selects text 13. All other kinds select text 12. */
            if ((s16)shop_recovery_get_treatment_kind(slot) == 2) task->state = 0x124; else task->state = 0x123;
        }
        break;
    case 0x124:
        show_text(1, 13, rect);
        task->state = 0x125;
        break;
    case 0x123:
        show_text(1, 12, rect);
        task->state = 0x125;
        break;
    case 0x125:
        if (text_finished(1)) {
            /*
             * Pose 40 leads to a 42 tick wait, then sound
             * 0x2DD and another 24 ticks.
             */
            select_children(40);
            wait_for(task, 42, 0x12A);
        }
        break;
    case 0x126:
        show_text(1, 14, rect);
        task->state = 0x127;
        /* Fall through. */
    case 0x127:
        if (text_finished(1)) {
            select_children(0);
            /*
             * Advance the first actor 90 times before deciding whether to offer
             * another selection.
             */
            for (index = 0; index < 90; index++) battle_actor_advance_child_poses((u8 *)g_battle_scene_context + 0x1C4);
            if (has_marked_actor()) task->state = 0x104; else task->state = 0x106;
        }
        break;
    case 0x128:
        if (!func_0005c110(19)) {
            task->state = 0x10D;
            break;
        }
        show_text(1, 5, rect);
        task->state = 0x129;
        /* Fall through. */
    case 0x129:
        if (text_finished(1)) wait_for(task, 9, 0x130);
        break;
    case 0x12A:
        func_0003fb94((SoundChannel *)D_800EB1F0, 0x2DD);
        wait_for(task, 24, 0x12B);
        break;
    case 0x12B:
        effect = &((Ovl16Context *)D_8022C5C0)->effect;
        start_effect(effect, children->menu, task);
        break;
    /* Wait 75 ticks for 0x86 or 48 for 0x85 before advancing the target fade. */
    case 0x12C: wait_for(task, 75, 0x12E); break;
    case 0x12D: wait_for(task, 48, 0x12E); break;
    case 0x12E:
        effect = &((Ovl16Context *)D_8022C5C0)->effect;
        slot = shop_recovery_get_selected_slot(children->menu);
        if (advance_effect(effect->target)) {
            /*
             * Only now write the new HP and status. Text 14 follows
             * a further 30 tick wait.
             */
            shop_recovery_apply_treatment(slot);
            wait_for(task, 30, 0x126);
        }
        break;
    case 0x107:
        /*
         * This exit sets stage flag 19 even when the player
         * declined or had no patients.
         */
        func_0005c090(19, 1);
        if (children->menu) children->menu->state = 0x108;
        func_000fa56c();
        task->state = 0x108;
        break;
    case 0x108: task->state = 0x11; break;
    case 0x12F:
    case 0x130: break;
    }
    return 0;
}

/*
 * Translate dialogue handshakes for the scene. At 0x12F, skip texts 0 and 1 if stage
 * flag 19 is set. At 0x130 request dialogue cleanup and the final fade. Return 4 and
 * 5 for those handshakes respectively, otherwise pass through the match result.
 */
static inline s16 next_state(Task27 *task)
{
    s16 message = shop_recovery_match_task_state((Find27 *)task);
    if (message == 0) {
        return 0;
    }
    switch (message) {
    case 0x12F:
        if (func_0005c110(19)) {
            task->state = 0x103;
        } else {
            task->state = 0x109;
        }
        return 4;
    case 0x130:
        func_0003fd74(&g_bgm_sound_channel, 120);
        task->state = 0x107;
        return 5;
    }
    return message;
}

/*
 * Run the dialogue task between fades from 255 to 10 and back to 255. Return 1 on
 * entry to state 1 and 0 on updates that still dispatch the task pool.
 */
s32 shop_recovery_update_scene(void)
{
    s16 state;
    switch (D_8022C5C0->state) {
    case 1:
        return 1;
    case 0:
        D_8022C5C0->task = shop_recovery_create_task(shop_recovery_run_dialogue_task);
        D_8022C5C0->state = 2;
        D_8022C5C0->current = &D_8022C5C0->value;
        D_8022C5C0->target = 10;
        D_8022C5C0->step = 60;
        break;
    case 2:
        if ((s16)func_0027B1B4()) {
            D_8022C5C0->current = &D_8022C5C0->value;
            D_8022C5C0->target = 255;
            D_8022C5C0->step = 60;
            D_8022C5C0->state = 4;
        }
        break;
    case 4:
        state = next_state(D_8022C5C0->task);
        if (state) {
            D_8022C5C0->state = state;
        }
        break;
    case 5:
        if ((s16)func_0027B1B4()) {
            func_0003fcfc();
            D_8022C5C0->state = 1;
        }
        break;
    }
    func_001FFE80();
    func_0027CE10();
    func_0025FCB4();
    battle_scene_sort_draw_queue();
    return 0;
}

/* Process input and frame updates, then return the scene completion flag. */
s16 shop_recovery_update_frame(void) {
    func_0027B110();
    func_0020F3D4();
    return shop_recovery_update_scene();
}

/* === Task pool and timed waits === */

/* Allocate five 0x38 byte Task27 entries. Link them by index with 0xFFFF as the end. */
static void func_0027CD40(void) {
    Task27 *p;
    s32 i;
    D_8022D0F2 = 5;
    D_8022C890 = resource_alloc(0x118);
    D_8022D148 = D_8022C890;
    for (i = 0; i < D_8022D0F2; i++) {
        D_8022D148[i].fn = 0;
    }
    p = D_8022D148;
    for (i = 1; i < D_8022D0F2; i++) {
        p->next = i;
        p++;
    }
    p->next = 0xFFFF;
}

/* Release the shared task allocation and clear its owning pointer. */
static void func_0027CDE0(void) {
    if (D_8022C890 != 0) {
        resource_free(D_8022C890);
        D_8022C890 = 0;
    }
}

/*
 * Dispatch states at least 0x10 once per active slot. State zero counts hE down to
 * resume at hC on a later pass, except that negative one suspends the countdown.
 */
static void func_0027CE10(void) {
    Task27 *t = D_8022D148;
    s32 i;
    for (i = 0; i < D_8022D0F2; i++) {
        Task27 *p = t;
        if (p->fn != 0) {
            if (p->state >= 0x10) {
                p->fn(p->state, t);
            } else if (p->state == 0 && p->hE != -1) {
                if (--p->hE <= 0) {
                    p->state = p->hC;
                }
            }
        }
        t++;
    }
}

/*
 * Take the free list head and immediately call fn with 0x10. Return the task or null
 * if the pool is exhausted.
 */
Task27 *shop_recovery_create_task(s32 (*fn)(u16, Task27 *)) {
    Task27 *t = 0;
    if (D_8022D0F0 != 0xFFFF) {
        t = &D_8022D148[D_8022D0F0];
        D_8022D0F0 = t->next;
    }
    if (t != 0) {
        t->fn = fn;
        t->h10 = 0;
        fn(0x10, t);
    }
    return t;
}

/* Disable the callback and push this slot onto the front of the free list. */
void shop_recovery_release_task(Task27 *t) {
    t->fn = 0;
    t->h10 = 0;
    t->next = D_8022D0F0;
    D_8022D0F0 = t - D_8022D148;
}

/* Save value as the resume state and suspend the task with hE set to negative one. */
void shop_recovery_suspend_task(void *taskView, signed short value) {
    ((Task27 *)taskView)->hE = -1;
    ((Task27 *)taskView)->hC = value;
    ((Task27 *)taskView)->state = 0;
    ((Task27 *)taskView)->h10 = 1;
}

/* Clear suspension so the next state zero countdown can restore the saved state. */
void shop_recovery_clear_task_wait(void *state)
{
    ((Task27 *)state)->hE = 0;
    ((Task27 *)state)->h10 = 0;
}

/*
 * Return the current key only if it occurs in the zero terminated list. A missing
 * view, missing list or unmatched state returns zero.
 */
s16 shop_recovery_match_task_state(Find27 *f) {
    s16 i;
    if (f == 0 || f->list == 0) {
        return 0;
    }
    for (i = 0; f->list[i] != 0; i++) {
        if (f->list[i] == f->key) {
            return f->key;
        }
    }
    return 0;
}
