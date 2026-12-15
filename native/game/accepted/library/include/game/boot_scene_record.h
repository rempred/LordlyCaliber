#ifndef OB64_GAME_BOOT_SCENE_RECORD_H
#define OB64_GAME_BOOT_SCENE_RECORD_H

#include "game/boot_display_frame_buffers.h"

/* The boot dispatcher passes its current frame buffer set to each draw callback. */
typedef void (*BootSceneDraw)(BootFrameBuffers *);

typedef struct {
    void (*enter)(void);
    void (*update)(void);
    BootSceneDraw draw;
    void (*leave)(void);
    s32 mask;
} BootSceneRecord;

extern BootSceneRecord D_8018FE30;
extern BootSceneRecord D_8018FE44;

#endif
