/*
 * Draw one visible opening image at its slot coordinates.
 * Load the palette after the pixel data and apply the slot opacity.
 */
#include "game/descriptor_15_image.h"
#include "game/combat_draw_commands.h"
extern CombatDrawCommand D_801B8388[];
u32 campaign_image_pixel_bytes(s32, u32, s32);
typedef struct {
    u8 *img;
    s16 vis;
    u8 pad6[4];
    s16 x;
    s16 y;
} Spr1D47;
void func_001D7650(Spr1D47 *s) {
    if (s->vis == 0) {
        return;
    }
    {
        CombatDrawCommand *g = g_display_list_cursor;
        g->first = 0xDE000000;
        g->second = (u32)D_801B8388;
        g_display_list_cursor = g + 1;
    }
    if (s->img[3] == 0) {
        { CombatDrawCommand *_p = g_display_list_cursor++; _p->first = 0xFD100000; _p->second = (u32)((s)->img + (campaign_image_pixel_bytes(0, ((SizeCE *)(s)->img)->w, ((SizeCE *)(s)->img)->h) + 8)); { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = 0xE8000000; _g->second = 0; } { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = 0xF5000100; _g->second = 0x7000000; } { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = 0xE6000000; _g->second = 0; } { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = 0xF0000000; _g->second = 0x703C000; } { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = 0xE7000000; _g->second = 0; } };
    } else {
        { CombatDrawCommand *_p = g_display_list_cursor++; _p->first = 0xFD100000; _p->second = (u32)((s)->img + (campaign_image_pixel_bytes(1, ((SizeCE *)(s)->img)->w, ((SizeCE *)(s)->img)->h) + 8)); { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = 0xE8000000; _g->second = 0; } { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = 0xF5000100; _g->second = 0x7000000; } { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = 0xE6000000; _g->second = 0; } { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = 0xF0000000; _g->second = 0x73FC000; } { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = 0xE7000000; _g->second = 0; } };
    }
    {
        CombatDrawCommand *_g = g_display_list_cursor++;
        _g->first = 0xFA000000;
        _g->second = ((u8 *)&s->vis)[1] | ~0xFF;
    }
    {
        CombatDrawCommand *g = g_display_list_cursor;
        g->first = 0xFB000000;
        g->second = 1;
        g_display_list_cursor = g + 1;
    }
    campaign_draw_image((SizeCE *)s->img, s->x, s->y);
}
