#include "game/battle_predicates.h"
#include "game/battle_dispatch_descriptor.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef struct InputRecord { u8 bytes[16]; } InputRecord;

extern InputRecord D_8018AA80[];
void func_00023780(void *, unsigned int);
int D_801BDFBC(u8);
int D_8016E458(int);
int D_801BE0C0(u8);
void *battle_roster_lookup_actor(unsigned int);
int battle_actor_is_absent_or_has_flag_0(void *);
int battle_actor_is_side_zero(void *);
int func_00238798(BattleRosterRecord *);
int D_801C8F24(void *);
int D_801C8ED4(u8);
int battle_roster_find_actor_index(void *);
int D_801C8BC0(u8, u8);
int D_801CA038(void *, int);
int rand(void);
unsigned int D_801CA384(void *);
BattleRosterRecord *func_00233B6C(BattleRosterRecord *, BattleRosterRecord **, int, u8);
int D_801C8C58(void *);
int func_0023887C(int, int, int, int);

#define TARGET(actor) (*(int *)(actor)->target_actor_index_bytes)

static __inline__ BattleRosterRecord *choose(BattleRosterRecord *actor, BattleRosterRecord **rows, int count, u8 mode)
{
    int i;
    BattleRosterRecord **cursor;
    switch (D_801CA384(actor)) {
    case 0: case 1: case 3:
        return func_00233B6C(actor, rows, count, mode);
    found_row:
        return *cursor;
    case 2:
        for (i = 0; i < count; i++) {
            cursor = &rows[i];
            if (D_801C8C58(*cursor)) {
                goto found_row;
            }
        }
        return func_00233B6C(actor, rows, count, mode);
    }
    return 0;
}

void func_00238D94(ResolutionDescriptor *packet, u8 action, BattleRosterRecord *actor)
{
    BattleRosterRecord *candidates[6];
    u8 action_value;
    u8 pattern;

    func_00023780(packet, 0x80);
    packet->header[0] = D_8018AA80[action].bytes[2];
    packet->header[1] = D_8018AA80[action].bytes[3];
    packet->header[2] = D_8018AA80[action].bytes[4];
    packet->header[3] = D_8018AA80[action].bytes[5];
    packet->header[4] = D_8018AA80[action].bytes[6];
    packet->header[5] = D_8018AA80[action].bytes[7];
    packet->header[6] = D_8018AA80[action].bytes[8];
    packet->header[7] = D_8018AA80[action].bytes[9];
    TARGET(actor) = -1;
    if (packet->header[0] == 0) {
        return;
    }
    action_value = D_801BDFBC(action);
    if ((u8)D_8016E458(action) == 3) {
        pattern = D_801BE0C0(action_value);
    } else {
        switch (packet->header[0]) {
        case 2: pattern = 6; break;
        case 3: pattern = 2; break;
        case 4: pattern = 12; break;
        case 5: pattern = 10; break;
        case 6: pattern = 5; break;
        case 1: case 7: case 8: case 9: case 10:
        default: pattern = 1; break;
        }
    }
    packet->header[8] = pattern;
    if (pattern == 14) {
        int i;
        for (i = 0; i < 20; i++) {
            BattleRosterRecord *row = battle_roster_lookup_actor(i);
            if (!battle_actor_is_absent_or_has_flag_0(row) &&
                battle_actor_is_side_zero(actor) == battle_actor_is_side_zero(row)) {
                TARGET(actor) = i;
                packet->count = 1;
                packet->ids[0] = i;
                ((u8 *)packet->values)[0] = 0;
                return;
            }
        }
        return;
    }
    if (pattern == 12) {
        int i;
        for (i = 0; i < 20; i++) {
            BattleRosterRecord *row = battle_roster_lookup_actor(i);
            if (battle_actor_is_absent_or_has_flag_0(row) ||
                battle_actor_is_side_zero(actor) == battle_actor_is_side_zero(row)) {
                continue;
            }
            if (actor->formation_column == row->formation_column && !func_00238798(row)) {
                continue;
            }
            packet->ids[packet->count] = i;
            if (D_801C8F24(row)) {
                packet->halfwords[packet->count] = 1;
            } else {
                packet->halfwords[packet->count] = 2;
            }
            packet->count++;
        }
        return;
    }
    if (D_801C8ED4(action_value)) {
        int actor_index = battle_roster_find_actor_index(actor);
        int best_score = -1;
        int best_index = -1;
        int i;
        for (i = 0; i < 20; i++) {
            BattleRosterRecord *row = battle_roster_lookup_actor(i);
            int score;
            if (!row || battle_actor_is_absent_or_has_flag_0(row) ||
                battle_actor_has_flag_12(row) || D_801C8BC0(actor_index, i) ||
                battle_actor_secondary_class_is_45_to_48(row)) {
                continue;
            }
            score = D_801CA038(row, 999);
            score = score * 100 / (row->hp + score);
            if (best_score == score) {
                best_score -= rand() & 1;
            }
            if (best_score < score) {
                best_score = score;
                best_index = i;
            }
        }
        TARGET(actor) = best_index;
        TARGET(actor) = func_0023887C(TARGET(actor), pattern, !battle_actor_is_side_zero(actor), action_value);
    } else if ((u8)(pattern - 5) < 2) {
        TARGET(actor) = battle_actor_is_side_zero(actor) ? 24 : 42;
    } else {
        u8 mode = packet->header[1];
        BattleRosterRecord *chosen;
        if (mode == 8 || mode == 10 || mode == 4) {
            u8 selected_mode = packet->header[1];
            int count = func_002337E4(candidates, (!battle_actor_is_side_zero(actor)) << 3, actor->formation_column);
            if (count != 0) {
                chosen = choose(actor, candidates, count, selected_mode);
                goto found;
            } else {
                TARGET(actor) = -1;
            }
        } else {
            int count = func_002337E4(candidates, (!battle_actor_is_side_zero(actor)) << 3, actor->formation_column);
            if (count != 0) {
                chosen = func_00233D0C(actor, candidates, count);
            found:
                TARGET(actor) = battle_roster_find_actor_index(chosen);
            } else {
                TARGET(actor) = -1;
            }
        }
        TARGET(actor) = func_0023887C(TARGET(actor), pattern, battle_actor_is_side_zero(actor), action_value);
    }
    func_00237E2C(packet, pattern, TARGET(actor));
}

