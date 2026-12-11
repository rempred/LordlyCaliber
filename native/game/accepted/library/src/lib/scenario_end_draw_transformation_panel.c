#include "game/character_record.h"
#include "game/ovl09_draw.h"
#include "game/scenario_1b_resources.h"
#include "game/scenario_1b_scene.h"
#include "game/scenario_loader_draw.h"

extern char g_scenario_end_name_format[];          /* "%s" */
extern void *g_text_transform_angel_knight_line_0; /* " has been brought back" */
extern void *g_text_transform_angel_knight_line_1; /* "to life as an Angel Knight." */
extern void *g_text_transform_zombie_line;         /* "turned into a zombie." */

void func_0015239C(u32 palette);
void bzero(void *, s32);
int sprintf(char *, const char *, ...);

#define TRANSFORM_PANEL_ALPHA_OPAQUE 255
#define TRANSFORM_NAME_CLEAR_BYTES   21
#define TRANSFORM_PORTRAIT_OFFSET_X  6
#define TRANSFORM_PORTRAIT_OFFSET_Y  6
#define TRANSFORM_PORTRAIT_RIGHT_X   46 /* 6 + 40px portrait width */
#define TRANSFORM_PORTRAIT_BOTTOM_Y  54 /* 6 + 48px portrait height */
#define TRANSFORM_TEXT_OFFSET_X      52

#define PAIR COMBAT_DRAW_PAIR
#define DRAW_PORTRAIT(image, x, y) \
    { \
        PAIR(0xD7000002, 0x80008000); \
        PAIR(0xFD500000, image); \
        PAIR(0xF5500000, 0x07000000); \
        PAIR(0xE6000000, 0); \
        PAIR(0xF3000000, 0x073BF19A); \
        PAIR(0xE7000000, 0); \
        PAIR(0xF5480A00, 0); \
        PAIR(0xF2000000, 0x9C0BC); \
        func_00151F40(x + TRANSFORM_PORTRAIT_OFFSET_X, y + TRANSFORM_PORTRAIT_OFFSET_Y, 0x1C); \
        func_001546C8(x + TRANSFORM_PORTRAIT_OFFSET_X, y + TRANSFORM_PORTRAIT_OFFSET_Y, \
                      x + TRANSFORM_PORTRAIT_RIGHT_X, y + TRANSFORM_PORTRAIT_BOTTOM_Y); \
    }

/* Panel draw callback for the Angel Knight / Zombie transformation reveal:
 * cross-fades the original and transformed class portraits and draws the
 * character name plus announcement text lines. */
void scenario_end_draw_transformation_panel(Panel *panel, s32 page)
{
    char name[128];
    s32 x, y;

    if (!PANEL_ALPHA(panel, page))
        return;

    /* panel->field2C / field30 hold the panel's current screen origin (x, y). */
    x = panel->field2C;
    y = panel->field30;

    PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page) < TRANSFORM_PANEL_ALPHA_OPAQUE &&
                  g_scenario_end_transform_portrait_alpha
                      ? PANEL_ALPHA(panel, page)
                      : g_scenario_end_transform_portrait_alpha);
    PAIR(0xE3001001, 0x8000);
    func_0015239C((u32)g_scenario_end_transform_palettes[0]);
    DRAW_PORTRAIT((u32)g_scenario_end_transform_portraits[0], x, y);

    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);
    {
        u8 blend = g_scenario_end_transform_portrait_alpha;
        if (!blend)
            func_000523b4(PANEL_ALPHA(panel, page));
        else
            func_000523b4(TRANSFORM_PANEL_ALPHA_OPAQUE - blend);
    }
    PAIR(0xE3001001, 0x8000);
    func_0015239C((u32)g_scenario_end_transform_palettes[1]);
    DRAW_PORTRAIT((u32)g_scenario_end_transform_portraits[1], x, y);

    PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    bzero(name, TRANSFORM_NAME_CLEAR_BYTES);
    /* panel->field22 stores the transforming character's roster index. */
    sprintf(name, g_scenario_end_name_format,
            g_player_character_records[(s8)panel->field22].record.name);
    if (g_scenario_end_transform_is_angel_knight) {
        func_0004ef34(name, x + TRANSFORM_TEXT_OFFSET_X, y + 8);
        func_0004ef34(g_text_transform_angel_knight_line_0, x + TRANSFORM_TEXT_OFFSET_X, y + 24);
        func_0004ef34(g_text_transform_angel_knight_line_1, x + TRANSFORM_TEXT_OFFSET_X, y + 40);
    } else {
        func_0004ef34(name, x + TRANSFORM_TEXT_OFFSET_X, y + 14);
        func_0004ef34(g_text_transform_zombie_line, x + TRANSFORM_TEXT_OFFSET_X, y + 32);
    }
}
