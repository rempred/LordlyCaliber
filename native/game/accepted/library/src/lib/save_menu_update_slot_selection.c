/*
 * Handle story save prompts, slot selection and confirmation.
 * Prepare the chosen slot and record 14 on confirmation, then close the panels.
 */
#include "game/loader_2447a0_entries.h"
#include "game/panel_constructor.h"
#include "game/cold_boot_loader_panels.h"
#include "game/sound_channel.h"

extern s32 D_801D7D4C, D_801D7D50, D_801D7D54, D_801D7D58;
extern u16 D_800C4B28, D_800C4C26, D_8018F1A2;
extern u8 D_80187031;
extern SoundChannel D_800EB1F0, D_800EB290;
extern void func_0003fb94(SoundChannel *channel, s32 id);
extern void func_00052284(Panel *panel);
extern void boot_resource_probe_dispatch_prepare(s32 id);
extern void story_event_reload_programs(void);
extern s32 func_0004813C(s32 mode);
extern void story_event_free_programs(void);

static inline void open_prompt(s32 key, u16 kind)
{
    func_00054e24(key, kind, 152, 112, 168, 128, 60, 100, 260, 140);
}

s32 func_0024AF04(void)
{
    Panel *slots = panel_find_by_id(0x400);
    Panel *confirmation = panel_find_by_id(0x100);
    Panel *first = panel_find_by_id(0x101);
    Panel *second = panel_find_by_id(0x102);
    switch (D_801D7D50) {
    case 0:
        open_prompt(0x1000E, 0x101);
        D_801D7D50 = 1;
        D_801D7D54 = 12;
        break;
    case 1:
        if (D_801D7D54) {
            D_801D7D54--;
        } else if (g_panel_list->fieldD4 != -1) {
            if (first) func_00052284(first);
            if (g_panel_list->fieldD4 == 0) {
                func_00051eb0(0x400, 0, func_0024A7D8, 160, 20, 160, 20, 48, 80, 272, 172);
                D_801D7D50 = 11;
            } else {
                open_prompt(0x1000F, 0x102);
                D_801D7D50 = 2;
            }
            D_801D7D54 = 12;
        }
        break;
    case 2:
        if (D_801D7D54) {
            D_801D7D54--;
        } else if (g_panel_list->fieldD4 != -1) {
            if (second) func_00052284(second);
            if (g_panel_list->fieldD4 == 0) D_801D7D50 = 14;
            else {
                open_prompt(0x1000E, 0x101);
                D_801D7D50 = 1;
                D_801D7D54 = 12;
            }
        }
        break;
    case 11:
        if (D_801D7D54) {
            D_801D7D54--;
        } else if (D_800C4B28 & 0x8000) {
            func_0003fb94(&D_800EB1F0, 9);
            func_00054e24(0x46048, 0x100, 152, 172, 168, 188, 36, 160, 284, 200);
            D_801D7D50 = 12;
        } else if (D_800C4B28 & 0x4000) {
            if (slots) func_00052284(slots);
            open_prompt(0x1000F, 0x102);
            D_801D7D50 = 2;
            D_801D7D54 = 14;
            func_0003fb94(&D_800EB1F0, 8);
        } else if ((D_800C4B28 & 0x800) && D_801D7D4C != 0) {
            D_801D7D4C--;
            func_0003fb94(&D_800EB290, 2);
        } else if ((D_800C4B28 & 0x400) && D_801D7D4C == 0) {
            D_801D7D4C++;
            func_0003fb94(&D_800EB290, 2);
        }
        break;
    case 12:
        if (g_panel_list->fieldD4 != -1) {
            if (g_panel_list->fieldD4 == 0) { D_801D7D50 = 13; } else { D_801D7D50 = 11; }
        }
        break;
    case 13:
        D_801D7D58 = 1;
        D_80187031 = D_801D7D4C;
        boot_resource_probe_dispatch_prepare(D_80187031);
        boot_resource_probe_dispatch_prepare(14);
        D_801D7D50 = 14;
        break;
    case 14:
        if (!confirmation) {
            D_801D7D50 = 15;
            if (slots) func_00052284(slots);
        }
        break;
    case 15:
        if (!slots && !first && !second) {
            story_event_reload_programs();
            func_0004813C(1);
            story_event_free_programs();
            D_801D7D50 = 100;
            D_800C4C26 = D_8018F1A2;
        }
        break;
    }
    return 0;
}
