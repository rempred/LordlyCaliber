#include "game/army_org_draw_calls.h"
#include "game/army_org.h"
#include "game/combat_draw_commands.h"

typedef struct {
    void *text;
    u8 remaining[0x44];
} ClassTextRecord;

typedef struct {
    u8 pad00[0x0C];
    s32 x;
    s32 y;
    s32 right;
    u8 pad18[0xE0 - 0x18];
    s16 alpha[0];
} ScreenWindow;

typedef struct {
    u8 pad00[4];
    u8 *image;
    u8 *palette;
    u8 pad0c[0x58 - 0x0C];
    u8 *image58;
    u8 pad5c[8];
    u8 *image64;
    u8 pad68[0x5E8 - 0x68];
    u16 class_index;
    u8 pad5ea[0x1BF6 - 0x5EA];
    u16 first_value;
    u8 pad1bf8[2];
    u16 second_value;
} ScreenResources;

#define SCREEN_RES ((ScreenResources *)g_army_org_workspace)

extern ClassTextRecord g_class_records[];
extern u8 D_060047A0[];
extern u8 D_06000180[];
extern u8 D_060047F0[];

void func_0004ef34(void *text, s32 x, s32 y);
void func_00087200(s32 x, s32 y, s32 id);
void func_00087b30(void *palette, void *image, u16 width, u16 height, u16 mode);


void func_0009ed1c(void *unused, u8 *screen, s32 slot)
{
    ScreenWindow *window = (ScreenWindow *)screen;
    s32 alpha = window->alpha[slot & 0xFF];
    s32 x;
    s32 y;
    CombatDrawCommand *command;

    if (alpha == 0) {
        return;
    }
    x = window->x;
    y = window->y;
    COMBAT_DRAW_PAIR(0xFA000000, alpha | 0xFFFFFF00);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (alpha == 0xFF) {
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    }
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    func_0004ef34(g_class_records[SCREEN_RES->class_index].text, x + 4, y + 4);

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(SCREEN_RES->image + 0x948));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC0FC);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047F0);
    func_00087b30(D_06000180, SCREEN_RES->image58, 80, 17, 2);
    func_00088304(x + 0x65, y + 7, (unsigned short)(SCREEN_RES->first_value), -2);
    func_00087200(x + 0x75, y + 7, 0x19);
    func_00088304(x + 0x7E, y + 7, (unsigned short)(SCREEN_RES->second_value), -2);
    func_00087b30(SCREEN_RES->palette + 0x300,
                  SCREEN_RES->image + 0x27E8, 16, 8, 4);

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_00087b30(SCREEN_RES->image64,
                  SCREEN_RES->image64 + 0x2E0, 48, 32, 2);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    command = g_display_list_cursor++;
    command->first = 0xED000000 |
        (window->x < 0 ? 0 :
         COMBAT_DRAW_FIELD((s32)(window->x * 4.0f), 12, 12));
    command->second = window->right == 320 ? 0x004FC3BC :
        COMBAT_DRAW_FIELD((s32)(window->right * 4.0f), 12, 12) | 0x3BC;
    COMBAT_DRAW_PAIR(0xE7000000, 0);

    func_00087200(x + 8, y - 6, 0x22);
    func_00087200(x + 0x65, y - 6, 0x28);
    func_00087200(x + 0x7C, y - 6, 0x2B);
    func_00087200(x + 0x60, y + 0x15, 0x47);
}
