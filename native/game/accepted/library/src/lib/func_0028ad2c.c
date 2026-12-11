#include "game/sound_channel_table.h"
#include "game/class_sprite.h"
#include "game/cutscene_panel_resource.h"
#include "game/cutscene_panels.h"

void *func_00001330(u32 size);
void *func_000016C4(void *p);
void bzero(void *p, s32 n);
extern SoundChannel g_bgm_sound_channel;
void *D_8009DBB8(void *dst, u32 handle);
void *D_8009DD38(u32 handle);
void bzero(void *p, s32 n);
void bzero(void *p, s32 n);
void func_0028ad2c(void) {
    u8 *raw;
    g_cutscene_panel_params = func_00001330(sizeof(PanelParameters));
    bzero(g_cutscene_panel_params, sizeof(PanelParameters));
    raw = D_8009DBB8(((void *)0), 0x1890C90);
    g_cutscene_panel_params->field14 = D_8009DD38(*(u32 *)(raw + 0x4C));
    func_000016C4(raw);
    g_cutscene_panel_params->field10 = D_8016FBE0(0x7D, 0, &g_cutscene_panel_params->field00);
    g_cutscene_panel_params->field08 = cutscene_panel_load_resource(&g_cutscene_panel_params->field04);
    g_cutscene_panel_params->field0C = D_8009DD38(0x1885534);
    D_800EA6B0(&g_bgm_sound_channel, 7, 5);
}
