#include "game/loader_scene.h"
#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"
#include "game/scenario_panel_rect.h"

#define PAIR COMBAT_DRAW_PAIR
extern u8 D_802390EC[][8];
s8 *item_get_name(s32 item);
s8 *equipment_get_name(s32 item);
void func_0004ef34(void *text, s32 x, s32 y);

#define LOAD_PALETTE(data, limit) \
    PAIR(0xFD100000, (u32)(data)); \
    PAIR(0xE8000000, 0); \
    PAIR(0xF5000100, 0x07000000); \
    PAIR(0xE6000000, 0); \
    PAIR(0xF0000000, limit); \
    PAIR(0xE7000000, 0);

#define LOAD_TILE(data, load_size, tile) \
    PAIR(0xFD500000, (u32)(data)); \
    PAIR(0xF5500000, 0x07000000); \
    PAIR(0xE6000000, 0); \
    PAIR(0xF3000000, load_size); \
    PAIR(0xE7000000, 0); \
    PAIR(tile, 0); \
    PAIR(0xF2000000, 0x3C03C);
#define DRAW_RECTANGLE(x, y, extent) PANEL_RECT(x, (u16)(y), (x)+(extent), ((u16)(y))+(extent), 0, 0)
struct TileResources {
    u8 *palette;
    u8 *framePalette;
    u8 *frameImage;
};

void func_002A54A8(u16 *choices, Panel *panel)
{
    struct TileResources *resources = *(struct TileResources **)((u8 *)g_cutscene_scene_manager + 0x14);
    PanelContent *content = panel->content;
    u16 row;
    u16 index;
    u16 x, y;
    PAIR(0xE7000000, 0);
    PAIR(0xE3001001, 0x8000);
    PAIR(0xD7000002, 0x80008000);
    LOAD_PALETTE(resources->framePalette + 0x3E0, 0x0703C000);
    LOAD_TILE(resources->frameImage + 0x34C8, 0x0703F800, 0xF5400200);
    x = panel->field2C + 4;
    for (row = 0; row < content->field5F4; row++) {
        if (content->field5F1 + row < content->field5F5) {
            y = panel->field30 + 4 + row * 17;
            DRAW_RECTANGLE(x, y, 15);
        }
    }
    index = content->field5F1;
    for (row = 0; row < content->field5F4; row++, index++) {
        if (content->field5F1 + row < content->field5F5) {
            u16 item = choices[index];
            s8 *text;
            u32 tileOffset;
            if (item & 0x200) {
                item &= 0x1FF;
                text = item_get_name(item);
            } else {
                text = equipment_get_name(item);
            }
            tileOffset = item * 256 + 256;
            y = panel->field30 + 4 + row * 17;
            PAIR(0xE7000000, 0);
            PAIR(0xE3001001, 0x8000);
            LOAD_PALETTE(resources->palette, 0x073FC000);
            LOAD_TILE(resources->palette + tileOffset, 0x0707F400, 0xF5480400);
            DRAW_RECTANGLE(x, y, 16);
            PAIR(0xE7000000, 0);
            func_0004ef34(text, (u16)x + 22, (u16)y);
            if (choices[index + 14] != 0) {
                PAIR(0xE7000000, 0);
                func_0004ef34(D_802390EC[choices[index + 14]], (u16)x + 112, (u16)y);
            }
        }
    }
}
