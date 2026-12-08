#include "common/bcopy.h"
typedef unsigned char u8;

extern void *g_battle_scene_context;
extern u8 *g_battle_command_stream;

void *func_80070F30(unsigned int size);
void *func_800712C4(void *pointer);
void func_801EFAAC(void);
void battle_roster_write_back_members(void);

void func_002158E4(void)
{
    register void *owner;
    u8 saved_value;
    u8 *snapshot;

    snapshot = func_80070F30(0x6094);
    owner = g_battle_scene_context;
    /* KMC scheduling workaround: keep these identical operations in both
     * arms. A full null test propagates zero into the copy argument and
     * leaves a branch; this bit test disappears and preserves retail order.
     * The bit has no inferred meaning, and both paths perform the same work.
     */
    if ((unsigned int)owner & 1) {
        *(int *)(g_battle_command_stream + 0x814) = 0;
        func_00023460(owner, snapshot, 0x6094);
        saved_value = g_battle_command_stream[0x82E];
    } else {
        *(int *)(g_battle_command_stream + 0x814) = 0;
        func_00023460(owner, snapshot, 0x6094);
        saved_value = g_battle_command_stream[0x82E];
    }

    func_801EFAAC();
    g_battle_command_stream[0x82E] = saved_value;
    func_00023460(snapshot + 0x1C4, (u8 *)g_battle_scene_context + 0x1C4, 0x1360);
    func_00023460(snapshot + 0x1524, (u8 *)g_battle_scene_context + 0x1524, 0x3C00);
    func_00023460(snapshot + 0x5124, (u8 *)g_battle_scene_context + 0x5124, 0x19C);
    func_00023460(snapshot + 0x52C0, (u8 *)g_battle_scene_context + 0x52C0, 0x400);
    *(int *)((u8 *)g_battle_scene_context + 0x56C0) = *(int *)(snapshot + 0x56C0);
    func_800712C4(snapshot);
    battle_roster_write_back_members();
}
