/* Complete leader normalizer, z64 [2AB574,2AB6BC), live 8023BE14.
 * Re-read each mutable scene slot, preserve both sides of a swap, and update
 * Actor slot fields. Registered linked primaries remain leader candidates;
 * their companions and unregistered high poses retain the original skip rule.
 * The primary query lives in body selection in this same resident Director slab.
 */
#include "body-actor.h"
extern s32 lc_private_pose(s32, s32, s32, s32);
void lc_leader_slots(void) {
    int i, target;
    PoseActor *actor, *other;
    BattleRosterRecord *row;
    u32 owner, flags;
    for (i = 0; i < 28; i++) {
        actor = g_cutscene_scene_manager->actors[i];
        if (!actor)
            continue;
        row = &g_battle_scene_context->roster[actor->unitIndex];
        owner = row->secondary_class_id.word;
        if ((owner == 10 || owner == 25 || owner == 123) && actor->animation >= 50 &&
            (!LC_PRIVATE_POSE_COUNT ||
             lc_private_pose(actor->source, actor->owner, actor->variant * 2 + actor->side,
                             actor->animation) < 0))
            continue;
        flags = row->battle_flags;
        if (!(flags & 512))
            continue;
        target = (flags >> 8) & 1;
        if (target == i)
            continue;
        other = g_cutscene_scene_manager->actors[target];
        g_cutscene_scene_manager->actors[target] = actor;
        g_cutscene_scene_manager->actors[i] = other;
        if (other)
            other->slot = i;
        actor->slot = target;
    }
}
