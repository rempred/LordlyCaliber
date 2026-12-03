#include "game/battle_roster_types.h"

typedef unsigned char u8;
typedef unsigned int u32;

extern u8 D_8016E470(int, int, int, int, unsigned short);
extern u8 D_8016DBD8(int, int);
extern u8 D_801C9FA4(int);
extern int D_8016E458(int);
extern int D_801C8D84(BattleRosterRecord *);
extern int D_8016F580(int);
extern int func_002347B8(BattleRosterRecord *);
extern unsigned short D_801C8FB8(void *);
extern int D_8016F5E0(int);
extern signed char D_801F6A44[][7];
extern u8 D_801976D9;
extern signed char D_801F6910[7][27];
extern signed char D_801F6A14[][5];
extern signed char D_801F6A30[][3];

static inline float battle_element_adjustment(u32 element, BattleRosterRecord *actor)
{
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
    if (element == 5)
        return (actor->alignment - 50) * 0.1;
    if (element == 6)
        return (50 - actor->alignment) * 0.1;
    return D_801F6A14[element][actor->element];
}

static inline int battle_equipment_adjustment(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    int result = 0;
    if (D_801C8D84(target)) {
        if (actor->secondary_class_id.word == 20) {
            result = 5;
        } else {
            u8 first = D_8016F580(actor->equipment_slot_0);
            u8 second = D_8016F580(actor->equipment_slot_1);
            u8 third = D_8016F580(actor->equipment_slot_2);
            u8 fourth = D_8016F580(actor->equipment_slot_3);
            if ((first | second | third | fourth) & 1)
                result = 5;
        }
    }
    return result;
}

static inline int battle_equipment_element_adjustment(BattleRosterRecord *actor)
{
    u8 element = D_8016E470((u8)actor->action_id, actor->equipment_slot_0,
                            actor->equipment_slot_1, actor->equipment_slot_2,
                            actor->equipment_slot_3);
    u8 equipment_element = D_8016F5E0(D_801C8FB8(actor));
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
    return D_801F6A44[equipment_element][element];
}

float func_002351D4(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    u8 element = D_8016E470((u8)actor->action_id, actor->equipment_slot_0,
                            actor->equipment_slot_1, actor->equipment_slot_2,
                            actor->equipment_slot_3);
    u32 row = D_8016DBD8(actor->primary_class_id.bytes.low, actor->secondary_class_id.bytes.low);
    u32 mode = 15;
    float adjustment;
    u8 formation;
    int fatigue_penalty;
    row = (row - 1) % 7;
    if (!(D_801976D9 & 0x80))
        mode = D_801976D9;
    mode %= 27;
    adjustment = D_801F6910[row][mode];
    adjustment += battle_element_adjustment(element, actor);
    adjustment += battle_equipment_element_adjustment(actor);
    formation = D_801C9FA4(actor->formation_row);
    adjustment += D_801F6A30[(u8)D_8016E458((u8)actor->action_id)][formation];
    adjustment += battle_equipment_adjustment(actor, target);
    adjustment += func_002347B8(actor);
    if (!actor || actor->fatigue < 70)
        fatigue_penalty = 0;
    else if (actor->fatigue < 80)
        fatigue_penalty = 5;
    else if (actor->fatigue < 90)
        fatigue_penalty = 18;
    else
        fatigue_penalty = 40;
    return adjustment - fatigue_penalty;
}
