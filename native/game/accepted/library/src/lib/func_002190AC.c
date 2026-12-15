/*
 * Calculate post-battle XP for a member of side zero. Weight each share
 * by level difference and opponent size, then apply the item 29 bonus.
 */
#include "game/battle_clash.h"
#include "game/battle_scene.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "common/types.h"

void *battle_roster_lookup_actor(unsigned index);
u8 class_get_unit_size(int primary_class_id, int secondary_class_id);
int battle_get_clash_flag_08(void);
int battle_get_session_flags(void);
int battle_side_zero_squad_has_item(int item);
float ceil_f32(float value);

#define MAXIMUM(a, b) ((a) > (b) ? (a) : (b))
#define MINIMUM(a, b) ((a) < (b) ? (a) : (b))
#define CLAMP_XP(value) MINIMUM(MAXIMUM(value, 1.0f), 100.0f)

int func_002190AC(BattleRosterRecord *member)
{
    u8 levels[8], sizes[8];
    int count, recipients, index, base_xp;
    float xp = 0.0f;
    BattleRosterRecord *actor;
    if (g_battle_side0_source.squad_index >= 30)
        return 0;
    count = 0;
    recipients = 0;
    for (; count < g_battle_scene_context->field_608D; count++) {
        levels[count] = g_battle_scene_context->field_608E[count];
        sizes[count] = 1;
    }
    for (index = 0; index < 20; index++) {
        actor = battle_roster_lookup_actor(index);
        if (!actor)
            continue;
        if (battle_actor_is_side_zero(actor) && !battle_actor_is_absent_or_has_flag_0(actor))
            recipients += !battle_actor_has_flag_1(actor);
        if (battle_actor_is_side_one(actor) && !battle_actor_has_flag_12(actor) && !actor->hp) {
            levels[count] = actor->level;
            sizes[count] = class_get_unit_size(actor->primary_class_id.bytes.low, actor->secondary_class_id.bytes.low);
            count++;
        }
    }
    if (!recipients)
        return 0;
    if (battle_actor_is_side_zero(member) && !battle_actor_is_absent_or_has_flag_0(member) &&
        !battle_actor_secondary_class_is_one(member) && !battle_actor_has_flag_1(member) && member->level < 99) {
        base_xp = 1;
        if (battle_get_clash_flag_08() || battle_get_session_flags())
            base_xp = 0;
        if (count) {
            int opponent;
            for (opponent = 0; opponent < count; opponent++) {
                float difference = levels[opponent] - member->level + 8;
                float weight = MAXIMUM(difference, 1.0f);
                float award = weight * weight / recipients;
                if (!sizes[opponent])
                    award *= 0.8;
                else if (sizes[opponent] == 2)
                    award *= 1.5;
                xp += award;
            }
            if (battle_side_zero_squad_has_item(29))
                xp *= 2;
            xp = ceil_f32(xp);
            xp = CLAMP_XP(xp);
        }
        if (battle_side_zero_squad_has_item(29))
            base_xp *= 2;
        xp += base_xp;
        if (xp != 0.0f)
            xp = CLAMP_XP(xp);
    }
    return (int)xp;
}
