#include "game/army_org.h"
#include "game/army_org_draw_calls.h"
#include "game/scenario_panel_rect.h"

typedef struct {
    u8 pad0[6];
    u16 x, y;
    u8 padA, alpha, kind, tile, padE, visible;
} IconSlot;

typedef struct {
    u8 *image;
    u8 *palette;
} IconImages;

#define SLOT(menu, offset, i) (&((IconSlot *)((menu) + (offset)))[i])

#define ICON_PALETTE(palette) { \
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(palette)); \
    COMBAT_DRAW_PAIR(0xE8000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

static inline void load_icon_palette(u8 *palette)
{
    ICON_PALETTE(palette);
}

#define ICON_IMAGE(image, extent, tile, size) { \
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(image)); \
    COMBAT_DRAW_PAIR(0xF5500000, 0x07080200); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF3000000, (extent)); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR((tile), 0x80200); \
    COMBAT_DRAW_PAIR(0xF2000000, (size)); \
}

void func_000aa2ec(u8 slot, s32 origin_x, s32 origin_y)
{
    u8 *menu = g_army_org_workspace;
    IconSlot *icon = SLOT(menu, 0x1E30, slot);
    IconImages *images = *(IconImages **)(menu + 0x1E28);
    s16 x, y;
    u8 kind;
    s32 overlay_slot;

    if (icon->visible) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
        COMBAT_DRAW_PAIR(0xE3000C00, 0);
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        if (menu[0x1E4C] == 6 || menu[0x1E4C] == 7) {
            load_icon_palette(images->palette + 0x60);
        } else {
            load_icon_palette(images->palette);
        }
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | icon->alpha);
        x = icon->x + origin_x;
        y = icon->y + origin_y;
        ICON_IMAGE(images->image + (icon->tile << 9), 0x070FF400, 0xF5400400, 0x7C07C);
        func_00087200(x, y, 0x55);
    }

    overlay_slot = slot;
    {
        u8 *overlay_menu = g_army_org_workspace;
        IconSlot *overlay = SLOT(overlay_menu, 0x1E40, overlay_slot);

        if (overlay->visible) {
            kind = overlay->kind;
            if (kind >= 9) {
                x = overlay->x + origin_x;
                y = overlay->y + origin_y;
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | overlay->alpha);
                if (*(s32 *)(overlay_menu + 0x2500) > 0) {
                    ICON_PALETTE(images->palette + 0x20);
                    ICON_IMAGE(images->image + 0x800, 0x07133800, 0xF5400200, 0x3C130);
                    PANEL_RECT(x, y, x + 16, y + 7, 0, (kind - 9) * 7);
                    PANEL_RECT(x, y + 7, x + 16, y + 14, 0, 63);
                } else if (*(s32 *)(overlay_menu + 0x2500) < 0) {
                    ICON_PALETTE(images->palette + 0x40);
                    ICON_IMAGE(images->image + 0xA68, 0x07067400, 0xF5400400, 0x7C030);
                    PANEL_RECT(x, y, x + 16, y + 7, (kind - 18) * 16, 0);
                    PANEL_RECT(x, y + 7, x + 17, y + 13, 0, 7);
                }
            }
        }
    }
}
