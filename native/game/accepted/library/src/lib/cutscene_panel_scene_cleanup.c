#include "game/boot_command_stream.h"

#include "game/cutscene_panels.h"

extern void *D_8018FC08;
extern void *D_8018FC0C;

extern void cutscene_script_free_all(void);
extern void func_0004ef58(void);
extern void func_0004ef18(void);
extern void *resource_free(void *buffer);
extern void func_00291104(void);
extern void func_0028364C(void);

void cutscene_panel_scene_cleanup(void)
{
    cutscene_panel_free_slot(-1);
    cutscene_script_free_all();
    func_0004ef58();
    func_0004ef18();

    resource_free((u8 *)g_cutscene_scene_manager);
    g_cutscene_scene_manager = 0;

    resource_free(g_cutscene_panel_params->field14);
    resource_free(g_cutscene_panel_params->field10);
    resource_free(g_cutscene_panel_params->field08);
    resource_free(g_cutscene_panel_params->field0C);
    resource_free((u8 *)g_cutscene_panel_params);

    func_80079618(-0x11);
    func_00291104();
    func_0028364C();
    resource_free(D_8018FC08);
    resource_free(D_8018FC0C);
}
