#include "game/army_org_draw_calls.h"
#include "game/army_org.h"
#include "game/combat_draw_commands.h"

extern u32 g_player_goth;
extern u8 D_060047A0[], D_06000120[], D_060000C0[];
extern s32 army_org_calc_class_change_equipment_cost(s32 character, s32 class_id);
extern void func_00087200(s32 x, s32 y, s32 index);
extern void func_000873a0(s32 x, s32 y, s32 extent, s32 index);

extern void func_0008b5e4(s32 x, s32 y, u8 mode);

typedef struct PanelAssets {
    u32 unused;
    u32 image;
    u32 palette;
    u8 reserved[0x58];
    u32 secondary_image;
} PanelAssets;

static inline void load_palette(u32 address)
{
    COMBAT_DRAW_PAIR(0xFD100000, address);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

static inline u32 selection_value(u32 character, u32 class_id, u32 enabled)
{
    if ((enabled != 0) & (class_id != 0xFF)) {
        return army_org_calc_class_change_equipment_cost(character, class_id);
    }
    return 0;
}

void func_00099b1c(void *unused, u8 *screen, s32 slot)
{
    s32 x, y;
    s32 opacity = *(s16 *)(screen + (u8)slot * 2 + 0xE0);
    u8 *state;
    u32 value;
    if (opacity == 0) {
        return;
    }
    x = *(s32 *)(screen + 0xC);
    y = *(s32 *)(screen + 0x10);
    COMBAT_DRAW_PAIR(0xFA000000, opacity | 0xFFFFFF00);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (opacity == 255) {
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    }
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    state = g_army_org_workspace;
    COMBAT_DRAW_PAIR(0xFD500000, ((PanelAssets *)state)->image + 0x948);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC0FC);
    value = selection_value(state[0x18B], state[0x5E9], state[0x60C]);
    if (value > g_player_goth) {
        load_palette((u32)D_06000120);
    } else {
        load_palette((u32)D_060000C0);
    }

    func_00088b10(x + 4, y + 6, (int)(value), -4);
    func_00087b30((void *)(((PanelAssets *)g_army_org_workspace)->palette + 0x300),
                  (void *)(((PanelAssets *)g_army_org_workspace)->image + 0x27E8), 18, 8, 4);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_0008b5e4(x + 7, y - 6, 3);
    func_000873a0(x + 11, y - 6, *(s32 *)(screen + 0x14), 0x56);
    func_00087b30((void *)(((PanelAssets *)g_army_org_workspace)->palette + 0x320),
                  (void *)(((PanelAssets *)g_army_org_workspace)->image + 0x2828), 48, 16, 2);
    func_00087200(x + 36, y + 7, 0x1A);
    func_00087b30((void *)(((PanelAssets *)g_army_org_workspace)->secondary_image),
                  (void *)(((PanelAssets *)g_army_org_workspace)->secondary_image + 0x2E0), 48, 32, 2);
    func_00087200(x + 4, y - 7, 0x4B);
}
