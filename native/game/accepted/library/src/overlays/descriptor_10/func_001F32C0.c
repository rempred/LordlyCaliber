#include "game/ovl14_scene.h"
#include "common/syncprintf.h"
#include "game/combat_selector.h"
#include "game/battle_roster_types.h"
#include "game/battle_record_flag.h"
#include "game/class_field_lookups.h"

extern char D_801CFDFC[];
extern int D_801CE8C4;
int rand(void);
void *battle_roster_lookup_actor(unsigned int);
u8 battle_formation_row_to_rank(int);
void func_0020FC7C(BattleRosterRecord *);
void *func_0002CD70(void *, int, unsigned int);
void memset_00023780(void *, int);
void func_00200480(void);
void func_0020F0BC(void);
void func_00205760(int);
void func_0025FBE0(void);
void func_00205778(int);
void func_00207A70(void);
void func_0020F3D4(void);

static __inline__ u32 random_selector_value(void)
{
    u32 first, second, third;
    first = rand();
    second = rand();
    third = rand();
    first <<= 18;
    first &= 0x0C000000u;
    second <<= 15;
    first |= second;
    first |= third;
    return first % 5u;
}

static inline void set_selector(Func001F0E64Record *record, u32 incomingSelector)
{
    u32 selector = incomingSelector;

    /* Only the sentinel test narrows the incoming selector. */
    if ((unsigned char)selector == 0xFF) return;
    if (selector == 0 && (record->field_48 & 2)) {
        selector = random_selector_value();
    }
    if (record->field_48 & 1) selector += 50;
    record->field_04 = selector;
    record->field_06 = -1;
    record->field_08 = 0;
    record->field_10 = 0;
    record->field_0E = 0;
    record->field_0C = 0;
    record->field_46 = 0;
    record->field_47 = 0;
    func_0002CD70(record->field_12, 0xFF, 16);
    memset_00023780(record->field_22, 16);
}

void func_001F32C0(int unused)
{
    int slot, index;
    unsigned int i;
    D_801CE8C4 = 0;
    func_00023940(D_801CFDFC);
    for (slot = 0; slot < 20; slot++) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(slot);
        if (battle_actor_is_absent_or_has_flag_0(actor)) continue;
        for (i = 0; i < 3; i++) {
            u8 *child = actor->primary_children[i];
            if (child)
                set_selector((Func001F0E64Record *)(child + 0x44), 0);
        }
        actor->actions_used = 0;
        actor->action_limit = (u8)class_get_row_attack_count(actor->primary_class_id.bytes.low,
            actor->secondary_class_id.bytes.low, battle_formation_row_to_rank(actor->formation_row));
    }
    for (index = 0; index < 20; index++)
        func_0020FC7C(battle_roster_lookup_actor(index));
    func_00200480();
    func_0020F0BC();
    func_00205760(2);
    func_0025FBE0();
    func_00205778(1);
    func_00207A70();
    func_0020F3D4();
}
