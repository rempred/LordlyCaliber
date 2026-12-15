/* Adapted from func_0021CBC4. Keep packet bytes in the stream, even when the
 * length, cursor and wait fields move to a separate trailer. */
#include "game/battle_scene.h"

extern const u8 lc_command_sizes[];
extern int battle_roster_find_actor_index(void *);
extern void battle_copy_bytes_backward(void *, void *, s32);
extern u32 battle_command_next_offset(u32);
extern void func_00023940(const char *, ...);
extern const char D_801E6AE0[], D_801E6B08[];
#ifdef LC_OVERRIDES
extern void lc_load_overrides(void);
extern int lc_override(int, const BattleRosterRecord *, int, int);
#endif
#ifdef LC_HIGH_ATTACK
extern void lc_load_high_attack(void);
extern BattleCommandStream *lc_reserve(u32);
extern BattleCommandStream lc_expanded_stream, lc_expanded_tail;
#endif

void func_0021CBC4(int command, int delay, void *actor, int p0, int p1, int p2,
                   int p3, int p4, int p5)
{
    BattleCommandStream *tail = g_battle_command_stream;
    u32 at = 0, size, i, targets = 0;
    u8 *out, *packets;
    int *sources, *destinations, *flags;

#ifdef LC_OVERRIDES
    if (command == 6 || command == 7 || command == 11) {
        lc_load_overrides();
        if (command == 11) p3 = lc_override(command, actor, p1, p3);
        else p1 = lc_override(command, actor, 0, p1);
    }
#endif
    if (command == 0x16) {
        sources = (int *)p1;
        destinations = (int *)p2;
        flags = (int *)p3;
        for (i = 0; sources[i] != -1; ++i) {}
        while (destinations[targets] != -1) ++targets;
        size = 8 + i + 2 * targets;
    } else if (command == 0x38) size = p0;
    else if ((u32)(command - 1) < 0x41) size = lc_command_sizes[command];
    else {
        func_00023940(D_801E6AE0, command);
        for (;;) {}
    }
#ifdef LC_HIGH_ATTACK
    if (tail == &lc_expanded_stream) tail = &lc_expanded_tail;
#endif
    /* Insert after earlier events at the same time. */
    packets = g_battle_command_stream->commands;
    while (at < (u32)tail->length && delay >= packets[at + 2]) {
        delay -= packets[at + 2];
        at = battle_command_next_offset(at);
    }
    if (at > (u32)tail->length) at = tail->length;
    if (delay >= 255) size += (delay / 255) * 3;
#ifdef LC_HIGH_ATTACK
    lc_load_high_attack();
    tail = lc_reserve(size);
    packets = g_battle_command_stream->commands;
#endif
    out = packets + at;
    battle_copy_bytes_backward(out + size, out, tail->length - at);
    tail->length += size;
    while (delay >= 255) {
        *out++ = 0x1e;
        *out++ = tail->wait;
        *out++ = 255;
        delay -= 255;
    }
    *out++ = command;
    *out++ = tail->wait;
    *out++ = delay;
    if (command == 0x16) {
        *out++ = size - 4;
        *out++ = p0;
        while (*sources != -1) *out++ = *sources++;
        *out++ = 255;
        for (i = 0; i < targets; ++i) *out++ = destinations[i];
        *out++ = 255;
        for (i = 0; i < targets; ++i) *out++ = flags ? flags[i] : 0;
        *out++ = 255;
    } else if (command == 0x38) {
        *out++ = p0;
        for (i = 4; i < (u32)p0; ++i) *out++ = 0;
    } else if (command == 0x17) {
        *out++ = p0;
        *out++ = p1;
        *out++ = p2;
        *out++ = 255;
        *out++ = p3;
        *out++ = 255;
    } else if (command == 0x20) *out++ = p0;
    else if (command != 0x1e && command != 0x40 && command != 0x41) {
        u32 width = lc_command_sizes[command];
        *out++ = battle_roster_find_actor_index(actor);
        if (width > 4) *out++ = p0;
        if (width > 5) *out++ = p1;
        if (width > 6) *out++ = p2;
        if (width > 7) *out++ = p3;
        if (width > 8) *out++ = p4;
        if (width > 9) *out++ = p5;
    }
    if (out < packets + tail->length) {
        if (out[2] < delay) {
            func_00023940(D_801E6B08);
            for (;;) {}
        }
        out[2] -= delay;
    }
}
