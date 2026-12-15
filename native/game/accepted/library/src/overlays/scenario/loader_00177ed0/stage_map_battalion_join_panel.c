/*
 * Show a new battalion member's class sprite and name on the stage map.
 * Create the panel in func_001781E0 and release its sprite separately
 * after the notification closes.
 */
#include "game/character_record.h"
#include "game/class_sprite.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/panel_constructor.h"
#include "game/scenario_loader_draw.h"

extern struct Panel *D_80218D80;
extern void *D_80218D84;
extern u16 *D_8021CA70;
#include "game/stage_map_message_table.h"
extern u8 D_80193BD1[][0x38];

void func_00052284(struct Panel *);
void stage_map_draw_panel_border(s32 x0, s32 y0, s32 x1, s32 y1);
int sprintf(char *, const char *, ...);
void bzero(void *p, s32 n);
void *resource_free(void *ptr);

/* Badge palette, animation counters and character name format. */
static CombatDrawCommand s_badgePaletteEnd = { 0xDF000000, 0 };
u16 D_8021C980_177ED0[16] = {
    0x0000, 0x398D, 0xFFFF, 0xB5AD, 0x6B19, 0xCDEF, 0x8B9D, 0x18C7,
    0xB56B, 0x0801, 0xD6B5, 0x7C63, 0xDF39, 0xF7FF, 0x0000, 0x0000,
};
s32 D_8021C9A0_177ED0 = 0;
u8 D_8021C9A4_177ED0 = 16;
u8 D_8021C9A5 = 0;
static u32 s_panelPadding[2] = { 0 };
static char s_panelNameFormat[16] = "\x81\x75%s\x81\x76";

static const u32 s_switchPadding[2] = { 0 };

void func_00177ED0(void) {
    if (D_80218D80 != 0) {
        func_00052284(D_80218D80);
        D_80218D80 = 0;
    }
}

void func_00177F00(Panel *panel, s32 index) {
    s32 x;
    s32 y;
    char text[0x80];
    if (PANEL_ALPHA(panel, index) == 0) {
        return;
    }
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, index));
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_8021CA70);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x7000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x73FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_80218D84);
    COMBAT_DRAW_PAIR(0xF5500000, 0x7000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x73BF19A);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480A00, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x9C0BC);
    stage_map_draw_icon(x + 6, y + 6, 0x1C);
    stage_map_draw_panel_border(x + 6, y + 6, x + 0x2E, y + 0x36);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    bzero(text, 0x15);
    sprintf(text, s_panelNameFormat, g_player_character_records[(s8)panel->field22].record.name);
    func_0004ef34(text, x + 0x34, y + 0xE);
    func_0004ef34((signed char *)D_801ED290[STAGE_MESSAGE_JOINED_BATTALION], x + 0x3E, y + 0x20);
}

void func_001781E0(s32 id) {
    D_80218D84 = class_load_sprite(D_80193BD1[(u8)id][0], 0, &D_8021CA70);
    D_80218D80 = func_00051eb0(0, 0, func_00177F00, 0x9C, 0x9C, 0xA4, 0xA4, 0x44, 0x82, 0xFC, 0xBE);
    D_80218D80->field22 = id;
}

void func_0017828C(void) {
    if (D_80218D84 != 0) {
        resource_free(D_80218D84);
        D_80218D84 = 0;
    }
}
