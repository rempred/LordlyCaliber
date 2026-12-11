#include "common/bcopy.h"
#include "game/battle_scene.h"

void *func_80070F30(unsigned int size);
void *func_800712C4(void *pointer);
void func_801EFAAC(void);
void battle_roster_write_back_members(void);

void func_002158E4(void)
{
    register BattleSceneContext *owner;
    u8 saved_value;
    BattleSceneContext *snapshot;

    snapshot = func_80070F30(sizeof(*snapshot));
    owner = g_battle_scene_context;
    /* KMC scheduling workaround: keep these identical operations in both
     * arms. A full null test propagates zero into the copy argument and
     * leaves a branch; this bit test disappears and preserves retail order.
     * The bit has no inferred meaning, and both paths perform the same work.
     */
    if ((unsigned int)owner & 1) {
        g_battle_command_stream->length = 0;
        func_00023460(owner, snapshot, sizeof(*snapshot));
        saved_value = g_battle_command_stream->resolution_byte;
    } else {
        g_battle_command_stream->length = 0;
        func_00023460(owner, snapshot, sizeof(*snapshot));
        saved_value = g_battle_command_stream->resolution_byte;
    }

    func_801EFAAC();
    g_battle_command_stream->resolution_byte = saved_value;
    func_00023460(snapshot->roster, g_battle_scene_context->roster, sizeof(snapshot->roster));
    func_00023460(snapshot->field_1524, g_battle_scene_context->field_1524, sizeof(snapshot->field_1524));
    func_00023460(&snapshot->root_node, &g_battle_scene_context->root_node,
                  sizeof(snapshot->root_node) + sizeof(snapshot->field_5134));
    func_00023460(snapshot->field_52C0, g_battle_scene_context->field_52C0, sizeof(snapshot->field_52C0));
    g_battle_scene_context->field_56C0 = snapshot->field_56C0;
    func_800712C4(snapshot);
    battle_roster_write_back_members();
}
