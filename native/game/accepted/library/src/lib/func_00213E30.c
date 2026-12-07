#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/character_record.h"
#include "game/record_name_selection.h"

extern u8 D_801976DC, D_801971F0[][25];
extern u8 D_80190EBC[];
extern u8 *D_801CE8BC;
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

#define CHILD_FIELD(child, type, offset) (*(type *)((u8 *)(child) + (offset)))
#define COPY_CHILD(type, offset) \
    CHILD_FIELD(replacement->primary_children[0], type, offset) = \
    CHILD_FIELD(replacement->secondary_children[0], type, offset) = \
    CHILD_FIELD(soldier->primary_children[0], type, offset)

static inline BattleRosterRecord *find_soldier(void)
{
    int index;
    for (index = 0; index < 20; index++) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(index);
        if (!battle_actor_is_absent_or_has_flag_0(actor) && !battle_actor_is_side_one(actor) &&
            !battle_actor_has_flag_1(actor) && !battle_actor_has_flag_12(actor) &&
            battle_actor_secondary_class_is_one(actor))
            return actor;
    }
    return 0;
}

void func_00213E30(void)
{
    BattleRosterRecord *soldier = find_soldier();
    BattleRosterRecord *leader, *replacement;
    CharacterRecord56 *character;
    int slot, destination;
    int gender, record_offset, class_id;
    int name_index;
    u8 *squad;
    unsigned index;

    {
        int row_offset;
        slot = 1;
        row_offset = sizeof(*character);
        do {
            if (!((u8 *)0x80193BD1)[row_offset]) {
                destination = slot;
                goto found;
            }
            row_offset += sizeof(*character);
        } while (++slot < 100);
        destination = 0;
    }
found:
    leader = battle_roster_find_first_side_zero_with_flag_9();
    gender = D_80193BC0[leader->member_index].record.gender;
    record_offset = destination * (int)sizeof(*character);
    character = (CharacterRecord56 *)(record_offset + (u32)D_80193BC0);
    memset_00023780(character, sizeof(*character));
    if (func_0020F9AC(25))
        gender ^= 1;
    {
        int offset = destination * (int)sizeof(*character);
        CharacterRecord56 *entry = character;
        if (!gender)
            entry->record.secondary_class_id = 2;
        else
            entry->record.secondary_class_id = 4;
        /* The class transfer reads the selected byte back before writing both fields. */
        ((u8 *)0x80193BD1)[offset] = entry->record.secondary_class_id =
            ((volatile CharacterRecord56 *)entry)->record.secondary_class_id;
    }
    name_index = destination;
    D_80193BC0[destination].field_34 = func_8016C048();
    func_0004501C(&D_80193BC0[destination].record, D_80193BC0[0].record.level);
    func_00041c20(0, name_index);
    func_8016C0C8(name_index);
    for (index = 0; (int)index < 20; index++) {
        unsigned squad_slot;
        replacement = (BattleRosterRecord *)(D_801CE8BC + (index * 0xF8 + 0x1C4));
        if (replacement->primary_class_id.word)
            continue;
        battle_roster_init_actor_from_army_member(replacement, destination);
        replacement->formation_row = soldier->formation_row;
        replacement->formation_column = soldier->formation_column;
        func_0020CBDC(replacement, 0);
        COPY_CHILD(int, 4);
        COPY_CHILD(int, 8);
        COPY_CHILD(int, 12);
        COPY_CHILD(u16, 0x1C);
        COPY_CHILD(u16, 0x1E);
        COPY_CHILD(u16, 0x20);
        COPY_CHILD(u16, 0x28);
        COPY_CHILD(u16, 0x2A);
        COPY_CHILD(u16, 0x2C);
        func_002248B0((u8 *)replacement, replacement->secondary_class_id.word);
        func_001F0F6C(replacement->primary_children[0]);
        func_001F102C(replacement->secondary_children[0]);
        soldier->battle_flags |= 0x800;
        replacement->battle_flags |= 0x800;
        CHILD_FIELD(replacement->primary_children[0], u16, 0x34) =
            CHILD_FIELD(replacement->secondary_children[0], u16, 0x34) = 0;
        ((u16 *)D_80190EBC)[soldier->member_index] = soldier->hp =
            func_0020D490(soldier->max_hp, func_0020D444(soldier->hp, soldier->max_hp) - 1);
        *(BattleRosterRecord **)(D_801CE8BC + 0x6050) = soldier;
        *(BattleRosterRecord **)(D_801CE8BC + 0x6054) = replacement;
        squad = D_801971F0[D_801976DC];
        for (squad_slot = 0; squad_slot < 5; squad_slot++)
            if ((squad + squad_slot)[2] == soldier->member_index)
                break;
        (squad + squad_slot)[2] = replacement->member_index;
        ((u16 *)D_80190EBC)[soldier->member_index] = 0;
        ((u8 *)0x80191010)[soldier->member_index] = 0;
        D_80190EBC[0xC5] += func_0020D444(soldier->hp, soldier->max_hp);
        soldier->member_index = 0xFF;
        break;
    }
    D_80193BC0[leader->member_index].field_37 = 0;
    D_80193BC0[leader->member_index].field_36 += 20;
    if (D_80193BC0[leader->member_index].field_36 >= 100)
        D_80193BC0[leader->member_index].field_36 = 99;
}
