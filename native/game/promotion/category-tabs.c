/* Modified List Classes tab strip. The Army texture pack carries the
 * class-to-tab map and independent 16x14 CI8 icon cells. Selection still uses
 * the original left/right controller; render eight tabs around that selection.
 */
#include "class_menu_config.h"
#include "game/army_org_class_panel_draw.h"

static inline void lc_category_tabs(int x, int y, int alpha) {
    ClassWorkspace *owner = CLASS_WORK;
    ClassTabArt *art = &owner->menu.images->tabs;
    u8 *palette = owner->menu.palette + 0x5E0;
    u32 selected = owner->menu.category, count = owner->menu.tab_count;
    u32 first = (selected / 8) * 8, index;
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    y += 7;
    for (index = first; index < count && index < first + 8; ++index) {
        u32 category = owner->tabs.ids[index];
        u32 icon = art->icons[category];
        u32 color = index == selected ? 0xFFFFFF00 : 0x60606000;
        int px = x + 4 + (index - first) * 15;
        u32 left, top, right, bottom, uv;
        if (px + 14 <= 0 || y + 14 <= 0)
            continue;
        right = ((px + 14) * 4) & 4095;
        bottom = ((y + 14) * 4) & 4095;
        uv = (px < 0 ? (-px * 32) << 16 : 0) | (y < 0 ? -y * 32 : 0);
        left = px < 0 ? 0 : (px * 4) & 4095;
        top = y < 0 ? 0 : (y * 4) & 4095;
        army_org_load_8bit_panel_texture(palette, art->pixels[icon], 16, 14);
        COMBAT_DRAW_PAIR(0xFA000000, color | (alpha & 255));
        COMBAT_DRAW_PAIR(0xE4000000 | (right << 12) | bottom, (left << 12) | top);
        COMBAT_DRAW_PAIR(0xE1000000, uv);
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}
