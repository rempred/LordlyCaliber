#include "game/ovl04_window_records.h"
#include "game/ovl14_slot_callbacks.h"
#include "game/scenario_loader_165fc0.h"
#include "common/types.h"
typedef struct {
    u8 pad[0x5C];
    u8 choice, pad5D[3];
    void *value;
    u8 tick, field65, field66, field67, field68, field69;
} Selection;
extern Selection *D_8021EF00;
extern u8 D_800E7AB8;
extern void *g_scenario_resource_containers;
extern s16 D_800E7AD2;
extern s16 D_800E7A36, D_800E7A38, D_800E7A3A, D_800E7A3C;
extern u8 D_800E7A32[];

extern u8 D_800E7A33;
extern s32 D_800E7A54;
extern s16 D_800E91D0;

void func_0016D6A4(s32 slot)
{
    s32 byte_offset;
    u8 *flags = D_800E7A32;
    D_800E7A44.update = func_0016D7E8;
    D_800E7A44.draw = func_0016DACC;
    D_800E7A44.size = 0x6C;
    D_800E7A54 = 0;
    D_800E91D0 = slot;
    *flags |= 8;
    D_800E7A33 |= 1;
    *flags |= 9;
    D_8021EF00->choice = D_800E7AB8;
    D_8021EF00->value = g_scenario_resource_containers;
    D_8021EF00->tick = 0;
    D_8021EF00->field65 = 13;
    D_8021EF00->field66 = 0;
    D_8021EF00->field67 = 15;
    D_8021EF00->field69 = D_8021EF00->choice;
    byte_offset = D_800E7AD2 * 0xA8;
    D_800E7A36 = *(s16 *)((u8 *)&g_state_slot_records[0].x + byte_offset);
    D_800E7A3A = *(s16 *)((u8 *)&g_state_slot_records[0].x2 + byte_offset);
    D_800E7A38 = *(s16 *)((u8 *)&g_state_slot_records[0].y + byte_offset);
    D_800E7A3C = *(s16 *)((u8 *)&g_state_slot_records[0].y2 + byte_offset);
}
