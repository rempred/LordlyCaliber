#ifndef OB64_GAME_BOOT_DISPLAY_FRAME_BUFFERS_H
#define OB64_GAME_BOOT_DISPLAY_FRAME_BUFFERS_H

#include "common/types.h"
#include "common/reflect_light.h"
#include "game/combat_draw_commands.h"

typedef union {
    u8 matrix[64];
    struct {
        s16 scale[4];
        s16 translation[4];
    } viewport;
} BootMatrixSlot;

typedef struct {
    ReflectLight (*lookat)[2];
    Hilite *hilite;
    BootMatrixSlot *matrix_slots;
    void *slot3;
    void *slot4;
    CombatDrawCommand *display_list;
} BootFrameBuffers;

extern BootFrameBuffers *g_active_frame_buffers;

#endif
