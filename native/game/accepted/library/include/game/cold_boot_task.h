#ifndef OB64_GAME_COLD_BOOT_TASK_H
#define OB64_GAME_COLD_BOOT_TASK_H
#include "common/types.h"

#include "game/battle_roster_types.h"

/* Each observed profile has at most seven entries in the 0x84 allocation. */
typedef struct TerminalProfile {
    int index;
    int count;
    int duration;
    float first[7];
    unsigned char gap28[0xC];
    float second[7];
    unsigned char gap50[0xC];
    float output[7];
    unsigned char gap78[0xC];
} TerminalProfile;

typedef struct TerminalMotionState {
    unsigned char prefix[0x1C];
    short currentX;
    short currentY;
    short currentZ;
    unsigned char gap22[0x1E];
    BattleRosterRecord *actor;
    unsigned char gap44[0x54];
    float destinationX;
    float destinationZ;
    float startX;
    float startZ;
    float phaseX;
    float phaseZ;
    float incrementX;
    float incrementZ;
    int wordB8;
    TerminalProfile *profile;
} TerminalMotionState;
typedef struct {
    u8 reserved[0x22];
    u16 stats[7];
    u8 reserved_30[0x18];
    s32 primary_class, secondary_class;
} BootActor;

typedef struct Task23 Task23;
typedef int (*Task23Callback)(int command, Task23 *task);
struct Task23 {
    u16 next;
    u8 unk02[2];
    Task23Callback fn;
    u16 state, nextState;
    s16 hC, hE;
    u8 unk10[0x20];
};

Task23 *func_0023B588(Task23Callback callback);
void func_0023B5FC(Task23 *task);
int func_0023C114(int command, Task23 *task);
int func_00241BE8(int command, Task23 *task);
Task23 *func_0023D050(u8 *actors);
void func_0023B66C(Task23 *task);
void func_0023B6C4(TerminalMotionState *state, int x, int z);
void func_0023BA34(TerminalMotionState *state, BattleRosterRecord *target);
void func_002418A8(BattleRosterRecord *actor, u8 mode);

void func_0023F638(u8 class_id);
void func_0023FDCC(BootActor *actor);

#endif
