#ifndef OB64_GAME_CUTSCENE_PANEL_RESOURCE_H
#define OB64_GAME_CUTSCENE_PANEL_RESOURCE_H

#include "common/types.h"

/* Returns the resource base and writes the byte address after its image data. */
u8 *cutscene_panel_load_resource(u8 **payload_end);

#endif
