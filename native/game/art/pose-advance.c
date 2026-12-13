/* Complete Actor pose interpreter, z64 29E218..29E70C, live 8022E9E8.
 * Legacy effects, signed movement and both sound paths retain original order.
 * Registered private states bypass only the fixed-body clamp. Opcode22 extends
 * state transfers to the same signed-halfword domain as the Actor state fields.
 */
#include "body-actor.h"
extern int lc_registered_pose(s32, s32, s32, u16);
extern int lc_visual_policy(s32);
extern int lc_plain_record(s32, s16, s32, u8, u8 *, u8 *, u8 *);
extern int lc_body_record(s32, s32, u8, s16, s16, s32, u8 *, u8 *, u8 *);
extern void lc_fill(void *, int, int);
extern u16 lc_sounds[], lc_sound_pairs[];
extern float lc_sound_origin[];
extern void lc_project(float *, u32 *, void *);
extern void lc_sound(void *, u16);
extern u8 lc_sound_match[], lc_sound_default[];
extern void lc_linked_sound(void *, s32, s32, u8, u8, u8);
int lc_advance_pose(PoseActor *actor) {
    u8 op = 1, a, b, c;
    int i, value, key, x;
    u32 projected[2];
    BattleRosterRecord *row;
    u8 *object, *dst;
    void *sound_context;
    float point[3];
    while (actor->wait <= 0) {
        actor->cursor++;
        if (!actor->use_class)
            op = lc_plain_record(actor->source, actor->selector, actor->cursor, actor->variant,
                                 &a, &b, &c);
        else {
            s16 source = (s16)actor->source;
            if (
#if LC_BODY_POLICY
                (source == -1 || (lc_visual_policy(source) & 1024)) &&
#else
                ((u16)(source - 135) < 2 || source == 161 || source == -1) &&
#endif
                (!LC_PRIVATE_POSE_COUNT ||
                 !lc_registered_pose(actor->source, actor->owner,
                                     actor->variant * 2 + actor->side, actor->selector)))
                actor->selector = actor->selector < 50 ? 0 : 50;
            op = lc_body_record(actor->source, actor->owner, actor->variant, actor->side,
                                actor->selector, actor->cursor, &a, &b, &c);
        }
        if (op == 0)
            actor->wait = 2;
        else if (op == 1) {
            actor->frame = a;
            actor->wait = b;
        } else if (op == 21) {
            actor->frame = a + b * 256;
            actor->wait = c;
        } else if (op == 2) {
            actor->x -= (s8)a;
            actor->z -= (s8)b;
        } else if (op == 3)
            actor->wait = a;
        else if (op == 4)
            actor->cursor = a - 1;
        else if (op == 5 || (LC_WIDE_STATE && op == 22)) {
            actor->previous = actor->selector;
            actor->selector = a + (op == 22 ? b * 256 : 0);
            actor->cursor = -1;
        } else if (op == 12) {
            actor->x += (s8)a;
            actor->y += (s8)b;
            actor->z += (s8)c;
        } else if (op == 13 || op == 16) {
            dst = op == 16 ? (u8 *)actor->deltas : actor->values;
            if (a == 255)
                lc_fill(dst, b, 16);
            else
                dst[a] = b;
        } else if ((u32)(op - 17) < 4) {
            sound_context = op < 19 ? lc_sound_match : lc_sound_default;
            key = a * 256 + b;
            if (op & 1)
                value = lc_sounds[key];
            else if (!actor->use_class) {
                point[0] = lc_sound_origin[0];
                point[1] = lc_sound_origin[1];
                point[2] = lc_sound_origin[2];
                lc_project(point, projected, actor->transform);
                x = (int)point[0];
                if ((u32)(key - 590) < 171)
                    value = lc_sounds[key + (x < 106 ? 2 : x < 213 ? 1 : 0)];
                else
                    value = lc_sound_pairs[key * 2 + (x < 160 ? 0 : 1)];
            } else {
                row = &g_battle_scene_context->roster[actor->unitIndex];
                object = row->primary_children[actor->sourceIndex];
                if (object)
                    lc_linked_sound(object + 0x44, row->primary_class_id.word, row->secondary_class_id.word, a, b, op);
                continue;
            }
            lc_sound(sound_context, value);
        }
    }

    for (i = 0; i < 16; i++) {
        value = actor->values[i] + actor->deltas[i];
        actor->values[i] = value < 0 ? 0 : value > 255 ? 255 : value;
    }
    actor->wait -= 2;
    return op;
}
