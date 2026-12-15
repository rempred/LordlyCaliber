/*
 * Release the stage map framebuffer copy and selection ring vertices.
 * Free shared textures, destroy the panels and close the squad display
 * and timed indicator.
 */
typedef signed int s32;
void *resource_free(void *ptr);
extern void *D_801F0B90;
extern void *D_801F36C0;
extern void *D_801F3614;
void stage_map_free_framebuffer_copy(void);
void func_00113C60(void);
void boot_command_stream_resource_node_dispatch(unsigned int, ...);
void stage_map_free_shared_sprite_textures(void);
void panel_destroy_all(void);
void stage_map_free_squad_display(void);
void stage_map_release_timed_indicator(void);
void func_00132CBC(void);
void func_00102F00(void) {
    stage_map_free_framebuffer_copy();
    func_00113C60();
    resource_free(D_801F0B90);
    resource_free(D_801F36C0);
    resource_free(D_801F3614);
    boot_command_stream_resource_node_dispatch(0x218E9B4, -0x11);
    boot_command_stream_resource_node_dispatch(0x2093576, -0x11);
    boot_command_stream_resource_node_dispatch(0x21AF9F8, -0x11);
    stage_map_free_shared_sprite_textures();
    panel_destroy_all();
    stage_map_free_squad_display();
    stage_map_release_timed_indicator();
    func_00132CBC();
}
