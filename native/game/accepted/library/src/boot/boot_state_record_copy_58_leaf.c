#include "common/types.h"

typedef struct {
    u32 words[0x58 / sizeof(u32)];
} BootRecord58;

void boot_state_record_copy_58_leaf(BootRecord58 *destination, const BootRecord58 *source)
{
    *destination = *source;
}
