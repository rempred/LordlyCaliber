#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/character_record.h"
#include "game/record_name_selection.h"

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

typedef struct BattleSceneContext {
    u8 pad_0000[0x1C4];
    BattleRosterRecord roster[20];
    u8 pad_1524[0x6050 - 0x1524];
    BattleRosterRecord *promoted_soldier;
    BattleRosterRecord *promoted_replacement;
} BattleSceneContext;

enum {
    BATTLE_ROSTER_CAPACITY = 20,
    CHARACTER_TABLE_CAPACITY = 100,
    SQUAD_MEMBER_COUNT = 5,
    CLASS_FIGHTER = 2,
    CLASS_AMAZON = 4,
    BATTLE_FLAG_PROMOTED = 0x800,
    INVALID_MEMBER_INDEX = 0xFF,
    SOLDIER_RESERVE_OFFSET = 0xC5,
    MAX_LEADER_PROMOTION_BONUS = 99
};

/* Direct-address views preserve the zero-relocation loads/stores in the accepted object. */
#define PLAYER_CHARACTER_TABLE_DIRECT ((CharacterRecord56 *)0x80193BC0U)
#define PLAYER_SOLDIER_STATE_DIRECT ((u8 *)0x80191010U)

extern u8 g_player_soldier_hp_table[];
extern u8 *g_battle_scene_context;

void *battle_roster_lookup_actor(unsigned index);
void memset_00023780(void *destination, int count);
int func_0020F9AC(int item);
u8 func_8016C048(void);
void func_8016C0C8(u8 member_index);
int func_0020D444(int hp, int max_hp);
int func_0020D490(int max_hp, int count);
void func_002248B0(u8 *record, int class_id);
void func_001F0F6C(void *child);
void func_001F102C(void *child);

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

static inline int find_empty_player_character_slot(void)
{
    int slot;

    for (slot = 1; slot < CHARACTER_TABLE_CAPACITY; slot++) {
        if (!PLAYER_CHARACTER_TABLE_DIRECT[slot].record.primary_class_id) {
            return slot;
        }
    }
    return 0;
}

static inline BattleRosterRecord **battle_scene_actor_slot(BattleRosterRecord **slot)
{
    return slot;
}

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

void battle_promote_soldier_to_character(void)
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

    destination = find_empty_player_character_slot();
    leader = battle_roster_find_first_side_zero_with_flag_9();
    gender = g_player_character_records[leader->member_index].record.gender;
    record_offset = destination * (int)sizeof(*character);
    character = (CharacterRecord56 *)(record_offset + (u32)g_player_character_records);
    memset_00023780(character, sizeof(*character));
    if (func_0020F9AC(25)) {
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
        /* The class transfer reads the selected byte back before writing both fields. */
        ((CharacterRecord56 *)((u8 *)PLAYER_CHARACTER_TABLE_DIRECT + offset))->record.primary_class_id =
            entry->record.secondary_class_id =
                ((volatile CharacterRecord56 *)entry)->record.secondary_class_id;
    }

    name_index = destination;
    g_player_character_records[destination].field_34 = func_8016C048();
    character_init_stats_to_level(&g_player_character_records[destination].record,
                                  g_player_character_records[0].record.level);
    character_assign_name(0, name_index);
    func_8016C0C8(name_index);

    for (index = 0; (int)index < BATTLE_ROSTER_CAPACITY; index++) {
        unsigned squad_slot;

        replacement = &((BattleSceneContext *)g_battle_scene_context)->roster[index];
        if (replacement->primary_class_id.word) {
            continue;
        }
        battle_roster_init_actor_from_army_member(replacement, destination);
        replacement->formation_row = soldier->formation_row;
        replacement->formation_column = soldier->formation_column;
        func_0020CBDC(replacement, 0);
        copy_child_transform(replacement, soldier);
        func_002248B0((u8 *)replacement, replacement->secondary_class_id.word);
        func_001F0F6C(replacement->primary_children[0]);
        func_001F102C(replacement->secondary_children[0]);
        soldier->battle_flags |= BATTLE_FLAG_PROMOTED;
        replacement->battle_flags |= BATTLE_FLAG_PROMOTED;
        ((BattleChildSprite *)replacement->primary_children[0])->field_34 =
            ((BattleChildSprite *)replacement->secondary_children[0])->field_34 = 0;
        ((u16 *)g_player_soldier_hp_table)[soldier->member_index] = soldier->hp =
            func_0020D490(soldier->max_hp, func_0020D444(soldier->hp, soldier->max_hp) - 1);
        *battle_scene_actor_slot(&((BattleSceneContext *)g_battle_scene_context)->promoted_soldier) = soldier;
        *battle_scene_actor_slot(&((BattleSceneContext *)g_battle_scene_context)->promoted_replacement) = replacement;

        squad = &g_squad_records[g_battle_side0_source.squad_index];
        for (squad_slot = 0; squad_slot < SQUAD_MEMBER_COUNT; squad_slot++) {
            if (squad->members[squad_slot] == soldier->member_index) {
                break;
            }
        }
        squad->members[squad_slot] = replacement->member_index;
        ((u16 *)g_player_soldier_hp_table)[soldier->member_index] = 0;
        PLAYER_SOLDIER_STATE_DIRECT[soldier->member_index] = 0;
        g_player_soldier_hp_table[SOLDIER_RESERVE_OFFSET] +=
            func_0020D444(soldier->hp, soldier->max_hp);
        soldier->member_index = INVALID_MEMBER_INDEX;
        break;
    }

    g_player_character_records[leader->member_index].field_37 = 0;
    g_player_character_records[leader->member_index].field_36 += 20;
    if (g_player_character_records[leader->member_index].field_36 >= 100) {
        g_player_character_records[leader->member_index].field_36 = MAX_LEADER_PROMOTION_BONUS;
    }
}
