/*
 * Battle roster changes during command playback. A class change builds a
 * replacement in g_battle_scene_context->roster. Legion support creates a
 * temporary actor there for each group sent by the command builder.
 *
 * For eligibility, battle_get_active_side_legion_desc tests the side flag
 * and battle_find_side_legion_desc searches g_legion_records. The distance
 * test and soldier count are in battle_count_legion_support_soldiers.
 * For class changes, edit the primary class rule in
 * battle_roster_init_class_change_replacement and check command 0x3A for
 * the later writes to the character and equipment records.
 * For support, func_00224D18 sets HP in thirds and selects the formation
 * row. To change damage, see battle_schedule_legion_support_attack instead.
 */
#include "common/types.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/battle_roster_side_one.h"
#include "game/battle_roster_types.h"
#include "game/battle_scene.h"

typedef struct {
    s32 field00, x, y, z;
    u8 pad10[0xC];
    s16 x1, y1, z1;
    u8 pad22[6];
    s16 x2, y2, z2;
} ChildPosition;

typedef struct { s32 x, z; } FormationOffset;

/* D_801E5E20 holds child offsets. The next two tables give rows for sides 0 and 1. */
extern u8 D_801969B9[];
extern FormationOffset D_801E5E20[];
extern s32 D_801E5FE0[];
extern s32 D_801E5FD0[];

s32 battle_actor_has_flag_10(void *actor);
u16 battle_actor_find_weapon(void *);
void func_00207658(int *, int *, int *, int *, int *, u32);
void battle_scene_append_primary_node(void *);
void battle_scene_append_secondary_node(void *);
void battle_actor_apply_class_33_peer_attack_bonus(BattleUnit *, BattleUnit *);
u32 func_00022e60(void);
void *battle_roster_lookup_actor(u32);

u8 *battle_find_side_legion_desc(s32 side);

/* === Legion membership and active support === */
/*
 * Select side zero for 0 and side one otherwise. Return the matching
 * legion only when that BattleSideSource has support bit 0x01 set.
 * A disabled side or missing legion returns null.
 */
inline u8 *battle_get_active_side_legion_desc(s32 side)
{
    BattleSideSource *descriptor = &g_battle_side1_source;
    if (!side) {
        descriptor--;
    }
    if (descriptor->flags & 1) {
        return battle_find_side_legion_desc(side);
    }
    return 0;
}

/*
 * Return the first LegionRecord containing the selected side's squad in
 * any of its five slots, or null. Of the ten records, only those with flag
 * 0x01 qualify. The promotion award uses this search without a side flag test.
 */
u8 *battle_find_side_legion_desc(s32 side)
{
    BattleSideSource *descriptor = &g_battle_side0_source + 1;
    s32 legion_index;
    u8 *first_squad;
    LegionRecord *legion;
    u8 *base;
    s32 offset;
    if (!side)
        descriptor--;

    legion_index = 0;
    /* squads starts at +2. All three views advance by 0x0B bytes per legion. */
    base = g_legion_records[0].squads;
    legion = (LegionRecord *)(base - 2);
    first_squad = base;
    offset = 0;
    for (; legion_index < 10; legion_index++) {
        /* D_801969B9 addresses the flags byte at +1 of the first legion. */
        if (D_801969B9[offset] & 1) {
            int group_index = descriptor->squad_index;
            LegionRecord *result = legion;
            u8 *slot = first_squad;
            do {
                if (*slot == group_index)
                    return (u8 *)result;
            } while (++slot < first_squad + 5);
        }
        legion++;
        first_squad += sizeof(LegionRecord);
        offset += sizeof(LegionRecord);
    }
    return 0;
}

/* Return the active legion's formation byte at +8, or 0xFF when no legion qualifies. */
inline u8 battle_get_active_side_legion_formation(s32 side)
{
    u8 *legion = battle_get_active_side_legion_desc(side);
    if (legion != 0) {
        return ((LegionRecord *)legion)->formation;
    }
    return 0xFF;
}

/* === Class change actors === */
/*
 * Request poses for actor's current primary class and new_class as the
 * secondary class. The request includes side, flag 10 and weapon variant.
 * Both class values are locals, so this step leaves the actor's class IDs alone.
 */
void battle_actor_prepare_class_poses(u8 *actor, s32 new_class)
{
    s32 primary;
    s32 secondary;
    s32 side;
    s32 flag;
    s32 variant;

    primary = ((BattleRosterRecord *)actor)->primary_class_id.word;
    side = battle_actor_is_side_one(actor);
    flag = battle_actor_has_flag_10(actor);
    secondary = new_class;
    variant = battle_actor_find_weapon(actor);
    func_00207658(&primary, &secondary, &side, &flag, &variant, 1);
}

/*
 * Command 0x39 uses record as the source and returns the replacement in
 * scene slot (u8)slot. The caller supplies a valid slot among the 20 rows.
 * Carry over combat stats, actions used, flags and formation, then set up
 * the new class and attach its first pair of scene nodes.
 */
void *battle_roster_init_class_change_replacement(void *record, int new_class, int slot)
{
    BattleRosterRecord *replacement;
    BattleRosterRecord *peer;
    int primary, secondary, side, flag, variant;
    int primary_class;
    BattleRosterRecord *source;

    new_class = (u8)new_class;
    primary_class = new_class;
    replacement = &g_battle_scene_context->roster[(u8)slot];
    source = record;
    /* An equal class pair changes together. A split pair keeps its old primary. */
    if (source->secondary_class_id.word != source->primary_class_id.word) {
        primary_class = source->primary_class_id.word;
    }
    replacement->primary_class_id.word = primary_class;
    replacement->secondary_class_id.word = new_class;
    /*
     * Only the listed fields transfer. This block neither clears the row
     * nor copies experience, fatigue or equipment from the source.
     */
    replacement->member_index = source->member_index;
    replacement->actions_used = source->actions_used;
    replacement->level = source->level;
    replacement->element = source->element;
    replacement->max_hp = source->max_hp;
    replacement->hp = source->hp;
    replacement->strength = source->strength;
    replacement->vitality = source->vitality;
    replacement->intelligence = source->intelligence;
    replacement->mentality = source->mentality;
    replacement->agility = source->agility;
    replacement->dexterity = source->dexterity;
    replacement->luck = source->luck;
    replacement->alignment = source->alignment;
    replacement->reference_alignment = source->reference_alignment;
    replacement->battle_flags = source->battle_flags;
    replacement->formation_row = source->formation_row;
    replacement->formation_column = source->formation_column;
    /* Setup derives the action limit by rank and fills empty gear slots from class defaults. */
    battle_roster_setup_actor_at_formation_position(replacement, 0);
    if (battle_actor_is_side_zero(record)) {
        peer = battle_roster_find_first_side_zero_with_flag_9();
    } else {
        peer = battle_roster_find_first_side_one_with_flag_9();
    }
    /*
     * The bonus goes to the source. A distinct flag 9 peer of secondary
     * class 33 with bits 0 and 1 clear gives it the row attack count plus one.
     */
    battle_actor_apply_class_33_peer_attack_bonus((BattleUnit *)record, (BattleUnit *)peer);
    primary = replacement->primary_class_id.word;
    side = battle_actor_is_side_one(replacement);
    flag = battle_actor_has_flag_10(replacement);
    secondary = new_class;
    variant = battle_actor_find_weapon(replacement);
    func_00207658(&primary, &secondary, &side, &flag, &variant, 1);
    battle_scene_append_primary_node(replacement->primary_children[0]);
    battle_scene_append_secondary_node(replacement->secondary_children[0]);
    return replacement;
}

/* === Legion support formation and command playback === */
/* The command copies six bytes into the roster row starting at 0xA5. */
enum {
    CHILD_FLAGS = 0xA5 - 0x98,
    CHILD_COUNT,
    CHILD_SIDE,
    CHILD_SELECTOR,
    CHILD_FIELD_A9,
    CHILD_FIELD_AA
};

/* Place each support child pair from the active formation and the selector's low bit. */
void func_00224AE0(BattleRosterRecord *actor)
{
    u8 count = actor->unknown98[CHILD_COUNT];
    s32 pattern = battle_get_active_side_legion_formation(actor->unknown98[CHILD_SIDE]);
    int base, i;
    /* Only side zero swaps patterns 5 with 7 and 6 with 8. */
    if (!actor->unknown98[CHILD_SIDE]) {
        switch (pattern) {
        case 5: pattern = 7; break;
        case 6: pattern = 8; break;
        case 7: pattern = 5; break;
        case 8: pattern = 6; break;
        }
    }
    /*
     * Each pattern has two triples. The caller must supply a valid formation
     * and at most three pairs. The 0xFF fallback is used unchecked here.
     */
    base = pattern * 6 + (actor->unknown98[CHILD_SELECTOR] & 1) * 3;
    for (i = 0; i < count; i++) {
        FormationOffset *offset = &D_801E5E20[base + i];
        ChildPosition *first = actor->primary_children[i];
        ChildPosition *second = actor->secondary_children[i];
        int jitter = 0;
        /* Only bases 0 and 24 add a signed remainder to the short X coordinates. */
        if ((base == 0) | (base == 24)) {
            jitter = (s32)func_00022e60() % 15;
        }
        first->x1 = first->x2 = second->x1 = second->x2 = actor->world_x + offset->x + jitter;
        first->z1 = first->z2 = second->z1 = second->z2 = actor->world_z + offset->z;
        first->y1 = first->y2 = second->y1 = second->y2 = *(s16 *)&actor->world_y_bytes[2];
        /* The full X and Z coordinates scale offsets by 30 and omit the jitter. */
        first->x = second->x = actor->world_x + offset->x * 30;
        first->z = second->z = actor->world_z + offset->z * 30;
        first->y = second->y = *(s32 *)actor->world_y_bytes;
    }
}

/*
 * Build and return the support actor in record for command 0x3B. Playback
 * passes command at the roster index byte, after the three header bytes.
 * The producer follows that index with 0xFF, a count of up to three, the
 * side and a row selector. This function also marks all opposing actors.
 */
void *func_00224D18(void *record, u8 *command)
{
    BattleRosterRecord *actor = record;
    BattleRosterRecord *other;
    s32 row, i;
    s32 primary, secondary, side, flag, variant;
    s32 secondary_class;
    /* Member zero supplies the starting stats. Both sides use column 1. */
    if (!command[3]) {
        battle_roster_init_actor_from_army_member(actor, 0);
        row = D_801E5FE0[command[4]];
        actor->formation_column = 1;
    } else {
        battle_roster_init_actor_from_scenario_member(actor, 0);
        /* Set side bit 0x100 and bit 0x400 together on the scenario actor. */
        actor->battle_flags |= 0x500;
        row = D_801E5FD0[command[4]];
        actor->formation_column = 1;
    }
    actor->formation_row = row;
    /* The full selector indexes the row table. Only its parity selects child offsets. */
    actor->unknown98[CHILD_FLAGS] = command[1];
    actor->unknown98[CHILD_COUNT] = command[2];
    actor->unknown98[CHILD_SIDE] = command[3];
    actor->unknown98[CHILD_SELECTOR] = command[4];
    /* These two reads extend past the four encoded payload bytes. Their use is unresolved. */
    actor->unknown98[CHILD_FIELD_A9] = command[5];
    actor->unknown98[CHILD_FIELD_AA] = command[6];
    /*
     * Divide before multiplying and store as u16. At 101 maximum HP,
     * three soldiers start with 3 * 33 = 99 HP. No remainder is restored.
     */
    actor->hp = actor->unknown98[CHILD_COUNT] * (actor->max_hp / 3U);
    battle_roster_setup_actor_at_formation_position(actor, 0);
    func_00224AE0(actor);
    actor->member_index = 0;
    primary = actor->primary_class_id.word;
    secondary_class = actor->secondary_class_id.word;
    side = battle_actor_is_side_one(actor);
    flag = battle_actor_has_flag_10(actor);
    secondary = secondary_class;
    variant = battle_actor_find_weapon(actor);
    func_00207658(&primary, &secondary, &side, &flag, &variant, 1);
    /* Test the same bit 0x02 for each slot and append the pair if its primary child exists. */
    for (i = 0; (u32)i < 3; i++) {
        if (((actor->unknown98[CHILD_FLAGS] >> 1) & 1) && actor->primary_children[i]) {
            battle_scene_append_primary_node(actor->primary_children[i]);
            battle_scene_append_secondary_node(actor->secondary_children[i]);
        }
    }
    /*
     * Every occupied opposing row gets 0x800 regardless of status.
     * Command 0x3D later clears this bit across the roster.
     */
    for (i = 0; i < 20; i++) {
        int opposing;
        other = battle_roster_lookup_actor(i);
        if (!other) {
            continue;
        }
        if (!actor->unknown98[CHILD_SIDE]) {
            opposing = battle_actor_is_side_one(other);
        } else {
            opposing = battle_actor_is_side_zero(other);
        }
        if (opposing) {
            other->battle_flags |= 0x800;
        }
    }
    return actor;
}

const char rodata_002299c8[56] = "%s joined the battalion.\000\000\000\000%s was not persuaded.";
