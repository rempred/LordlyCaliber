#include "common/types.h"
#include "game/battle_roster_types.h"

typedef struct {
    u8 source, owner, action, match;
    u8 original, normal, blocked, body;
} Override;

extern const Override lc_overrides[];
extern const u16 lc_override_count;

/* The table is sorted with specific matches ahead of wildcard entries.
 * Opcode 11 supplies the action separately. Opcodes 6 and 7 use the actor. */
int lc_override(int command, const BattleRosterRecord *actor, int action, int selector)
{
    u32 i, flags, body, mode = (selector >> 8) & 255;
    if (!actor || mode > 2) return selector;
    if (command == 6 || command == 7) action = actor->action_id;
    else if (command == 11) action = (u8)action;
    else return selector;

    flags = actor->battle_flags;
    body = ((flags >> 9) & 2) | ((flags >> 8) & 1);
    for (i = 0; i < lc_override_count; ++i) {
        const Override *row = &lc_overrides[i];
        if (row->source != actor->primary_class_id.word ||
            row->owner != actor->secondary_class_id.word || row->action != action)
            continue;
        if ((row->match & 1) && row->original != (u8)selector) continue;
        if ((row->match & 2) && row->body != body) continue;
        return (selector & ~255) | (mode == 2 ? row->blocked : row->normal);
    }
    return selector;
}
