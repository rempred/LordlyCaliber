#include "game/character_record.h"
#include "game/combat_draw_commands.h"
#include "game/army_records.h"
#include "game/selection_display_rows.h"

extern const CombatDrawCommand lc_templates[][31];

static inline void draw_value(unsigned row, unsigned value)
{
    CombatDrawCommand *out = g_display_list_cursor;
    unsigned i, column, digits;
    if (value > 100) value = 100;
    for (i = 0; i < 31; i++) out[i] = lc_templates[row][i];
    g_display_list_cursor = out + 31;
    digits = value < 10 ? 1 : value < 100 ? 2 : 3;
#ifdef LC_LUCK
    column = digits;
#else
    column = 3;
#endif
    while (digits--) {
        out[20 + 4 * --column].second = (value % 10) * 0x00c00000U | 0x100;
        value /= 10;
    }
}

#ifdef LC_LUCK
void lc_luck_draw(const CharacterRecord *character)
{
    if (g_display_list_cursor) draw_value(0, character->luck);
}
#else
extern const SquadRecord *lc_active_squads;
extern const s32 *lc_selection_order;
extern SelectionState *D_80213778;

static inline int player_row(const SelectionDisplayRow *row)
{
    return !(row->field04 & 1) && row->source_index >= 129 && row->source_index < 159;
}

/* The retail menu keeps the first pool count in the second byte of
 * SelectionState.pad5F6. The second pool follows that many unit rows. */
static inline unsigned first_pool_count(const SelectionState *state)
{
    return state->pad5F6[1];
}

static inline unsigned selection_squad(unsigned index)
{
    const SelectionState *state = D_80213778;
    if (state->mode == 3) {
        unsigned i, source = 0;
        for (i = 0; i < index; ++i)
            if (state->mode_three_rows[i].source_index != 0xfe) ++source;
        return lc_selection_order[source];
    }
    if (state->mode == 2) index += first_pool_count(state);
    else if (state->mode != 0) return SQUAD_RECORD_COUNT;
    return state->list.units[index].key;
}

static inline unsigned squad_alignment(const SquadRecord *squad)
{
    unsigned slot, total = 0, count = 0;
    for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; ++slot) {
        u8 id = squad->members[slot];
        if (!id || id >= 99) continue;
        total += g_player_character_records[id].record.alignment;
        ++count;
    }
    return count ? total / count : 50;
}


void lc_alignment_draw(const SelectionDisplayRow *rows, u32 count, u32 first)
{
    u32 i;
    if (!g_display_list_cursor || !lc_active_squads || !rows || count > 6) return;
    for (i = 0; i < count; ++i) {
        u32 index;
        if (!player_row(&rows[i])) continue;
        index = selection_squad(first + i);
        if (index < SQUAD_RECORD_COUNT)
            draw_value(i, squad_alignment(&lc_active_squads[index]));
    }
}
#endif
