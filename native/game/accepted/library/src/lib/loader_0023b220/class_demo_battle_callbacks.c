/*
 * Install the class demo's BattleCallbacks table at D_801D0810.
 * The roster callbacks flag completion and time the target's reaction.
 */
#include "common/types.h"
#include "game/battle_callbacks.h"
#include "game/combat_selector.h"

typedef struct {
    BattleChildCallback callback;
    u8 unk_04[0x2E - 4];
    s16 field_2E[3];
    u8 unk_34[0x44 - 0x34];
    u8 field_44[1];
} Child23B;

typedef struct {
    Child23B *children[3];
    u8 unk_0C[0x80 - 0x0C];
    s32 field_80;
    u8 unk_84[4];
    s32 field_88;
    u8 unk_8C[0xA0 - 0x8C];
    s32 field_A0;
    u8 field_A4;
    u8 unk_A5[2];
    u8 field_A7;
} ChildGroup23B;

typedef struct {
    u8 unk00[0xD0];
    u8 bD0;
} Ent23B;

static BattleCallbacks D_801EFCB0;
extern u8 (*D_801D0738)[3];

void *battle_roster_lookup_actor(unsigned int actor_index);
s32 func_0023B680(s32 value);
s32 battle_evaluate_playback_length(void *record, s32 selector, s32 *out);

void func_0023B220(void) {
    D_801D0810 = &D_801EFCB0;
}

int func_0023B234(void)
{
    return 1;
}

void func_0023B23C(int frame_address)
{
    (void)frame_address;
}

void func_0023B244(s32 selector)
{
}

void func_0023B24C(s16 index)
{
    Ent23B *record = battle_roster_lookup_actor(index);

    record->bD0 = 1;
}

void func_0023B274(s16 index, s32 value)
{
    ChildGroup23B *record = (ChildGroup23B *)battle_roster_lookup_actor(index);
    u32 i;

    if (func_0023B680(record->field_80) != 0 || index == 1) {
        record->field_88 = value;
        for (i = 0; i < 3; i++) {
            if (record->children[i] != 0) {
                record->children[i]->callback = func_001F7370;
            }
        }
    } else {
        record->field_A0 = 10;
        record->field_88 = battle_evaluate_playback_length(record->children[0]->field_44, 0x11, 0) + value;
        for (i = 0; i < 3; i++) {
            if (record->children[i] != 0) {
                record->children[i]->field_2E[0] = D_801D0738[record->field_A4][0];
                record->children[i]->field_2E[1] = D_801D0738[record->field_A4][1];
                record->children[i]->field_2E[2] = D_801D0738[record->field_A4][2];
                func_001F0E64((Func001F0E64Record *)record->children[i]->field_44, 0x11);
            }
        }
    }
    record->field_A7 = record->field_88 / 2;
}

int func_0023B3D4(BattleRosterRecord *record)
{
    return record->unknown98[0xA4 - 0x98];
}

static u8 s_pad_801EFCA4[12] = { 0 };
static BattleCallbacks D_801EFCB0 = {
    func_0023B234, func_0023B23C, func_0023B244,
    func_0023B24C, func_0023B274, func_0023B3D4,
};
static u8 s_pad_801EFCC8[8] = { 0 };
