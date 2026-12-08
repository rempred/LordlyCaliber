#include "game/battle_clash.h"
#include "game/scene_projection.h"

extern char *g_battle_scene_context;
extern u8 D_80197207[];
extern int *g_battle_command_stream;

void battle_roster_build_scene_actors(int selector);

void func_001F2134(int selector)
{
    char *scene = g_battle_scene_context;
    int *state;

    *(int *)(scene + 0x1C0) = D_80197207[g_battle_side0_source.squad_index * 25];
    func_001F1F20();

    state = g_battle_command_stream;
    state[0] = 0;
    state[1] = 0;
    state[2] = 0;
    battle_roster_build_scene_actors(selector);
}
