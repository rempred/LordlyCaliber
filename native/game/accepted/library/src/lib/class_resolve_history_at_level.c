#include "game/character_record.h"

/* Resolve the historical class at the requested level. */
int class_resolve_history_at_level(u8 primary_class_id, u8 secondary_class_id, int level)
{
    int offset;
    u8 threshold;
    u8 selected_class;

    selected_class = primary_class_id;
    if (((CharacterClassRecord *)0x80187C14)[selected_class & 0xFF].related_class_id != (secondary_class_id & 0xFF)) {
        selected_class = secondary_class_id;
    }

    /* Keep the byte offset: direct array indexing makes KMC retain a table
     * base register and changes the retail branch/addressing sequence. */
    offset = (selected_class & 0xFF) * sizeof(CharacterClassRecord);
    threshold = ((CharacterClassRecord *)(offset + 0x80187C14))->first_history_level_cutoff;
    if (threshold != 0xFF && (unsigned int)(level & 0xFF) < threshold) {
        selected_class = ((CharacterClassRecord *)(offset + 0x80187C14))->first_history_class_id;
    } else {
        offset = (selected_class & 0xFF) * sizeof(CharacterClassRecord);
        threshold = ((CharacterClassRecord *)(offset + 0x80187C14))->second_history_level_cutoff;
        if (threshold != 0xFF && (unsigned int)(level & 0xFF) < threshold) {
            selected_class = ((CharacterClassRecord *)(offset + 0x80187C14))->second_history_class_id;
        }
    }

    return selected_class & 0xFF;
}
