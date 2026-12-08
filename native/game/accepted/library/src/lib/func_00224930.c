#include "game/battle_roster_record.h"
#include "game/battle_record_flag.h"
#include "common/types.h"
#include "game/battle_roster_types.h"

typedef struct {
    u8 prefix[0x1C4];
    BattleRosterRecord roster[20];
} ReplacementRoster;
extern ReplacementRoster *g_battle_scene_context;

extern int battle_actor_has_flag_10(void *);
extern u16 func_0020C448(void *);
extern void func_00207658(int *, int *, int *, int *, int *, u32);
extern void func_001F0F6C(void *);
extern void func_001F102C(void *);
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
extern void func_0020CB64(BattleUnit *, BattleUnit *);

void *func_00224930(void *record, int new_class, int slot)
{
    BattleRosterRecord *replacement;
    BattleRosterRecord *peer;
    int primary, secondary, side, flag, variant;
    int primary_class;

#define source ((BattleRosterRecord *)record)
    new_class = (u8)new_class;
    primary_class = new_class;
    replacement = &g_battle_scene_context->roster[(u8)slot];
    if (source->secondary_class_id.word != source->primary_class_id.word) {
        primary_class = source->primary_class_id.word;
    }
    replacement->primary_class_id.word = primary_class;
    replacement->secondary_class_id.word = new_class;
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
    func_0020CBDC(replacement, 0);
    if (battle_actor_is_side_zero(source)) {
        peer = battle_roster_find_first_side_zero_with_flag_9();
    } else {
        peer = battle_roster_find_first_side_one_with_flag_9();
    }
    func_0020CB64((BattleUnit *)source, (BattleUnit *)peer);
    primary = replacement->primary_class_id.word;
    side = battle_actor_is_side_one(replacement);
    flag = battle_actor_has_flag_10(replacement);
    secondary = new_class;
    variant = func_0020C448(replacement);
    func_00207658(&primary, &secondary, &side, &flag, &variant, 1);
    func_001F0F6C(replacement->primary_children[0]);
    func_001F102C(replacement->secondary_children[0]);
    return replacement;
}

#undef source
