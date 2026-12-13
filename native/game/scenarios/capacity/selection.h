/* The relocated selection owner cannot use a hook that reads the retail
 * renderer's stack. Consume the existing optional row templates directly. */
#ifndef LC_CAPACITY_SELECTION_H
#define LC_CAPACITY_SELECTION_H

typedef struct AlignmentRows {
    u32 signature;
    u32 version;
    u8 header_and_texture[0x720 - 8];
    CombatDrawCommand rows[6][31];
} AlignmentRows;

extern AlignmentRows lc_selection_rows;
extern const s32 *lc_selection_order;
extern void lc_selection_read(u32 offset, void *target, u32 length);

static int player_row(const SelectionDisplayRow *row)
{
    return !(row->field04 & 1) && row->source_index >= 129 && row->source_index < 159;
}

static unsigned selection_squad(unsigned index)
{
    const SelectionState *state = D_80213778;
    if (state->mode == 3) {
        unsigned i, source = 0;
        for (i = 0; i < index; ++i)
            if (state->mode_three_rows[i].source_index != 0xfe) ++source;
        return lc_selection_order[source];
    }
    if (state->mode == 2) index += FIRST_POOL_COUNT;
    else if (state->mode != 0) return SQUAD_RECORD_COUNT;
    return state->list.units[index].key;
}

static unsigned squad_alignment(const SquadRecord *squad)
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

static void selection_player_rows(const SelectionDisplayRow *rows, unsigned current,
                                  unsigned count, unsigned first)
{
    unsigned i;
    if (!g_display_list_cursor || current >= 6 || !player_row(&rows[current])) return;
    for (i = current + 1; i < count; ++i)
        if (player_row(&rows[i])) return;
    if (lc_selection_rows.signature != 0x4f42414c || lc_selection_rows.version != 11)
        lc_selection_read(LC_SELECTION_ROM, &lc_selection_rows, LC_SELECTION_BYTES);
    for (i = 0; i <= current; ++i) {
        unsigned squad, value, index;
        CombatDrawCommand *commands;
        if (!player_row(&rows[i])) continue;
        squad = selection_squad(first + i);
        if (squad >= SQUAD_RECORD_COUNT) continue;
        value = squad_alignment(&g_squad_records[squad]);
        if (value > 100) value = 100;
        commands = g_display_list_cursor;
        for (index = 0; index < 31; ++index) commands[index] = lc_selection_rows.rows[i][index];
        g_display_list_cursor += 31;
        /* Texture S coordinates for the three digits of the installed template. */
        commands[28].second = (value % 10) * 0x00c00000U | 0x100;
        if (value >= 10) commands[24].second = (value / 10 % 10) * 0x00c00000U | 0x100;
        if (value == 100) commands[20].second = 0x00c00100;
    }
}
#endif
