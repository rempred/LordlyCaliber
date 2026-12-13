/* N64 overlay repair and Expansion Pak placement. These are guarded immediate
 * offsets in live overlay code. Unknown words are never replaced. */
#include "high-attack.h"

typedef struct {
    volatile u32 *address;
    u32 expected;
} Reference;

extern const Reference lc_references[];
extern const u32 lc_reference_count;
extern u32 lc_installed;
extern volatile u32 lc_iterator_active;

static inline u32 shifted(u32 word)
{
    return (word & 0xffff0000u) | (u16)(word - 0x7000);
}

static int overlay_active(void);
static void move_stream(void);

/* Recheck the live overlay on every active insertion. A partial reload can
 * restore the context, individual field accesses or the iterator independently. */
BattleCommandStream *lc_reserve(u32 size)
{
    BattleCommandStream *tail = stream_tail();
    u32 end = tail->length + size;
    u32 i;
    if (g_battle_command_stream != &lc_expanded_stream && !lc_installed &&
        end <= sizeof(tail->commands) && !overlay_active())
        return tail;
    for (i = 0; i < lc_reference_count; ++i) {
        const Reference *ref = &lc_references[i];
        u32 offset = (u16)ref->expected;
        if (*ref->address == ref->expected &&
            ((offset >= 0x810 && offset < 0x900) || (offset >= 0x5ff0 && offset < 0x60e0)))
            *ref->address = shifted(ref->expected);
    }
    lc_iterator_active = 1;
    lc_installed = 1;
    if (g_battle_command_stream != &lc_expanded_stream) move_stream();
    if (end > lc_high_water) lc_high_water = end;
    return &lc_expanded_tail;
}

static int overlay_active(void)
{
    u32 i;
    if (lc_iterator_active == 1) return 1;
    for (i = 0; i < lc_reference_count; ++i) {
        const Reference *ref = &lc_references[i];
        if (*ref->address == shifted(ref->expected)) return 1;
    }
    return 0;
}

static void move_stream(void)
{
    u32 i;
    u32 *scene = (u32 *)g_battle_scene_context;
    u32 *head = (u32 *)g_battle_command_stream;
    u32 *destination = (u32 *)&lc_expanded_stream;
    u32 *trailer = (u32 *)&lc_expanded_tail.cursor;
    for (i = 0; i < sizeof(BattleSceneContext) / 4; ++i)
        ((u32 *)&lc_expanded_owner)[i] = scene[i];
    for (i = 0; i < 0x810 / 4; ++i) destination[i] = head[i];
    for (i = 0; i < 0x100 / 4; ++i) {
        trailer[i] = head[0x810 / 4 + i];
        destination[0x810 / 4 + i] = 0;
    }
    g_battle_scene_context = &lc_expanded_owner;
    g_battle_command_stream = &lc_expanded_stream;
    lc_high_water = 0;
}
