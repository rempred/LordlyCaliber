#include "save-cache.h"
#include "game/army_records.h"
#include "game/class_entry.h"

/* Only byte fields are shared with the desktop save reader. The N64 class
 * record starts with a target pointer, so use Decomp's shifted ClassEntry
 * view from the movement byte on both platforms. */
#ifdef LC_MOVEMENT_GAME
#include "game/character_record.h"
typedef CharacterRecord56 SavedPlayer;
#else
typedef struct SavedPlayer {
    struct {
        u8 name[17], primary_class_id, secondary_class_id;
        u8 remaining[37];
    } record;
} SavedPlayer;
#endif

static u8 choose(const u8 *values, unsigned count, const u8 *priority, unsigned priority_count)
{
    unsigned i, j;
    for (i = 0; i < priority_count; ++i)
        for (j = 0; j < count; ++j)
            if (values[j] == priority[i]) return priority[i];
    return 7;
}

static void refresh_squad(SquadRecord *squad, const SavedPlayer *characters,
                          const ClassEntry *classes, unsigned class_count,
                          const u8 *priority, unsigned priority_count)
{
    unsigned slot, count = 0;
    u8 values[SQUAD_MEMBER_SLOT_COUNT];
    if (!squad->flags) return;
    for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; ++slot) {
        unsigned member = squad->members[slot], identity, current;
        if (!member) continue;
        if (member >= 100) member = 0;
        identity = characters[member].record.primary_class_id;
        current = characters[member].record.secondary_class_id;
        if (identity >= class_count || current >= class_count) return;
        if (classes[identity].related_class_19 == current) current = identity;
        values[count++] = classes[current].movement_type;
    }
    squad->field_18 = choose(values, count, priority, priority_count);
}

static void refresh_legion(LegionRecord *legion, const SquadRecord *squads,
                           const u8 *priority, unsigned priority_count)
{
    unsigned slot, count = 0;
    u8 values[SQUAD_MEMBER_SLOT_COUNT];
    if ((legion->flags & 0x81) != 1) return;
    for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; ++slot) {
        unsigned member = legion->squads[slot];
        if (member == 255) continue;
        if (member >= SQUAD_RECORD_COUNT) return;
        values[count++] = squads[member].field_18;
    }
    legion->move_type = choose(values, count, priority, priority_count);
}

/* The two movement caches are wider than the three-bit retail save fields. */
void lc_refresh_movement_cache(u8 *sources, u8 *groups, const u8 *characters, const u8 *classes,
                               unsigned class_count, const u8 *priority, unsigned priority_count)
{
    unsigned i;
    SquadRecord *squads = (SquadRecord *)sources;
    LegionRecord *legions = (LegionRecord *)groups;
    const ClassEntry *movement = (const ClassEntry *)(classes + 0x2c);
    for (i = 0; i < SQUAD_RECORD_COUNT; ++i)
        refresh_squad(&squads[i], (const SavedPlayer *)characters, movement, class_count, priority, priority_count);
    for (i = 0; i < 10; ++i)
        refresh_legion(&legions[i], squads, priority, priority_count);
}
