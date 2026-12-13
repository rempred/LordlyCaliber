/* Director body selection, z64 2A9364..2A985C, live 80239C04.
 * Reconstructed and compared against the original complete routine. Export
 * compiles this source into that same allocation. The generated mapping rows
 * immediately precede the relocated class-handle table; no additional hook.
 * Keep recursive arguments unresolved: each child resolves its own sentinels.
 */
#include "body-actor.h"
extern s32 lc_presentation;
extern void lc_actor_update(void *);
extern int lc_appearance0(u8, u8), lc_appearance1(u8, u8), lc_appearance2(u8, u8),
    lc_appearance3(u8, u8);
extern int lc_equipment(u16, u16, u16, u16);
extern void lc_fill(void *, int, int), lc_zero(void *, int);
extern void lc_prepare(s32 *, s32 *, s32 *, s32 *, s32 *, int), lc_pose(PoseActor *);
static int classify(PoseActor *);
s32 lc_private_pose(s32, s32, s32, s32);
int lc_body_select(s32 slot, s32 source, s32 owner, s32 state, s32 flag_b, s32 flag_a,
                   u8 keep_ground, u8 reuse_identity) {
    PoseActor *actor, *child;
    BattleRosterRecord *row;
    s32 src = source, own = owner, pose = state, b = flag_b, a = flag_a, item = 0;
    int i, j;
    if (slot == -1)
        return slot;
    actor = g_cutscene_scene_manager->actors[slot];
    if (!actor)
        return slot;
    if (src == -1)
        src = actor->source;
    if (own == -1)
        own = actor->owner;
    if (pose == -1)
        pose = actor->animation;
    if (b == -1)
        b = actor->side;
    if (classify(actor) == 2) {
        if (pose >= 50) {
            pose = lc_private_pose(src, own, (a == -1 ? actor->variant : a) * 2 + b, pose);
            if (pose < 0)
                return slot;
        } else
            pose += 50;
    }
    actor->slot = (u8)slot;
    actor->source = src;
    actor->animation = pose;
    actor->owner = own;
    actor->use_class = 1;
    actor->selector = pose;
    actor->cursor = -1;
    actor->wait = 0;
    actor->frame = 0;
    actor->offsetY = 0;
    actor->offsetX = 0;
    actor->scale = 1.0f;
    actor->update = lc_actor_update;
    actor->side = b;
    actor->presentation = lc_presentation;
    if (!keep_ground)
        actor->ground = 1;
    lc_fill(actor->values, 255, 16);
    lc_zero(actor->deltas, 16);
    if (a != -1)
        actor->variant = a;
    a = actor->variant;
    if (!reuse_identity && actor->unitIndex == 255) {
        for (i = 0; i < 28; i++) {
            for (j = 0; j < 28; j++) {
                child = g_cutscene_scene_manager->actors[j];
                if (child && child->unitIndex == i)
                    break;
            }
            if (j == 28)
                break;
        }
        actor->unitIndex = i == 28 ? 255 : i;
        actor->assigned = 1;
        row = &g_battle_scene_context->roster[actor->unitIndex];
        row->equipment_slot_0 = lc_appearance0(src, own);
        row->equipment_slot_1 = lc_appearance1(src, own);
        row->equipment_slot_2 = lc_appearance2(src, own);
        row->equipment_slot_3 = lc_appearance3(src, own);
    } else
        row = &g_battle_scene_context->roster[actor->unitIndex];
    item = (u16)lc_equipment(row->equipment_slot_0, row->equipment_slot_1, row->equipment_slot_2, row->equipment_slot_3);
    lc_prepare(&src, &own, &b, &a, &item, 1);
    lc_pose(actor);
    if (classify(actor) == 1)
        for (i = 0; i < 28; i++) {
            child = g_cutscene_scene_manager->actors[i];
            if (child && child->unitIndex == actor->unitIndex && classify(child) == 2)
                lc_body_select(i, source, owner, state, flag_b, flag_a, keep_ground,
                               reuse_identity);
        }
    return slot;
}
static int classify(PoseActor *actor) {
    BattleRosterRecord *row;
    if (actor->unitIndex == 255)
        return 0;
    row = &g_battle_scene_context->roster[actor->unitIndex];
    if (!row->primary_class_id.word || (row->secondary_class_id.word != 10 && row->secondary_class_id.word != 25 && row->secondary_class_id.word != 123))
        return 0;
    return 1 + (actor->sourceIndex == 1);
}

s32 lc_private_pose(s32 source, s32 owner, s32 flags, s32 state) {
#if LC_PRIVATE_POSE_COUNT
    PoseMap *end = (PoseMap *)lc_class_handles, *row = end - LC_PRIVATE_POSE_COUNT;
    u32 key;
    if ((u32)(source | owner | state | flags) > 255)
        return -2;
    key = ((u32)source << 24) | ((u32)owner << 16) | ((u32)flags << 8) | (u32)state;
    do {
        if (row->key == key)
            return row->secondary;
        ++row;
    } while (row != end);
    return -2;
#else
    return -2;
#endif
}
