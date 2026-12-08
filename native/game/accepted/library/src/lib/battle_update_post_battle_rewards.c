#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/character_record.h"

typedef struct BattlePostBattleContext {
    u8 pad_0000[0x6048];
    u32 reward_step;
    u32 pad_604C;
    s32 wait_timer;
    u8 pad_6054[0x14];
    u16 battle_result;
} BattlePostBattleContext;

extern BattlePostBattleContext *g_battle_scene_context;
extern u16 D_800E79B0;
void *battle_roster_lookup_actor(unsigned index);
int func_002190AC(BattleRosterRecord *actor);
int func_0020BF7C(void);
int func_0020BF8C(void);
void func_002333B4(void);
void battle_actor_write_back_record(void *actor);
void func_0021C074(void *actor);
void func_002267A8(void *actor, int kind, int amount);
void func_0020BD5C(int state);

static inline void advance_reward_step(int message_count)
{
    BattlePostBattleContext *context = g_battle_scene_context;
    u32 step = context->reward_step;

    context->wait_timer = 0;
    context->reward_step = step + 1;
    if (!message_count) {
        context->reward_step = step + 2;
    }
}

void battle_update_post_battle_rewards(void)
{
    int index;
    int message_count;
    int gained_experience;
    BattleRosterRecord *actor;
    BattlePostBattleContext *context;

    switch (g_battle_scene_context->reward_step) {
    case 0:
        message_count = 0;
        func_002333B4();
        for (index = 0; index < 20; index++) {
            actor = battle_roster_lookup_actor(index);
            if (battle_actor_is_absent_or_has_flag_0(actor) || battle_actor_is_side_one(actor)) {
                continue;
            }
            if (battle_actor_has_flag_1(actor) || actor->alignment == actor->reference_alignment) {
                actor->alignment = actor->reference_alignment;
            } else {
                func_002267A8(actor, actor->alignment < actor->reference_alignment ? 16 : 15, 0);
                message_count++;
            }
        }
        advance_reward_step(message_count);
        return;
    case 2:
        message_count = 0;
        if (!((func_0020BF7C() || func_0020BF8C()) && g_battle_scene_context->battle_result)) {
            for (index = 0; index < 20; index++) {
                BattleRosterRecord *member = battle_roster_lookup_actor(index);
                if (battle_actor_is_absent_or_has_flag_0(member) || battle_actor_is_side_one(member)) {
                    continue;
                }
                gained_experience = func_002190AC(member);
                if (gained_experience) {
                    func_002267A8(member, 17, gained_experience);
                    message_count++;
                    member->experience += gained_experience;
                }
            }
        }
        advance_reward_step(message_count);
        return;
    case 4:
        message_count = 0;
        for (index = 0; index < 20; index++) {
            actor = battle_roster_lookup_actor(index);
            if (battle_actor_is_absent_or_has_flag_0(actor) || battle_actor_is_side_one(actor) ||
                battle_actor_secondary_class_is_one(actor) || actor->experience < 100) {
                continue;
            }
            actor->experience = 0;
            battle_actor_write_back_record(actor);
            message_count++;
            character_apply_level_up(&g_player_character_records[actor->member_index].record);
            func_0021C074(actor);
            func_002267A8(actor, 12, 0);
        }
        advance_reward_step(message_count);
        return;
    case 1:
    case 3:
    case 5:
        context = g_battle_scene_context;
        if (context->wait_timer++ >= 27 || D_800E79B0) {
            context->reward_step++;
        }
        return;
    default:
        func_0020BD5C(8);
        return;
    }
}
