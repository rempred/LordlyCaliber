#include "game/battle_roster_types.h"

typedef unsigned char u8;
typedef unsigned int u32;

extern u8 D_8016E470(int, int, int, int, unsigned short);
extern u8 D_8016DBD8(int, int);
extern int D_801C8B84(BattleRosterRecord *);
extern int D_801C8B68(BattleRosterRecord *);
extern int D_801C8D84(BattleRosterRecord *);
extern u8 D_8016F598(int);
extern int func_002347B8(BattleRosterRecord *);
extern u8 D_801976D9;
extern signed char D_801F6910[7][27];
extern signed char D_801F6A14[][5];
extern const double D_801F6DD8;
extern const double D_801F6DE0;
extern u8 D_801976DD;
extern u8 D_801976E9;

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
        return (actor->alignment - 50) * D_801F6DD8;
    if (element == 6)
        return (50 - actor->alignment) * D_801F6DE0;
    return D_801F6A14[element][actor->element];
}

static inline int battle_equipment_adjustment(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    int result = 0;
    if (D_801C8D84(target)) {
        if (actor->secondary_class_id.word == 20) {
            result = 5;
        } else {
            u8 first = D_8016F598(actor->equipment_slot_0);
            u8 second = D_8016F598(actor->equipment_slot_1);
            u8 third = D_8016F598(actor->equipment_slot_2);
            u8 fourth = D_8016F598(actor->equipment_slot_3);
            if ((first | second | third | fourth) & 1)
                result = 5;
        }
    }
    return result;
}

static inline int battle_mode_adjustment(BattleRosterRecord *target)
{
    u8 mode = (D_801976D9 & 0x80) ? 15 : D_801976D9;
    if (mode != 15 && mode != 19)
        return 0;
    if (D_801C8B84(target) && (D_801976DD & 8))
        return 3;
    if (D_801C8B68(target) && (D_801976E9 & 8))
        return 3;
    return 0;
}

float func_00234E68(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    u8 element;
    u32 row;
    u32 mode;
    float adjustment;
    int fatigue_penalty;
    if (!actor)
        return 0.0f;
    element = D_8016E470((u8)actor->action_id, actor->equipment_slot_0,
                         actor->equipment_slot_1, actor->equipment_slot_2,
                         actor->equipment_slot_3);
    row = D_8016DBD8(target->primary_class_id.bytes.low, target->secondary_class_id.bytes.low);
    row = (row - 1) % 7;
    mode = 15;
    if (!(D_801976D9 & 0x80))
        mode = D_801976D9;
    mode %= 27;
    adjustment = D_801F6910[row][mode];
    adjustment += battle_mode_adjustment(target);
    adjustment += battle_element_adjustment(element, target);
    adjustment += battle_equipment_adjustment(target, actor);
    adjustment += func_002347B8(target);
    if (!target || target->fatigue < 70)
        fatigue_penalty = 0;
    else if (target->fatigue < 80)
        fatigue_penalty = 5;
    else if (target->fatigue < 90)
        fatigue_penalty = 18;
    else
        fatigue_penalty = 40;
    return adjustment - fatigue_penalty;
}
