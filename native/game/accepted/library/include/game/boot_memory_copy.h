#ifndef OB64_BOOT_MEMORY_COPY_H
#define OB64_BOOT_MEMORY_COPY_H

#include "common/types.h"

void memcpy_aligned(void *destination, const void *source, u32 count);

#endif
