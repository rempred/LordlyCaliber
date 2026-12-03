#ifndef OB64_GAME_BATTLE_DISPATCH_DESCRIPTOR_H
#define OB64_GAME_BATTLE_DISPATCH_DESCRIPTOR_H

#include "game/battle_roster_types.h"

typedef struct BattleDispatchDescriptor {
    unsigned char header[9];
    unsigned char unknown09[3];
    int count;
    int ids[10];
    unsigned short halfwords[10];
    unsigned char primary[10];
    unsigned char bytes[10];
    signed short values[10];
    unsigned char secondary[10];
    unsigned char unknown7E[2];
} BattleDispatchDescriptor;

typedef BattleDispatchDescriptor DispatchDescriptor;
typedef BattleDispatchDescriptor ResolutionDescriptor;

void func_00237E2C(BattleDispatchDescriptor *packet, int pattern, int target);
void func_00238D94(BattleDispatchDescriptor *packet, unsigned char action, BattleRosterRecord *actor);
void func_00239338(BattleDispatchDescriptor *descriptor, BattleRosterRecord *first,
                   BattleRosterRecord *second, BattleRosterRecord *third);

#endif
