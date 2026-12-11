#ifndef OB64_GAME_MUS_TASK_MESSAGE_H
#define OB64_GAME_MUS_TASK_MESSAGE_H

#include "common/task_framebuffer.h"

typedef struct {
    u64 *data;
    u32 size;
    u64 *ucode;
    u64 *ucode_data;
} MusTask;

typedef struct {
    void (*initialize)(void);
    void (*wait)(void);
    void (*send)(MusTask *task);
} MusTaskCallbacks;

void func_00011378(MusTask *task);

#endif

