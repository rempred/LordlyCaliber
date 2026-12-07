#include "game/character_record.h"
#include "game/battle_roster_record.h"
#include "game/battle_record_flag.h"

extern u8 D_801976DC, D_801976E8, D_801971F0[][25];
extern float D_801976E0, D_801976EC;
extern u8 *D_801CE8BC, *D_801CE8C0;
void *battle_roster_lookup_actor(unsigned index);
int func_0020DA30(int position, float angle);
int func_0020C180(int class_id);
int func_0020BF34(int column);
int func_0020BF50(int row);
float func_001FF7EC(short x, short z);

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

static inline void position_actor(BattleRosterRecord *actor)
{
    actor->world_x = func_0020BF50(actor->formation_row);
    actor->world_z = func_0020BF34(actor->formation_column);
    *(int *)actor->world_y_bytes = (int)func_001FF7EC((short)actor->world_x, (short)actor->world_z);
}

void func_00214D30(void)
{
    int slot, index;
    CharacterRecord *character = 0;
    for (slot = 0; slot < 5; slot++) {
        unsigned group = D_801976DC;
        u8 *squad = D_801971F0[group];
        u8 *member = squad + slot;
        int position;
        if (!member[2])
            continue;
        if (group >= 30)
            break;
        character = &D_80193BC0[member[2]].record;
        position = func_0020DA30((D_801CE8C0 + slot)[0x836], D_801976E0);
        if (!character->hp && func_0020C180(character->secondary_class_id)) {
            u8 *current_member;
            index = 0;
            current_member = member;
            for (; index < 20; index++) {
                BattleRosterRecord *actor = (BattleRosterRecord *)(D_801CE8BC + 0x1C4) + index;
                int column = 2 - (u8)((u8)position % 3);
                if (already_present(current_member[2], 0) || actor->primary_class_id.word)
                    continue;
                battle_roster_init_actor_from_army_member(actor, current_member[2]);
                actor->formation_row = 8 - (u8)((u8)position / 3);
                actor->formation_column = column;
                ((u8 *)actor)[0xAC] = 0xFF;
                ((u8 *)actor)[0xAB] = 0xFF;
                actor->battle_flags = (actor->battle_flags & ~0x500u) | 1;
                position_actor(actor);
            }
        }
    }

    for (slot = 0; slot < 5; slot++) {
        unsigned group = D_801976E8;
        u8 *squad = D_801971F0[group];
        u8 *member = squad + slot;
        int position;
        if (!member[2])
            continue;
        if (group >= 30)
            character = &D_80195560[member[2]];
        position = func_0020DA30((D_801CE8C0 + slot)[0x84F], D_801976EC);
        if (!character->hp && func_0020C180(character->secondary_class_id)) {
            u8 *current_member;
            index = 0;
            current_member = member;
            for (; index < 20; index++) {
                BattleRosterRecord *actor = (BattleRosterRecord *)(D_801CE8BC + 0x1C4) + index;
                int column = (u8)((u8)position % 3);
                if (already_present(current_member[2], 1) || actor->primary_class_id.word)
                    continue;
                battle_roster_init_actor_from_scenario_member(actor, current_member[2]);
                actor->formation_row = (u8)((u8)position / 3);
                actor->formation_column = column;
                ((u8 *)actor)[0xAC] = 0xFF;
                ((u8 *)actor)[0xAB] = 0xFF;
                actor->battle_flags = actor->battle_flags | 0x501;
                position_actor(actor);
                break;
            }
        }
    }
}
