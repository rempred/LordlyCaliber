/*
 * Extract one-based MX3 entries for opening animation slots.
 * func_001D47F8 selects the draw list and colors for each mode.
 */
#include "game/combat_draw_commands.h"
#include "common/bcopy.h"
#include "game/descriptor_15_archive.h"

extern u8 *D_801B81B0;
extern CombatDrawCommand D_801B8218[], D_801B8268[];
u32 func_0000ABE0(const u8 *source);
u32 boot_lzss_decompress(u8 *destination, const u8 *source);
void *resource_alloc(u32 size);

void *func_001D4700(s32 number)
{
    u8 *result = 0;
    Descriptor15Archive *archive = *(Descriptor15Archive **)(D_801B81B0 + 0x818);
    u32 offset;
    u32 bytes;
    u8 *source;
    u8 *decoded;

    u32 index = (u32)number - 1;
    if (archive->signature == 0x4D583300 && index < archive->count) {
        void *directory = archive + 1;
        if (archive->flags & 2) {
            u16 *entry = directory;
            u32 start, end;
            start = entry[index];
            end = entry[index + 1];
            bytes = end - start;
            offset = start;
        } else {
            u32 *entry = directory;
            u32 start, end;
            /* KMC barrier: keeps the range start live through the length calculation. */
            do {
                start = entry[index];
                end = entry[index + 1];
                bytes = end - start;
                offset = start;
            } while (0);
        }
        source = (u8 *)archive + offset;
        if (archive->flags & 1) {
            decoded = resource_alloc(func_0000ABE0(source));
            boot_lzss_decompress(decoded, source);
            result = decoded;
        } else {
            decoded = resource_alloc(bytes);
            bcopy(source, decoded, bytes);
            result = decoded;
        }
    }
    return result;
}

void func_001D47F8(s32 mode, float scale)
{
    switch (mode) {
    case 1:
        COMBAT_DRAW_PAIR(0xFA000000, (u32)(scale * 255.0f) & 0xFF);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8218);
        break;
    case 2:
        COMBAT_DRAW_PAIR(0xFA000000, 0xC1B6A500 | ((u32)(scale * 255.0f) & 0xFF));
        COMBAT_DRAW_PAIR(0xFB000000, 0x9B845200);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8268);
        break;
    case 3:
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFE500 | ((u32)(scale * 255.0f) & 0xFF));
        COMBAT_DRAW_PAIR(0xFB000000, 0xCCC5B200);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8268);
        break;
    }
}
