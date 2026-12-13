#pragma once
#include <stdint.h>

// ROM 0x201e38. Format 3 rounds to a full four-pixel group.
static inline uint32_t lordly_image_stride(int format, uint32_t width) {
    switch (format) {
    case 3: return ((width + 3) >> 2) << 4;
    case 2: return ((width + 3) >> 2) << 3;
    case 1: return ((width + 7) >> 3) << 3;
    case 0: return ((width + 15) >> 4) << 3;
    default: return ((width + 31) >> 5) << 3;
    }
}
