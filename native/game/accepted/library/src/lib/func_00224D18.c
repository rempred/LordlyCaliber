#include "game/battle_roster_record.h"
#include "game/battle_record_flag.h"
#include "common/types.h"
#include "game/battle_roster_types.h"
extern void func_00224AE0(BattleRosterRecord *actor);

extern int battle_actor_has_flag_10(void *);
extern u16 battle_actor_find_weapon(void *);
extern void func_00207658(int *, int *, int *, int *, int *, u32);
extern void func_001F0F6C(void *);
extern void func_001F102C(void *);

extern s32 D_801E5FE0[], D_801E5FD0[];
extern void *battle_roster_lookup_actor(u32);
void *func_00224D18(void *record, u8 *command)
{
    BattleRosterRecord *actor = record;
    BattleRosterRecord *other;
    s32 row, i;
    s32 primary, secondary, side, flag, variant;
    s32 secondary_class;
    if (!command[3]) {
        battle_roster_init_actor_from_army_member(actor, 0);
        row = D_801E5FE0[command[4]];
        actor->formation_column = 1;
    } else {
        battle_roster_init_actor_from_scenario_member(actor, 0);
        actor->battle_flags |= 0x500;
        row = D_801E5FD0[command[4]];
        actor->formation_column = 1;
    }
    actor->formation_row = row;
    ((u8 *)actor)[0xA5] = command[1];
    ((u8 *)actor)[0xA6] = command[2];
    ((u8 *)actor)[0xA7] = command[3];
    ((u8 *)actor)[0xA8] = command[4];
    ((u8 *)actor)[0xA9] = command[5];
    ((u8 *)actor)[0xAA] = command[6];
    actor->hp = ((u8 *)actor)[0xA6] * (actor->max_hp / 3U);
    func_0020CBDC(actor, 0);
    func_00224AE0(actor);
    actor->member_index = 0;
    primary = actor->primary_class_id.word;
    secondary_class = actor->secondary_class_id.word;
    side = battle_actor_is_side_one(actor);
    flag = battle_actor_has_flag_10(actor);
    secondary = secondary_class;
    variant = battle_actor_find_weapon(actor);
    func_00207658(&primary, &secondary, &side, &flag, &variant, 1);
    for (i = 0; (u32)i < 3; i++) {
        if (((((u8 *)actor)[0xA5] >> 1) & 1) && actor->primary_children[i]) {
            func_001F0F6C(actor->primary_children[i]);
            func_001F102C(actor->secondary_children[i]);
        }
    }
    for (i = 0; i < 20; i++) {
        int opposing;
        other = battle_roster_lookup_actor(i);
        if (!other) {
            continue;
        }
        if (!((u8 *)actor)[0xA7]) {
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
