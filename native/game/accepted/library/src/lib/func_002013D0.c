#include "game/battle_scene.h"
#include "game/battle_clash.h"
#include "game/formation_panel.h"

void func_00201108(void);

void func_002013D0(void)
{
    func_00201108();
    func_00209774(0, &g_battle_command_stream->field_82F, g_battle_side0_source.squad_index);
    func_00209774(1, g_battle_command_stream->field_848, g_battle_side1_source.squad_index);
}
