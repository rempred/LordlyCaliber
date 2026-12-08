#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/character_record.h"
#include "game/sound_channel_table.h"
#include "game/sound_mix_calls.h"

typedef struct BattleSceneContext {
    u8 pad_0000[0x1AC];
    float field_1AC;
    s32 field_1B0;
    u8 pad_01B4[0x6044 - 0x1B4];
    u8 result_phase;
    u8 pad_6045[3];
    s32 phase_timer;
    u8 pad_604C[0x6060 - 0x604C];
    s32 side0_score;
    s32 side1_score;
    u16 result_code;
    u16 result_flags;
    u8 pad_606C[0x6087 - 0x606C];
    u8 forced_result_mode;
    u8 pad_6088[0x608D - 0x6088];
    u8 field_608D;
} BattleSceneContext;

typedef struct BattleCommandStream {
    u8 pad_000[0x814];
    s32 field_814;
} BattleCommandStream;

enum {
    BATTLE_ROSTER_CAPACITY = 20,
    PLAYER_SQUAD_LIMIT = 30,
    BATTLE_RESULT_WIN = 0,
    BATTLE_RESULT_LOSS = 1,
    BATTLE_RESULT_DRAW = 2,
    BATTLE_RESULT_FLAG_FORCE_LOSS = 0x400,
    SQUAD_STATE_SPECIAL_WIN = 7,
    LEADER_EXEMPT_CLASS_FIRST = 81,
    LEADER_EXEMPT_CLASS_COUNT = 3,
    MAX_SQUAD_UNITY = 99
};

extern BattleSceneContext *g_battle_scene_context;
extern BattleCommandStream *g_battle_command_stream;
extern SoundChannel g_bgm_sound_channel;

int func_00213B50(void);
void func_00213C60(void);
void battle_promote_soldier_to_character(void);
int func_00214560(void);
int func_0020F9AC(int item);
int func_0020BF6C(void);
int func_0020BF7C(void);
int func_0020BF8C(void);
void func_0020BD5C(int state);
int func_0020D444(int hp, int max_hp);
u8 *battle_find_side_legion_desc(int side);
void *battle_roster_lookup_actor(unsigned index);

static inline int check_side_zero_leader_eligible(void)
{
    BattleRosterRecord *leader;

    if (func_0020BF7C() || func_0020BF8C()) {
        return 0;
    }
    leader = battle_roster_find_first_side_zero_with_flag_9();
    if ((leader && !leader->hp) || battle_actor_has_flag_1(leader)) {
        if ((unsigned)(leader->primary_class_id.word - LEADER_EXEMPT_CLASS_FIRST) < LEADER_EXEMPT_CLASS_COUNT &&
            (unsigned)(leader->secondary_class_id.word - LEADER_EXEMPT_CLASS_FIRST) < LEADER_EXEMPT_CLASS_COUNT) {
            return 0;
        }
    }
    return 1;
}

void battle_set_result_phase(int state)
{
    int index;
    int own_count;
    int enemy_count;
    BattleRosterRecord *leader;
    BattleRosterRecord *actor;
    LegionRecord *legion;

    switch (state) {
    case 0:
    case 1:
    case 4:
    case 5:
    case 6:
    case 10:
    case 11:
    case 12:
        break;
    case 2:
        func_000118c4(1, 0x7FFF);
        func_00213C60();
        {
            BattleSceneContext *scene = g_battle_scene_context;
            g_battle_command_stream->field_814 = 0;
            scene->field_608D = 0;
        }
        g_battle_scene_context->field_1B0 = 0;
        g_battle_scene_context->field_1AC = 259.0f;
        if (func_0020F9AC(31)) {
            g_battle_scene_context->field_1AC = 259.0f;
            g_battle_scene_context->field_1B0 = 3;
        }
        break;
    case 3:
        if (!g_battle_scene_context->result_code) {
            D_800EA6B0(&g_bgm_sound_channel, 33, 10);
        } else {
            D_800EA6B0(&g_bgm_sound_channel, 32, 10);
        }
        break;
    case 7:
        if (!check_side_zero_leader_eligible()) {
            func_0020BD5C(3);
            return;
        }
        break;
    case 8:
        if (func_00214560()) {
            battle_promote_soldier_to_character();
        } else {
            func_0020BD5C(7);
            return;
        }
        break;
    case 9:
        own_count = 0;
        leader = battle_roster_find_first_side_one_with_flag_9();
        enemy_count = 0;
        for (index = 0; index < BATTLE_ROSTER_CAPACITY; index++) {
            actor = battle_roster_lookup_actor(index);
            if (!actor || battle_actor_has_flag_12(actor) ||
                battle_actor_is_absent_or_has_flag_0(actor) ||
                battle_actor_has_flag_1(actor)) {
                continue;
            }
            if (battle_actor_is_side_zero(actor)) {
                own_count++;
            } else {
                enemy_count++;
            }
        }
        if (func_00213B50() && leader) {
            if (!leader->hp || battle_actor_has_flag_1(leader)) {
                g_battle_scene_context->result_code = BATTLE_RESULT_WIN;
            } else {
                g_battle_scene_context->result_code = BATTLE_RESULT_LOSS;
            }
        } else if (!enemy_count && !own_count) {
            g_battle_scene_context->result_code = BATTLE_RESULT_DRAW;
        } else if (!enemy_count && own_count != 0) {
            g_battle_scene_context->result_code = BATTLE_RESULT_WIN;
        } else if (enemy_count != 0 && !own_count) {
            g_battle_scene_context->result_code = BATTLE_RESULT_LOSS;
        } else if (g_squad_records[g_battle_side0_source.squad_index].field_18 !=
                       g_squad_records[g_battle_side1_source.squad_index].field_18 &&
                   g_squad_records[g_battle_side0_source.squad_index].field_18 == SQUAD_STATE_SPECIAL_WIN) {
            g_battle_scene_context->result_code = BATTLE_RESULT_WIN;
        } else if (g_squad_records[g_battle_side0_source.squad_index].field_18 !=
                       g_squad_records[g_battle_side1_source.squad_index].field_18 &&
                   g_squad_records[g_battle_side1_source.squad_index].field_18 == SQUAD_STATE_SPECIAL_WIN) {
            g_battle_scene_context->result_code = BATTLE_RESULT_LOSS;
        } else if (g_squad_records[g_battle_side0_source.squad_index].field_18 ==
                       g_squad_records[g_battle_side1_source.squad_index].field_18 &&
                   g_squad_records[g_battle_side0_source.squad_index].field_18 == SQUAD_STATE_SPECIAL_WIN) {
            g_battle_scene_context->result_code = BATTLE_RESULT_DRAW;
        } else if (g_battle_scene_context->side0_score < g_battle_scene_context->side1_score) {
            g_battle_scene_context->result_code = BATTLE_RESULT_WIN;
        } else if (g_battle_scene_context->side1_score < g_battle_scene_context->side0_score) {
            g_battle_scene_context->result_code = BATTLE_RESULT_LOSS;
        } else {
            g_battle_scene_context->result_code = BATTLE_RESULT_DRAW;
        }
        if (g_battle_scene_context->result_flags & BATTLE_RESULT_FLAG_FORCE_LOSS) {
            g_battle_scene_context->result_code = BATTLE_RESULT_LOSS;
        }
        if (g_battle_scene_context->forced_result_mode) {
            if (g_battle_scene_context->forced_result_mode == 1) {
                g_battle_scene_context->result_code = BATTLE_RESULT_LOSS;
            }
            if (g_battle_scene_context->forced_result_mode == 2) {
                g_battle_scene_context->result_code = BATTLE_RESULT_WIN;
            }
            if (g_battle_scene_context->forced_result_mode == 3) {
                g_battle_scene_context->result_code = BATTLE_RESULT_WIN;
            }
        }
        if (!g_battle_scene_context->result_code) {
            int soldiers;
            BattleRosterRecord *commander;

            legion = (LegionRecord *)battle_find_side_legion_desc(0);
            commander = battle_roster_find_first_side_zero_with_flag_9();
            if (g_battle_side0_source.squad_index < PLAYER_SQUAD_LIMIT) {
                int unity = g_squad_records[g_battle_side0_source.squad_index].field_0C + 5;
                if (unity >= 100) {
                    unity = MAX_SQUAD_UNITY;
                }
                g_squad_records[g_battle_side0_source.squad_index].field_0C = unity;
            }
            if (!battle_actor_is_absent_or_has_flag_0(commander) &&
                !battle_actor_has_flag_1(commander) &&
                !func_0020BF7C() && !func_0020BF8C() && !func_0020BF6C() &&
                (!legion || legion->squads[0] != g_battle_side0_source.squad_index)) {
                soldiers = 0;
                for (index = 0; index < BATTLE_ROSTER_CAPACITY; index++) {
                    actor = battle_roster_lookup_actor(index);
                    if (battle_actor_is_side_zero(actor) &&
                        !battle_actor_is_absent_or_has_flag_0(actor) &&
                        !battle_actor_has_flag_1(actor) &&
                        battle_actor_secondary_class_is_one(actor)) {
                        soldiers += func_0020D444(actor->hp, actor->max_hp);
                    }
                }
                soldiers *= 2;
                if (func_0020F9AC(24)) {
                    soldiers *= 2;
                }
                g_player_character_records[commander->member_index].field_37 += soldiers;
            }
        }
        func_0020BD5C(5);
        return;
    }

    g_battle_scene_context->result_phase = state;
    g_battle_scene_context->phase_timer = 0;
}
