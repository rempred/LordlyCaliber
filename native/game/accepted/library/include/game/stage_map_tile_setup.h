#ifndef GAME_STAGE_MAP_TILE_SETUP_H
#define GAME_STAGE_MAP_TILE_SETUP_H

#include "common/types.h"
#include "game/combat_draw_commands.h"

typedef struct {
    CombatDrawCommand setup[7];
    u32 palette_command;
    const u16 *palette;
    CombatDrawCommand load_palette[5];
    u32 image_command;
    const u8 *image;
    CombatDrawCommand load_image[7];
} StageMapTileSetup;

extern StageMapTileSetup D_801EB1D0;
extern const u16 D_801ED070[];
extern const u8 D_801ECF68[];

#endif
