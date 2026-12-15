#ifndef OB64_GAME_BOOT_COMMAND_STREAM_H
#define OB64_GAME_BOOT_COMMAND_STREAM_H

#include "common/types.h"

/* The first word selects a resource. The remaining command words vary by operation. */
void *boot_command_stream_dispatch(u32 resourceKey, ...);

/* Cleanup commands share the resource-key prefix and consume optional words. */
void boot_command_stream_resource_node_dispatch(u32 resourceKey, ...);

#endif
