#ifndef OB64_GAME_BOOT_ARCHIVE_STREAM_H
#define OB64_GAME_BOOT_ARCHIVE_STREAM_H

#include "common/types.h"

/* The write slot also exposes its buffer and limit through a result alias. */
typedef struct {
    u8 *buf;
    s32 size;
} ArcFileExtent;

/* Common 0x14-byte stream prefix. */
typedef struct {
    u8 open;
    void *name;
    ArcFileExtent extent;
    s32 pos;
} ArcFile;

ArcFile *boot_io_open_stream(void *name, const u8 *mode, u8 *buf, s32 size);

s32 boot_io_fread(u8 *destination, s32 size, s32 count, ArcFile *stream);
s32 boot_io_fwrite(const u8 *source, s32 size, s32 count, ArcFile *stream);

#endif
