#include "high-attack.h"
extern const u8 lc_command_sizes[];

/* Menu scans share the bounds and padding rules but cannot finish a phase. */
u32 lc_next(u32 at, int playback)
{
    const u8 *bytes = g_battle_command_stream->commands;
    u32 length = stream_tail()->length;
    u32 type, width;
    if (g_battle_command_stream == &lc_expanded_stream && lc_high_water > length)
        length = lc_high_water;
    if (at < length) {
        type = bytes[at];
        if (!type || type == 255) {
            u32 next = at + 1;
            while (next < length && !bytes[next]) ++next;
            if (next < length) return next;
        } else {
            if (type == 0x16) width = bytes[at + 3] + 4;
            else if (type == 0x38) width = bytes[at + 3];
            else width = lc_command_sizes[type];
            if (width && at + width < length) return at + width;
        }
    }
    if (playback && !lc_scanning) finish_stream(at, length);
    return (u32)-1;
}
