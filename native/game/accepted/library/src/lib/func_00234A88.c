#include "game/battle_roster_types.h"

extern unsigned char attack_get_effective_element(int, int, int, int, unsigned short);
extern unsigned short battle_actor_find_weapon(void *);
extern int equipment_get_element(int);
extern signed char D_801F6A44[][7];

int func_00234A88(BattleRosterRecord *actor)
{
    unsigned char element = attack_get_effective_element((unsigned char)actor->action_id,
                                         actor->equipment_slot_0, actor->equipment_slot_1,
                                         actor->equipment_slot_2, actor->equipment_slot_3);
    unsigned char row = equipment_get_element(battle_actor_find_weapon(actor));

    switch (element) {
    case 1: case 2: case 3: case 4: case 5: case 6:
        break;
    case 11:
        element = 3;
        break;
    case 12:
        element = 4;
        break;
    case 9: case 13:
        element = 1;
        break;
    case 10: case 14:
        element = 2;
        break;
    default:
        element = 0;
        break;
    }
    return D_801F6A44[row][element];
}
