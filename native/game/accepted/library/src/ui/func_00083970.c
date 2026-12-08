#include "game/character_record.h"
#include "game/scenario_formation_display.h"

u8 class_get_unit_size(int primary_class_id, int secondary_class_id);

/* Build formation display flags from the five members of a scenario record. */
void func_00083970(s32 use_source_positions, const SquadRecord *source_record)
{
    FormationDisplayState *display;
    s32 slot;
    s32 position;
    u8 member_id;
    u32 member_index;
    u8 primary_class;
    u8 secondary_class;
    u8 *cell;

    display = D_801A7960;
    slot = 0;
    display->source_record = source_record;
    /* The flag bytes immediately follow the stored scenario pointer. */
    do {
        u8 *reset_cell = (u8 *)display + slot;
        if (slot < 9) {
            reset_cell[sizeof(display->source_record)] = 0xF;
        } else {
            reset_cell[sizeof(display->source_record)] = 0;
        }
        slot++;
    } while (slot < 15);

    slot = 0;
    do {
        if (use_source_positions == 0) {
            position = 8 - source_record->positions[slot];
        } else {
            position = source_record->positions[slot];
        }
        member_id = source_record->members[slot];
        member_index = member_id;
        secondary_class = 0;
        if (member_index >= 100) {
            primary_class = 0;
            member_id = 0;
        } else if (display->source_record->flags & 0x80) {
            primary_class = g_scenario_character_records[member_index].primary_class_id;
            secondary_class = g_scenario_character_records[member_index].secondary_class_id;
        } else {
            primary_class = g_player_character_records[member_index].record.primary_class_id;
            secondary_class = g_player_character_records[member_index].record.secondary_class_id;
        }

        if (member_id != 0 && class_get_unit_size(primary_class, secondary_class) == 2) {
            /* The switches apply the column-specific masks to adjacent flag bytes. */
            cell = (u8 *)display + position;
            cell[4] = 0xF;
            if (position < 6) {
                cell[13] |= 3;
                switch (position % 3) {
                case 0:
                    cell[14] |= 1;
                    cell[5] |= 5;
                    break;
                case 1:
                    cell[14] |= 1;
                    cell[12] |= 2;
                    cell[3] |= 0xA;
                    cell[5] |= 5;
                    break;
                case 2:
                    cell[12] |= 2;
                    cell[3] |= 0xA;
                    break;
                }
            }
            if (position >= 3) {
                u8 *previous_cell = (u8 *)display + position;
                previous_cell[1] &= 3;
                switch (position % 3) {
                case 0:
                    previous_cell[2] &= 0xB;
                    break;
                case 1:
                    previous_cell[2] &= 0xB;
                    previous_cell[0] &= 7;
                    break;
                case 2:
                    previous_cell[0] &= 7;
                    break;
                }
            }
        }
        slot++;
    } while (slot < 5);
}
