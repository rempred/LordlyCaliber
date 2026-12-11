#include "game/battle_clash.h"
#include "game/battle_scene.h"
#include "game/scene_projection.h"

extern u8 D_80197207[];

void battle_roster_build_scene_actors(int selector);

void func_001F2134(int selector)
{
    BattleSceneContext *scene = g_battle_scene_context;
    BattleCommandStream *state;

    *(int *)&scene->field_01B4[0xC] = D_80197207[g_battle_side0_source.squad_index * 25];
    func_001F1F20();

    state = g_battle_command_stream;
    state->word_00 = 0;
    state->elapsed = 0;
    state->time = 0;
    battle_roster_build_scene_actors(selector);
}
