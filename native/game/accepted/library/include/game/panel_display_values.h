#ifndef OB64_GAME_PANEL_DISPLAY_VALUES_H
#define OB64_GAME_PANEL_DISPLAY_VALUES_H

/* Display lists use physical addresses. Texture scale packs two unsigned halves. */
enum {
    PANEL_KSEG0_BASE = 1U << 31,
    PANEL_TEXTURE_SCALE = (0x8000U << 16) | 0x8000U
};

#endif
