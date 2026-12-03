#include "game/battle_position_lookup.h"
#include "game/battle_dispatch_descriptor.h"

typedef unsigned char u8;
typedef unsigned short u16;

typedef struct FormationOffset {
    int column;
    int row;
} FormationOffset;

typedef struct FormationSearch {
    int column;
    int row;
    BattleRosterRecord *pattern9[10];
    BattleRosterRecord *pattern10[10];
} FormationSearch;

extern const FormationOffset D_801F6A94[], D_801F6ABC[], D_801F6ADC[];
extern const u8 D_801F6B24[], D_801F6B2C[], D_801F6B34[], D_801F6B3C[], D_801F6B40[], D_801F6B4C[];
void *battle_roster_lookup_actor(unsigned int);
int battle_actor_is_absent_or_has_flag_0(void *);
int battle_roster_find_actor_index(void *);
unsigned int func_00022e60(void);

void func_00237E2C(ResolutionDescriptor *packet, int pattern, int target)
{
    FormationSearch search;
    BattleRosterRecord *row;
    unsigned int i;
    if (target < 0) {
        return;
    }
    if (target < 20) {
        int column, rank;
        row = battle_roster_lookup_actor(target);
        column = row->formation_column;
        rank = row->formation_row;
        search.column = column;
        search.row = rank;
    } else if (target < 47) {
        if (target < 20) {
            BattleRosterRecord *unit = battle_roster_lookup_actor(target);
            int column = unit->formation_column;
            int rank = unit->formation_row;
            search.column = column;
            search.row = rank;
        } else {
            search.column = (target - 20) % 3;
            search.row = (target - 20) / 3;
        }
    } else {
        if (target < 20) {
            BattleRosterRecord *unit = battle_roster_lookup_actor(target);
            int column = unit->formation_column;
            int rank = unit->formation_row;
            search.column = column;
            search.row = rank;
        } else if (target < 87) {
            search.column = (target - 47) % 4;
            search.row = (target - 47) / 4;
        } else {
            search.column = -1;
            search.row = -1;
        }
    }
    switch (pattern) {
    case 1:
        row = battle_roster_find_actor_at_position(search.column, search.row);
        if (!battle_actor_is_absent_or_has_flag_0(row)) {
            packet->ids[packet->count] = battle_roster_find_actor_index(row);
        } else {
            packet->ids[packet->count] = target;
        }
        packet->bytes[packet->count] = 0;
        packet->halfwords[packet->count] = 0;
        packet->count++;
        break;
    case 2:
        for (i = 0; i < 5; i++) {
            row = battle_roster_find_actor_at_position(search.column + D_801F6A94[i].column,
                                                      search.row + D_801F6A94[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(row)) {
                packet->ids[packet->count] = battle_roster_find_actor_index(row);
                packet->bytes[packet->count] = D_801F6B24[i];
                packet->halfwords[packet->count] = 0;
                packet->count++;
            }
        }
        break;
    case 3:
        for (i = 0; i < 5; i++) {
            row = battle_roster_find_actor_at_position(search.column + D_801F6A94[i].column,
                                                      search.row + D_801F6A94[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(row)) {
                packet->ids[packet->count] = battle_roster_find_actor_index(row);
                packet->bytes[packet->count] = D_801F6B2C[i];
                packet->halfwords[packet->count] = 0;
                packet->count++;
            }
        }
        break;
    case 5:
        for (i = 0; i < 9; i++) {
            row = battle_roster_find_actor_at_position(search.column + D_801F6ADC[i].column,
                                                      search.row + D_801F6ADC[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(row)) {
                packet->ids[packet->count] = battle_roster_find_actor_index(row);
                packet->bytes[packet->count] = D_801F6B40[i];
                packet->halfwords[packet->count] = 0;
                packet->count++;
            }
        }
        break;
    case 6:
        for (i = 0; i < 9; i++) {
            row = battle_roster_find_actor_at_position(search.column + D_801F6ADC[i].column,
                                                      search.row + D_801F6ADC[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(row)) {
                packet->ids[packet->count] = battle_roster_find_actor_index(row);
                packet->bytes[packet->count] = D_801F6B4C[i];
                packet->halfwords[packet->count] = 0;
                packet->count++;
            }
        }
        break;
    case 11:
        for (i = 0; i < 9; i++) {
            row = battle_roster_find_actor_at_position(search.column + D_801F6ADC[i].column,
                                                      search.row + D_801F6ADC[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(row)) {
                packet->ids[packet->count] = battle_roster_find_actor_index(row);
                packet->bytes[packet->count] = 0;
                packet->halfwords[packet->count] = 0;
                packet->count++;
            }
        }
        break;
    case 8:
        row = battle_roster_find_actor_at_position(search.column, search.row);
        if (!battle_actor_is_absent_or_has_flag_0(row)) {
            packet->ids[packet->count] = battle_roster_find_actor_index(row);
        } else {
            packet->ids[packet->count] = target;
        }
        packet->bytes[packet->count] = 6;
        packet->halfwords[packet->count] = 0;
        packet->count++;
        break;
    case 9: {
        int count = 0;
        int draw;
        int weight;
        for (i = 0; i < 9; i++) {
            row = battle_roster_find_actor_at_position(search.column + D_801F6ADC[i].column,
                                                      search.row + D_801F6ADC[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(row)) {
                search.pattern9[count++] = row;
            }
        }
        weight = (count - 1) * 15 + 40;
        for (draw = 0; draw < 6; draw++) {
            int roll = (int)func_00022e60() % weight;
            if (roll < 40) {
                row = search.pattern9[0];
            } else {
                row = search.pattern9[1 + (roll - 40) / 15];
            }
            packet->ids[packet->count] = battle_roster_find_actor_index(row);
            packet->bytes[packet->count] = 0;
            packet->halfwords[packet->count] = 0;
            packet->count++;
        }
        break;
    }
    case 10: {
        int count = 0;
        int draw;
        int weight;
        for (i = 0; i < 9; i++) {
            row = battle_roster_find_actor_at_position(search.column + D_801F6ADC[i].column,
                                                      search.row + D_801F6ADC[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(row)) {
                search.pattern10[count++] = row;
            }
        }
        weight = (count - 1) * 15 + 40;
        for (draw = 0; draw < 6; draw++) {
            int roll = (int)func_00022e60() % weight;
            if (roll < 40) {
                row = search.pattern10[0];
            } else {
                row = search.pattern10[1 + (roll - 40) / 15];
            }
            packet->ids[packet->count] = battle_roster_find_actor_index(row);
            packet->bytes[packet->count] = 0;
            packet->halfwords[packet->count] = 0;
            packet->count++;
        }
        break;
    }
    case 4: case 7:
        if (target < 47) {
            for (i = 0; i < 5; i++) {
                row = battle_roster_find_actor_at_position(search.column + D_801F6A94[i].column,
                                                          search.row + D_801F6A94[i].row);
                if (!battle_actor_is_absent_or_has_flag_0(row)) {
                    packet->ids[packet->count] = battle_roster_find_actor_index(row);
                    packet->bytes[packet->count] = D_801F6B34[i];
                    packet->halfwords[packet->count] = 0;
                    packet->count++;
                }
            }
        } else {
            for (i = 0; i < 4; i++) {
                row = battle_roster_find_actor_at_position(search.column + D_801F6ABC[i].column,
                                                          search.row + D_801F6ABC[i].row);
                if (!battle_actor_is_absent_or_has_flag_0(row)) {
                    packet->ids[packet->count] = battle_roster_find_actor_index(row);
                    packet->bytes[packet->count] = D_801F6B3C[i];
                    packet->halfwords[packet->count] = 0;
                    packet->count++;
                }
            }
        }
        break;
    }
}

