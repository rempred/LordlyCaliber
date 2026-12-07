#include "game/formation_panel.h"
#include "common/bcopy.h"

void *resource_alloc(u32 bytes);
void *func_001F0A9C(s32 id);

void *func_0020934C(int size, int icon, int style)
{
    u32 i;
    int length;
    u8 *source;
    for (i = 0; i < 30; i++) {
        if (D_801CFA70->icon_pixels[i].variant == size &&
            D_801CFA70->icon_pixels[i].icon == icon &&
            D_801CFA70->icon_pixels[i].style == style &&
            D_801CFA70->icon_pixels[i].pixels)
            return (void *)D_801CFA70->icon_pixels[i].pixels;
    }
    switch (size) {
    case 0:
        if (style) source = func_001F0A9C(0x1DBB2AC);
        else source = func_001F0A9C(0x1DBEF10);
        source += icon * 0x180 + 0x400;
        length = 0x180;
        break;
    case 2:
        if (style) source = func_001F0A9C(0x1DB47A0);
        else source = func_001F0A9C(0x1DB7F5C);
        source += icon * 0x380 + 0x400;
        length = 0x380;
        break;
    default:
        if (style) source = func_001F0A9C(0x1DC3320);
        else source = func_001F0A9C(0x1DC5E6C);
        source += icon * 0x180 + 0x400;
        length = 0x180;
        break;
    }
    for (i = 0; i < 30; i++) {
        if (!D_801CFA70->icon_pixels[i].pixels)
            break;
    }
    /* Retail uses the search index directly, including 30 if every slot is full. */
    D_801CFA70->icon_pixels[i].variant = size;
    D_801CFA70->icon_pixels[i].icon = icon;
    D_801CFA70->icon_pixels[i].style = style;
    D_801CFA70->icon_pixels[i].pixels = resource_alloc(length);
    memcpy(source, (void *)D_801CFA70->icon_pixels[i].pixels, length);
    return (void *)D_801CFA70->icon_pixels[i].pixels;
}
