#include "common/task_framebuffer.h"
void func_00025bd0(void *frameBufPtr);
void func_0001b510(NUScTask *gfxTask) {
    func_00025bd0(gfxTask->framebuffer);
}
